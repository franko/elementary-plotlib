local tau = 2.0 * math.pi
local cos, sin = math.cos, math.sin

local sun_color = elem.color.RGB(199, 101, 31)
local equinox_color = elem.color.RGB(31, 122, 140)
local solstice_color = elem.color.RGB(176, 68, 65)
local ink = elem.color.RGB(45, 58, 72)
local guide_color = elem.color.RGB(158, 171, 185)
local grid_color = elem.color.RGB(232, 237, 243)

local function line(x1, y1, x2, y2)
    local path = elem.Path.new()
    path:MoveTo(x1, y1)
    path:LineTo(x2, y2)
    return path
end

-- NOAA's compact solar-position approximation, evaluated at noon. The equation
-- of time is in minutes and the declination is converted from radians to degrees.
local function solar_position(day)
    local gamma = tau / 365.0 * (day - 1 + 0.5)
    local eot = 229.18 * (
        0.000075
        + 0.001868 * cos(gamma)
        - 0.032077 * sin(gamma)
        - 0.014615 * cos(2 * gamma)
        - 0.040849 * sin(2 * gamma))
    local declination =
        0.006918
        - 0.399912 * cos(gamma)
        + 0.070257 * sin(gamma)
        - 0.006758 * cos(2 * gamma)
        + 0.000907 * sin(2 * gamma)
        - 0.002697 * cos(3 * gamma)
        + 0.00148 * sin(3 * gamma)
    return eot, declination * 180.0 / (tau / 2.0)
end

local function line_entry(label, color, width)
    local entry = elem.Group.new()
    entry:AddStroke(line(0, 0, 28, 0), color, width)
    local text = elem.Text.new(label, 13, 0, 0.5)
    text:SetPosition(36, 0)
    entry:Add(text, elem.color.None, 0, ink, elem.property.Fill)
    return entry
end

local function marker_entry(label, color, symbol, size)
    local entry = elem.Group.new()
    local marker = elem.Markers.new(size, elem.MarkerSymbol(symbol))
    marker:MoveTo(6, 0)
    entry:Add(marker, elem.color.None, 0, color, elem.property.Fill)
    local text = elem.Text.new(label, 13, 0, 0.5)
    text:SetPosition(20, 0)
    entry:Add(text, elem.color.None, 0, ink, elem.property.Fill)
    return entry
end

local function reference_entry()
    local entry = elem.Group.new()
    local sample = elem.DashPath.new()
    sample:AddDash(5, 4)
    sample:MoveTo(0, 0)
    sample:LineTo(28, 0)
    entry:AddStroke(sample, guide_color, 1)
    local text = elem.Text.new("Mean noon / equator", 13, 0, 0.5)
    text:SetPosition(36, 0)
    entry:Add(text, elem.color.None, 0, ink, elem.property.Fill)
    return entry
end

local function callout(label, dx, dy, align_right, color)
    local group = elem.Group.new()
    group:AddStroke(line(0, 0, dx, dy), color, 1.25)
    local gap = dx < 0 and -6 or 6
    local text = elem.Text.new(label, 12, align_right and 1 or 0, 0.5)
    text:SetPosition(dx + gap, dy)
    group:Add(text, elem.color.None, 0, ink, elem.property.Fill)
    return group
end

local plot = elem.Plot.new(elem.flags(elem.Plot.ShowUnits, elem.Plot.ClipRegion))
plot:SetTitle("Solar analemma | the Sun's noontime position through the year")
plot:SetXAxisTitle("Equation of time (minutes)")
plot:SetYAxisTitle("Solar declination (degrees)")
plot:SetLimits(-20, -27, 20, 29)

-- A subtle data-space grid and the two reference axes are each assembled
-- once as a group and inserted with a single call.
local grid = elem.Group.new()
for column = -15, 15, 5 do
    grid:AddStroke(line(column, -27, column, 29), grid_color, 1)
end
for row = -20, 20, 10 do
    grid:AddStroke(line(-20, row, 20, row), grid_color, 1)
end
plot:AddGroup(grid)

local references = elem.Group.new()
local equator = elem.DashPath.new()
equator:AddDash(5, 4)
equator:MoveTo(-20, 0)
equator:LineTo(20, 0)
local meridian = elem.DashPath.new()
meridian:AddDash(5, 4)
meridian:MoveTo(0, -27)
meridian:LineTo(0, 29)
references:AddStroke(equator, guide_color, 1)
references:AddStroke(meridian, guide_color, 1)
plot:AddGroup(references)

local analemma = elem.Path.new()
for day = 1, 365 do
    local eot, declination = solar_position(day)
    if day == 1 then
        analemma:MoveTo(eot, declination)
    else
        analemma:LineTo(eot, declination)
    end
end
plot:AddStroke(analemma, sun_color, 2.5)

-- Reuse one screen-sized marker group at many data positions. The group
-- placement moves the dots through data space without scaling their size.
local month_marker = elem.Group.new()
local month_dot = elem.Markers.new(5, elem.MarkerSymbol(0))
month_dot:MoveTo(0, 0)
month_marker:Add(month_dot, elem.color.None, 0, sun_color, elem.property.Fill)
for _, day in ipairs({1, 32, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335}) do
    local eot, declination = solar_position(day)
    plot:AddGroup(month_marker, elem.Affine.Translation(eot, declination))
end

local equinox_marker = elem.Group.new()
local equinox_dot = elem.Markers.new(11, elem.MarkerSymbol(0))
equinox_dot:MoveTo(0, 0)
equinox_marker:Add(equinox_dot, elem.color.None, 0, equinox_color, elem.property.Fill)

local solstice_marker = elem.Group.new()
local solstice_diamond = elem.Markers.new(11, elem.MarkerSymbol(3))
solstice_diamond:MoveTo(0, 0)
solstice_marker:Add(solstice_diamond, elem.color.None, 0, solstice_color, elem.property.Fill)

local march_eot, march_decl = solar_position(80)
local june_eot, june_decl = solar_position(172)
local september_eot, september_decl = solar_position(266)
local december_eot, december_decl = solar_position(355)
for _, point in ipairs({{march_eot, march_decl}, {september_eot, september_decl}}) do
    plot:AddGroup(equinox_marker, elem.Affine.Translation(point[1], point[2]))
end
for _, point in ipairs({{june_eot, june_decl}, {december_eot, december_decl}}) do
    plot:AddGroup(solstice_marker, elem.Affine.Translation(point[1], point[2]))
end

-- Annotation groups use data-space anchors but keep their labels and
-- connector lines in screen units, so they stay legible at any window size.
plot:AddAnnotation(callout("March equinox", -72, -30, true, equinox_color),
                   elem.Point.new(march_eot, march_decl))
plot:AddAnnotation(callout("September equinox", 72, 30, false, equinox_color),
                   elem.Point.new(september_eot, september_decl))
plot:AddAnnotation(callout("June solstice", -60, 30, true, solstice_color),
                   elem.Point.new(june_eot, june_decl))
plot:AddAnnotation(callout("December solstice", 64, -24, false, solstice_color),
                   elem.Point.new(december_eot, december_decl))

-- Every legend entry is an ordinary group, so it can mix line samples,
-- markers, glyphs, and any other drawing operation.
local legend = elem.Legend.new()
legend:Add(line_entry("Noontime Sun", sun_color, 2.5))
legend:Add(marker_entry("First of each month", sun_color, 0, 5))
legend:Add(marker_entry("Equinox", equinox_color, 0, 11))
legend:Add(marker_entry("Solstice", solstice_color, 3, 11))
legend:Add(reference_entry())
plot:SetLegend(legend, elem.LegendLocation.Right)

local window = elem.Window.new()
window:Attach(plot, "")
window:Start(980, 680, elem.WindowResize)
window:Wait()
return 0
