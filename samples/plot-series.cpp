#include "elem/elem.h"

int main() {
    using namespace elem;
    InitializeFonts();
    Plot p;
    p.SetTitle("Weekly output");
    p.SetYAxisTitle("Units");
    p.SetGrid();
    const double actual[] = {22, 30, 18, 32, 36};
    const double target[] = {24, 26, 28, 30, 32};
    if (!p.AddY(target, "--", SeriesOptions{}.Label("Target")) ||
        !p.AddCategories({"Mon", "Tue", "Wed", "Thu", "Fri"}, actual, "-o",
                         SeriesOptions{}.Label("Output").Callouts({"", "", "Downtime", "", ""})) ||
        !p.AutoLegend()) return 1;
    return p.WriteSvg("plot-series.svg", 800, 450) && p.WritePng("plot-series.png", 800, 450) ? 0 : 1;
}
