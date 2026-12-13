#include <cmath>
#include <utility>

#include "elem/elem.h"

using namespace elem;

namespace {

constexpr double tau = 2.0 * 3.14159265358979323846;

const Color sun_color = color::RGB(199, 101, 31);
const Color equinox_color = color::RGB(31, 122, 140);
const Color solstice_color = color::RGB(176, 68, 65);
const Color ink = color::RGB(45, 58, 72);
const Color guide_color = color::RGB(158, 171, 185);
const Color grid_color = color::RGB(232, 237, 243);

struct SolarPoint {
    double equation_of_time;
    double declination;
};

// NOAA's compact solar-position approximation, evaluated at noon. The equation
// of time is in minutes and the declination is converted from radians to degrees.
SolarPoint solar_position(int day)
{
    const double gamma = tau / 365.0 * (day - 1 + 0.5);
    const double eot = 229.18 * (
        0.000075
        + 0.001868 * std::cos(gamma)
        - 0.032077 * std::sin(gamma)
        - 0.014615 * std::cos(2 * gamma)
        - 0.040849 * std::sin(2 * gamma));
    const double declination =
        0.006918
        - 0.399912 * std::cos(gamma)
        + 0.070257 * std::sin(gamma)
        - 0.006758 * std::cos(2 * gamma)
        + 0.000907 * std::sin(2 * gamma)
        - 0.002697 * std::cos(3 * gamma)
        + 0.00148 * std::sin(3 * gamma);
    return {eot, declination * 180.0 / (tau / 2.0)};
}

Group line_entry(const char* label, Color color, double width)
{
    Group entry;
    entry.AddStroke(Path{{0, 0}, {28, 0}}, color, width);
    Text text(label, 13, 0, 0.5);
    text.SetPosition(36, 0);
    entry.Add(std::move(text), color::None, 0, ink, property::Fill);
    return entry;
}

Group marker_entry(const char* label, Color color, int symbol, double size)
{
    Group entry;
    Markers marker(size, MarkerSymbol(symbol));
    marker.MoveTo(6, 0);
    entry.Add(std::move(marker), color::None, 0, color, property::Fill);
    Text text(label, 13, 0, 0.5);
    text.SetPosition(20, 0);
    entry.Add(std::move(text), color::None, 0, ink, property::Fill);
    return entry;
}

Group reference_entry()
{
    Group entry;
    DashPath sample{5, 4};
    sample.MoveTo(0, 0);
    sample.LineTo(28, 0);
    entry.AddStroke(std::move(sample), guide_color, 1);
    Text text("Mean noon / equator", 13, 0, 0.5);
    text.SetPosition(36, 0);
    entry.Add(std::move(text), color::None, 0, ink, property::Fill);
    return entry;
}

Group callout(const char* label, double dx, double dy, bool align_right, Color color)
{
    Group group;
    group.AddStroke(Path{{0, 0}, {dx, dy}}, color, 1.25);
    const double gap = dx < 0 ? -6 : 6;
    Text text(label, 12, align_right ? 1 : 0, 0.5);
    text.SetPosition(dx + gap, dy);
    group.Add(std::move(text), color::None, 0, ink, property::Fill);
    return group;
}

} // namespace

ELEM_USER_MAIN() {
    InitializeFonts();

    Plot plot(Plot::ShowUnits | Plot::ClipRegion);
    plot.SetTitle("Solar analemma | the Sun's noontime position through the year");
    plot.SetXAxisTitle("Equation of time (minutes)");
    plot.SetYAxisTitle("Solar declination (degrees)");
    plot.SetLimits(-20, -27, 20, 29);

    // A subtle data-space grid and the two reference axes are each assembled
    // once as a group and inserted with a single call.
    Group grid;
    for (int column = -15; column <= 15; column += 5) {
        grid.AddStroke(Path{{double(column), -27}, {double(column), 29}}, grid_color, 1);
    }
    for (int row = -20; row <= 20; row += 10) {
        grid.AddStroke(Path{{-20, double(row)}, {20, double(row)}}, grid_color, 1);
    }
    plot.AddGroup(std::move(grid));

    Group references;
    DashPath equator{5, 4};
    equator.MoveTo(-20, 0);
    equator.LineTo(20, 0);
    DashPath meridian{5, 4};
    meridian.MoveTo(0, -27);
    meridian.LineTo(0, 29);
    references.AddStroke(std::move(equator), guide_color, 1);
    references.AddStroke(std::move(meridian), guide_color, 1);
    plot.AddGroup(std::move(references));

    Path analemma;
    for (int day = 1; day <= 365; ++day) {
        const auto point = solar_position(day);
        if (day == 1) {
            analemma.MoveTo(point.equation_of_time, point.declination);
        } else {
            analemma.LineTo(point.equation_of_time, point.declination);
        }
    }
    plot.AddStroke(std::move(analemma), sun_color, 2.5);

    // Reuse one screen-sized marker group at many data positions. The group
    // placement moves the dots through data space without scaling their size.
    Group month_marker;
    Markers month_dot(5, MarkerSymbol(0));
    month_dot.MoveTo(0, 0);
    month_marker.Add(std::move(month_dot), color::None, 0, sun_color, property::Fill);
    for (int day : {1, 32, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335}) {
        const auto point = solar_position(day);
        plot.AddGroup(month_marker, Affine::Translation(point.equation_of_time, point.declination));
    }

    Group equinox_marker;
    Markers equinox_dot(11, MarkerSymbol(0));
    equinox_dot.MoveTo(0, 0);
    equinox_marker.Add(std::move(equinox_dot), color::None, 0, equinox_color, property::Fill);

    Group solstice_marker;
    Markers solstice_diamond(11, MarkerSymbol(3));
    solstice_diamond.MoveTo(0, 0);
    solstice_marker.Add(std::move(solstice_diamond), color::None, 0, solstice_color, property::Fill);

    const auto march = solar_position(80);
    const auto june = solar_position(172);
    const auto september = solar_position(266);
    const auto december = solar_position(355);
    for (const auto& point : {march, september}) {
        plot.AddGroup(equinox_marker, Affine::Translation(point.equation_of_time, point.declination));
    }
    for (const auto& point : {june, december}) {
        plot.AddGroup(solstice_marker, Affine::Translation(point.equation_of_time, point.declination));
    }

    // Annotation groups use data-space anchors but keep their labels and
    // connector lines in screen units, so they stay legible at any window size.
    plot.AddAnnotation(callout("March equinox", -72, -30, true, equinox_color),
                       Point{march.equation_of_time, march.declination});
    plot.AddAnnotation(callout("September equinox", 72, 30, false, equinox_color),
                       Point{september.equation_of_time, september.declination});
    plot.AddAnnotation(callout("June solstice", -60, 30, true, solstice_color),
                       Point{june.equation_of_time, june.declination});
    plot.AddAnnotation(callout("December solstice", 64, -24, false, solstice_color),
                       Point{december.equation_of_time, december.declination});

    // Every legend entry is an ordinary group, so it can mix line samples,
    // markers, glyphs, and any other drawing operation.
    Legend legend;
    legend.Add(line_entry("Noontime Sun", sun_color, 2.5));
    legend.Add(marker_entry("First of each month", sun_color, 0, 5));
    legend.Add(marker_entry("Equinox", equinox_color, 0, 11));
    legend.Add(marker_entry("Solstice", solstice_color, 3, 11));
    legend.Add(reference_entry());
    plot.SetLegend(std::move(legend), LegendLocation::Right);

    Window window;
    window.Attach(plot, "");
    window.Start(980, 680, WindowResize);
    window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
