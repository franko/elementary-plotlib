#include "elem/elem.h"

int main() {
    using namespace elem;
    InitializeFonts();

    Plot plot;
    plot.SetTheme(Theme(ThemePreset::Slate));
    plot.SetTitle("North Ridge Solar  |  Monthly energy harvest");
    plot.SetXAxisTitle("Month");
    plot.SetYAxisTitle("Energy (MWh)");
    plot.SetGrid();

    const std::vector<std::string> months = {
        "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
    };
    const double generation[] = {44, 49, 64, 82, 98, 114, 121, 111, 92, 73, 54, 45};
    const double seasonal_mean[] = {42, 48, 61, 76, 91, 103, 107, 100, 86, 69, 53, 43};
    const double site_target[] = {85, 85, 85, 85, 85, 85, 85, 85, 85, 85, 85, 85};

    const auto current = SeriesOptions{}
        .Label("2025 generation")
        .Color(color::RGB(105, 216, 255))
        .Width(2.8)
        .MarkerSize(7)
        .Callouts({"", "", "", "", "", "", "RECORD 121 MWh", "", "", "", "", ""})
        .CalloutOffset(14, -26);
    const auto normal = SeriesOptions{}
        .Label("5-year seasonal mean")
        .Color(color::RGB(255, 190, 96))
        .Width(1.8);
    const auto target = SeriesOptions{}
        .Label("Site target (85 MWh)")
        .Color(color::RGB(194, 164, 255))
        .Width(1.6);

    if (!plot.AddCategories(months, generation, "-o", current) ||
        !plot.AddCategories(months, seasonal_mean, "--", normal) ||
        !plot.AddY(site_target, ":", target) ||
        !plot.AutoLegend()) return 1;

    // Leave room for the category labels and show the seasonal rise clearly.
    plot.SetLimits(-0.5, 35, 11.5, 135);
    plot.Show(1000, 600, WindowResize | WindowNavigation);
    plot.Wait();
    return 0;
    //return plot.WriteSvg("plot-series.svg", 1000, 600) &&
    //       plot.WritePng("plot-series.png", 1000, 600) ? 0 : 1;
}
