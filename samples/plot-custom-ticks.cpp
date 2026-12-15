#include "elem/elem.h"

using namespace elem;

namespace {
void setup(Plot& plot, const char* title)
{
    plot.SetTitle(title);
    plot.SetLimits(0, 0, 11, 10);
    plot.SetGrid();
    plot.AddStroke(Path{{0, 0}, {11, 10}}, color::Blue, 2);
}
}

ELEM_USER_MAIN() {
    Plot initial, replaced, automatic;
    setup(initial, "1. Custom ticks at 1, 2 and 10");
    setup(replaced, "2. Replaced labels at the same positions");
    setup(automatic, "3. Automatic ticks restored");

    for (Plot* plot : {&initial, &replaced, &automatic}) {
        if (!plot->SetAxisTicks(xAxis, {1, 2, 10}, {"one", "two", "ten"}) ||
            !plot->SetAxisTicks(yAxis, {2, 5, 8}, {"low", "middle", "high"})) return 1;
    }
    if (!replaced.SetAxisTicks(xAxis, {1, 2, 10}, {"A", "B", "C"}) ||
        !replaced.SetAxisTicks(yAxis, {2, 5, 8}, {"L", "M", "H"}) ||
        !automatic.ResetAxisTicks(xAxis) || !automatic.ResetAxisTicks(yAxis)) return 1;

    Window window("v...");
    if (window.Attach(initial, "1") < 0 || window.Attach(replaced, "2") < 0 ||
        window.Attach(automatic, "3") < 0) return 1;
    window.Start(1000, 900, WindowResize | WindowNavigation);
    window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
