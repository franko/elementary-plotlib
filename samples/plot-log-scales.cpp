#include <cmath>
#include <complex>
#include <utility>

#include "elem/elem.h"

namespace {

using namespace elem;

constexpr double pi = 3.14159265358979323846;
constexpr double inductance = 1e-3;  // H
constexpr double capacitance = 1e-6; // F
constexpr int first_decade = 2, last_decade = 6;
constexpr float first_frequency = 100, last_frequency = 1'000'000;
constexpr float min_gain = 1e-5f, max_gain = 10;
constexpr float min_phase = -180, max_phase = 0;

const Color grid_color = color::RGB(220, 227, 236);
const Color guide_color = color::RGB(130, 146, 164);

// Series RLC, driven by an ideal voltage source, with output across C.
// Z_C / (Z_R + Z_L + Z_C) = 1 / (1 - omega^2 LC + j omega RC).
std::complex<double> transfer(double frequency, double resistance)
{
    const double omega = 2 * pi * frequency;
    return 1.0 / std::complex<double>(1 - omega * omega * inductance * capacitance,
                                      omega * resistance * capacitance);
}

void add_frequency_guides(Plot& plot, double bottom, double top, double reference)
{
    Path grid;
    for (int decade = first_decade + 1; decade < last_decade; ++decade) {
        const double frequency = std::pow(10.0, decade);
        grid.MoveTo(frequency, bottom);
        grid.LineTo(frequency, top);
    }
    plot.AddStroke(std::move(grid), grid_color, 1);

    const double natural_frequency = 1 / (2 * pi * std::sqrt(inductance * capacitance));
    DashPath guides{5, 4};
    guides.MoveTo(natural_frequency, bottom);
    guides.LineTo(natural_frequency, top);
    guides.MoveTo(first_frequency, reference);
    guides.LineTo(last_frequency, reference);
    plot.AddStroke(std::move(guides), guide_color, 1);
}

void add_response(Plot& gain_plot, Plot& phase_plot, Legend& legend,
                  double resistance, Color ink, const char* name)
{
    Path gain, phase;
    constexpr int intervals = 400;
    for (int i = 0; i <= intervals; ++i) {
        // Sample uniformly in log frequency, but give the plot values in Hz.
        const double decade = first_decade + double(i) / intervals * (last_decade - first_decade);
        const double frequency = std::pow(10.0, decade);
        const auto response = transfer(frequency, resistance);
        const double amplitude = std::abs(response);
        const double degrees = std::arg(response) * 180 / pi;
        if (i == 0) {
            gain.MoveTo(frequency, amplitude);
            phase.MoveTo(frequency, degrees);
        } else {
            gain.LineTo(frequency, amplitude);
            phase.LineTo(frequency, degrees);
        }
    }
    gain_plot.AddStroke(std::move(gain), ink, 2.5);
    phase_plot.AddStroke(std::move(phase), ink, 2.5);

    Group entry;
    entry.AddStroke(Path{{0, 0}, {24, 0}}, ink, 2.5);
    Text label(name, 13, 0, 0.5);
    label.SetPosition(32, 0);
    entry.Add(std::move(label), color::None, 0, color::Black, property::Fill);
    legend.Add(std::move(entry));
}

} // namespace

ELEM_USER_MAIN() {
    using namespace elem;
    Plot gain(Plot::ShowUnits | Plot::ClipRegion);
    Plot phase(Plot::ShowUnits | Plot::ClipRegion);
    gain.SetGrid();
    phase.SetGrid();
    gain.SetAxisLogarithmic(xAxis);
    gain.SetAxisLogarithmic(yAxis);
    phase.SetAxisLogarithmic(xAxis);
    gain.SetLimits(first_frequency, min_gain, last_frequency, max_gain);
    phase.SetLimits(first_frequency, min_phase, last_frequency, max_phase);

    gain.SetTitle("Series RLC low-pass  |  L = 1 mH, C = 1 uF");
    gain.SetXAxisTitle("Frequency (Hz)");
    gain.SetYAxisTitle("Voltage gain (V/V)");
    phase.SetTitle("Phase response  |  dashed marker: LC natural frequency (5.03 kHz)");
    phase.SetXAxisTitle("Frequency (Hz)");
    phase.SetYAxisTitle("Phase (degrees)");

    add_frequency_guides(gain, min_gain, max_gain, 1);
    add_frequency_guides(phase, min_phase, max_phase, -90);

    Legend legend;
    add_response(gain, phase, legend, 10, color::RGB(0, 116, 139), "10 ohm  /  resonant");
    add_response(gain, phase, legend, 47, color::RGB(193, 81, 37), "47 ohm  /  no gain peak");
    gain.SetLegend(std::move(legend), LegendLocation::InsideTopRight);

    Window window("v..");
    if (window.Attach(gain, "1") < 0 || window.Attach(phase, "2") < 0) {
        return 1;
    }
    window.Start(980, 800, WindowResize | WindowNavigation);
    window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
