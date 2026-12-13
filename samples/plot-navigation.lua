local exp, sin = math.exp, math.sin

local plot = elem.Plot.new()
plot:SetTitle("Damped sine wave")
plot:SetXAxisTitle("Time")
plot:SetYAxisTitle("Amplitude")
plot:AddStroke(elem.FxLine(0.0, 20.0, function(t)
    return exp(-t / 8.0) * sin(2.0 * t)
end), elem.color.Blue, 1.5, elem.property.Stroke)

-- Both slots show the same plot. Pan or zoom one to compare it with the other.
local window = elem.Window.new()
window:SetLayout("h..")
window:Attach(plot, "1")
window:Attach(plot, "2")
window:Start(900, 460, elem.flags(elem.WindowResize, elem.WindowNavigation))
window:Wait()
