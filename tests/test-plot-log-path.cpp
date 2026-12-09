#include "elem/elem.h"

namespace {

using namespace elem;

const Color line_color = color::RGB(0, 105, 150);
const Color sample_color = color::RGB(188, 81, 33);
const Color shape_fill = color::RGB(219, 237, 247);
const Color control_color = color::RGB(114, 68, 153);

void set_axes(Plot& plot, bool log_x, const char* title, float y_max)
{
    plot.SetAxisLogarithmic(xAxis, log_x);
    plot.SetTitle(title);
    plot.SetXAxisTitle(log_x ? "x (log scale)" : "x (linear scale)");
    plot.SetYAxisTitle("y (linear scale)");
    plot.SetLimits(0.8f, 0, 125, y_max);
}

void add_sampled_line(Plot& linear, Plot& log_x)
{
    constexpr double samples[] = {1, 2, 4, 8, 12, 24, 40, 55, 75, 100};
    Path line;
    Markers vertices(4, MarkerSymbol(0));
    line.MoveTo(samples[0], 1 + 0.08 * samples[0]);
    for (double x : samples) {
        const double y = 1 + 0.08 * x;
        if (x != samples[0]) {
            line.LineTo(x, y);
        }
        vertices.MoveTo(x, y);
    }

    // The points are collinear on the left. On the right, the orange dots
    // show where the slope changes; each blue segment is still straight.
    for (Plot* plot : {&linear, &log_x}) {
        plot->AddStroke(line, line_color, 2.5);
        plot->Add(vertices, color::None, 0, sample_color, property::Fill);
    }
}

void add_shape(Plot& linear, Plot& log_x)
{
    constexpr Point start{96, 5}, end{4, 5};
    constexpr Point control1{96, 12}, control2{4, 12};
    CurvePath shape;
    shape.MoveTo(end.x, end.y);
    shape.LineTo(16, 1);
    shape.LineTo(84, 1);
    shape.LineTo(start.x, start.y);
    shape.Curve4(control1.x, control1.y, control2.x, control2.y, end.x, end.y);
    shape.ClosePolygon();

    DashPath control_polygon{4, 3};
    control_polygon.MoveTo(start.x, start.y);
    control_polygon.LineTo(control1.x, control1.y);
    control_polygon.LineTo(control2.x, control2.y);
    control_polygon.LineTo(end.x, end.y);
    Markers controls(8, MarkerSymbol(1));
    controls.MoveTo(control1.x, control1.y);
    controls.MoveTo(control2.x, control2.y);

    // The dashed line marks the symmetry axis in data space. On log X,
    // the left side expands, the right side compresses, and the roof skews.
    DashPath center{5, 4};
    center.MoveTo(50, 0);
    center.LineTo(50, 12);
    for (Plot* plot : {&linear, &log_x}) {
        plot->Add(shape, line_color, 2.5, shape_fill);
        plot->AddStroke(center, sample_color, 1.5);
        plot->AddStroke(control_polygon, control_color, 1.25);
        plot->Add(controls, color::None, 0, control_color, property::Fill);
    }
}

} // namespace

ELEM_USER_MAIN() {
    using namespace elem;
    Plot linear_line(Plot::ShowUnits), log_line(Plot::ShowUnits);
    set_axes(linear_line, false, "y = 0.08x + 1 (10 samples)", 10);
    set_axes(log_line, true, "Same samples on log X", 10);
    add_sampled_line(linear_line, log_line);

    Plot linear_shape(Plot::ShowUnits), log_shape(Plot::ShowUnits);
    set_axes(linear_shape, false, "Bezier roof with control points", 14);
    set_axes(log_shape, true, "Same roof and control points on log X", 14);
    add_shape(linear_shape, log_shape);

    Window line_window("h.."), shape_window("h..");
    if (line_window.Attach(linear_line, "1") < 0 || line_window.Attach(log_line, "2") < 0 ||
        shape_window.Attach(linear_shape, "1") < 0 || shape_window.Attach(log_shape, "2") < 0) {
        return 1;
    }
    line_window.Start(1000, 420, WindowResize | WindowNavigation);
    shape_window.Start(1000, 420, WindowResize | WindowNavigation);
    line_window.Wait();
    shape_window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
