local pi = math.pi
local sqrt = math.sqrt
local atan2 = math.atan2

local inductance = 1e-3          -- H
local capacitance = 1e-6         -- F
local first_decade, last_decade = 2, 6
local first_frequency, last_frequency = 100, 1000000
local min_gain, max_gain = 1e-5, 10
local min_phase, max_phase = -180, 0

local grid_color = elem.color.RGB(220, 227, 236)
local guide_color = elem.color.RGB(130, 146, 164)

-- Series RLC, driven by an ideal voltage source, with output across C.
-- Z_C / (Z_R + Z_L + Z_C) = 1 / (1 - omega^2 LC + j omega RC).
local function transfer(frequency, resistance)
    local omega = 2 * pi * frequency
    local real = 1 - omega * omega * inductance * capacitance
    local imaginary = omega * resistance * capacitance
    local amplitude = 1 / sqrt(real * real + imaginary * imaginary)
    local degrees = atan2(-imaginary, real) * 180 / pi
    return amplitude, degrees
end

local function line(x1, y1, x2, y2)
    local path = elem.Path.new()
    path:MoveTo(x1, y1)
    path:LineTo(x2, y2)
    return path
end

local function add_frequency_guides(plot, bottom, top, reference)
    local grid = elem.Path.new()
    for decade = first_decade + 1, last_decade - 1 do
        local frequency = 10.0 ^ decade
        grid:MoveTo(frequency, bottom)
        grid:LineTo(frequency, top)
    end
    plot:AddStroke(grid, grid_color, 1)

    local natural_frequency = 1 / (2 * pi * sqrt(inductance * capacitance))
    local guides = elem.DashPath.new()
    guides:AddDash(5, 4)
    guides:MoveTo(natural_frequency, bottom)
    guides:LineTo(natural_frequency, top)
    guides:MoveTo(first_frequency, reference)
    guides:LineTo(last_frequency, reference)
    plot:AddStroke(guides, guide_color, 1)
end

local function add_response(gain_plot, phase_plot, legend, resistance, ink, name)
    local gain = elem.Path.new()
    local phase = elem.Path.new()
    local intervals = 400
    for i = 0, intervals do
        -- Sample uniformly in log frequency, but give the plot values in Hz.
        local decade = first_decade + i / intervals * (last_decade - first_decade)
        local frequency = 10.0 ^ decade
        local amplitude, degrees = transfer(frequency, resistance)
        if i == 0 then
            gain:MoveTo(frequency, amplitude)
            phase:MoveTo(frequency, degrees)
        else
            gain:LineTo(frequency, amplitude)
            phase:LineTo(frequency, degrees)
        end
    end
    gain_plot:AddStroke(gain, ink, 2.5)
    phase_plot:AddStroke(phase, ink, 2.5)

    local entry = elem.Group.new()
    entry:AddStroke(line(0, 0, 24, 0), ink, 2.5)
    local label = elem.Text.new(name, 13, 0, 0.5)
    label:SetPosition(32, 0)
    entry:Add(label, elem.color.None, 0, elem.color.Black, elem.property.Fill)
    legend:Add(entry)
end

local gain = elem.Plot.new(elem.flags(elem.Plot.ShowUnits, elem.Plot.ClipRegion))
local phase = elem.Plot.new(elem.flags(elem.Plot.ShowUnits, elem.Plot.ClipRegion))
gain:SetAxisLogarithmic(elem.xAxis)
gain:SetAxisLogarithmic(elem.yAxis)
phase:SetAxisLogarithmic(elem.xAxis)
gain:SetLimits(first_frequency, min_gain, last_frequency, max_gain)
phase:SetLimits(first_frequency, min_phase, last_frequency, max_phase)

gain:SetTitle("Series RLC low-pass  |  L = 1 mH, C = 1 uF")
gain:SetXAxisTitle("Frequency (Hz)")
gain:SetYAxisTitle("Voltage gain (V/V)")
phase:SetTitle("Phase response  |  dashed marker: LC natural frequency (5.03 kHz)")
phase:SetXAxisTitle("Frequency (Hz)")
phase:SetYAxisTitle("Phase (degrees)")

add_frequency_guides(gain, min_gain, max_gain, 1)
add_frequency_guides(phase, min_phase, max_phase, -90)

local legend = elem.Legend.new()
add_response(gain, phase, legend, 10, elem.color.RGB(0, 116, 139), "10 ohm  /  resonant")
add_response(gain, phase, legend, 47, elem.color.RGB(193, 81, 37), "47 ohm  /  no gain peak")
gain:SetLegend(legend, elem.LegendLocation.InsideTopRight)

local window = elem.Window.new()
window:SetLayout("v..")
if window:Attach(gain, "1") < 0 or window:Attach(phase, "2") < 0 then
    return 1
end
window:Start(980, 800, elem.flags(elem.WindowResize, elem.WindowNavigation))
window:Wait()
return 0
