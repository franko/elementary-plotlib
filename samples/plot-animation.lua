local pi = math.pi
local sin = math.sin

local function orbit(time)
    return 1.35 * sin(2.0 * time), 0.87 * sin(3.0 * time + pi / 4.0)
end

local function trace(start_time, end_time, segments)
    local path = elem.Path.new()
    local x, y = orbit(start_time)
    path:MoveTo(x, y)
    for step = 1, segments do
        local time = start_time + (end_time - start_time) * step / segments
        local px, py = orbit(time)
        path:LineTo(px, py)
    end
    return path
end

local function line(x1, y1, x2, y2)
    local path = elem.Path.new()
    path:MoveTo(x1, y1)
    path:LineTo(x2, y2)
    return path
end

local simulate_load = os.getenv("ELEM_ANIMATION_SLOW") ~= nil
local plot = elem.Plot.new(elem.Plot.ClipRegion)
plot:SetTitle("Lissajous orbit | 3:2 frequency ratio")
plot:SetLimits(-1.65, -1.16, 1.65, 1.10)

local background = elem.Group.new()
local grid = elem.color.RGB(231, 237, 244)
for column = -6, 6 do
    local x = column * 0.25
    background:AddStroke(line(x, -1.0, x, 1.0), grid, 1)
end
for row = -4, 4 do
    local y = row * 0.25
    background:AddStroke(line(-1.5, y, 1.5, y), grid, 1)
end
background:AddStroke(trace(0, 2 * pi, 360), elem.color.RGB(193, 207, 225), 2)
plot:AddGroup(background)
plot:PushLayer()

local window = elem.Window.new()
local slot = window:Attach(plot, "")
if slot < 0 then
    return 1
end
window:Start(880, 610, elem.WindowResize)

local total_skipped = 0
local last_stall = 0
elem.RunAnimation(window, slot, { fps = 60.0 }, function(frame, drawing)
    -- Stall the producer once per two seconds to demonstrate missed deadlines.
    if simulate_load then
        local interval = math.floor(frame.index / 120)
        if interval > last_stall then
            last_stall = interval
            elem.utils.SleepMs(140)
        end
    end

    local trail_sections = 12
    local trail_duration = 0.64
    local time = frame.time
    for section = 0, trail_sections - 1 do
        local start_time = time - trail_duration * (trail_sections - section) / trail_sections
        drawing:AddStroke(trace(start_time, start_time + trail_duration / trail_sections, 12),
                          elem.color.RGBA(3, 122, 172, 28 + section * 19), 2.0 + section * 0.3)
    end

    local head_x, head_y = orbit(time)
    local marker = elem.Markers.new(11, elem.MarkerSymbol(0))
    marker:MoveTo(head_x, head_y)
    drawing:Add(marker, elem.color.White, 1.5, elem.color.RGB(236, 92, 46))

    total_skipped = total_skipped + frame.skipped
    local label = (simulate_load and "Simulated load" or "60 FPS target")
        .. "   |   Frame " .. tostring(frame.index)
        .. "   |   Skipped " .. tostring(total_skipped)
    local status = elem.Text.new(label, 13, 0, 0)
    status:SetPosition(-1.5, -1.10)
    drawing:Add(status, elem.color.None, 0, elem.color.RGB(53, 69, 92), elem.property.Fill)
    return elem.FrameAction.Present
end)
return 0
