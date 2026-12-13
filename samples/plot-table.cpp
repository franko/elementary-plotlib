#include "elem/elem.h"

using namespace elem;

namespace {

const Color ink = color::RGB(35, 52, 75);
const Color muted = color::RGB(86, 104, 126);

// A small chart is just another table cell. All charts use the same scale.
Group trend(Color color, std::initializer_list<double> readings)
{
    Group chart;
    Path line;
    double x = 0;
    for (double y : readings) {
        if (x == 0) line.MoveTo(x, y);
        else line.LineTo(x, y);
        x += 18;
    }
    chart.AddStroke(std::move(line), color, 2);
    return chart;
}

} // namespace

ELEM_USER_MAIN() {
    InitializeFonts();
    using Cell = Table::Cell;
    Table table;
    table.SetColumnGap(28);
    table.SetRowGap(22);
    table.SetColumnAlignment(1, Table::Align::Center);
    table.SetColumnAlignment(2, Table::Align::Right);
    table.SetColumnAlignment(3, Table::Align::Right);

    table.AddRow({Cell("Station", 14, muted), Cell("Last 7 days", 14, muted),
                  Cell("Today (mm)", 14, muted), Cell("Week (mm)", 14, muted)});

    // Labels and numbers share a baseline despite their different sizes.
    table.AddRow({Cell("North Ridge", 18, ink),
                  trend(color::RGB(25, 135, 138), {8, 15, 2, 0, 6, 18, 12}),
                  Cell("12", 22, ink), Cell("61", 18, ink)});
    table.AddRow({Cell("Bay", 18, ink),
                  trend(color::RGB(53, 111, 184), {22, 14, 18, 24, 19, 12, 3}),
                  Cell("3", 22, ink), Cell("112", 18, ink)});
    table.AddRow({Cell("Spring Valley", 18, ink),
                  trend(color::RGB(191, 104, 38), {0, 2, 8, 3, 0, 7, 16}),
                  Cell("16", 22, ink), Cell("36", 18, ink)});

    // Center the finished group on a data anchor, keeping its screen size.
    Plot plot(Plot::Options{0});
    plot.SetTitle("Rainfall by station");
    plot.SetLimits(0, 0, 1, 1);
    Group summary = table.Build();
    Bounds b;
    if (summary.GetScreenBounds(b)) {
        plot.AddAnnotation(std::move(summary), Point{0.5, 0.5},
                           Affine::Translation(-(b.x1 + b.x2) / 2, -(b.y1 + b.y2) / 2));
    }

    Window window;
    window.Attach(plot, "");
    window.Start(680, 320, WindowResize);
    window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
