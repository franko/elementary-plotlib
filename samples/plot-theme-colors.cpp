#include "elem/elem.h"

using namespace elem;

namespace {
void setup(Plot& plot, ThemePreset preset, const char* title) {
    const PlotTheme theme = Theme(preset);
    plot.SetTheme(theme);
    plot.SetTitle(title);
    plot.SetLimits(0, 0, ThemeColorCount + 2, 2);
    // The last two strokes repeat indices 0 and 1 through palette wrapping.
    for (std::size_t i = 0; i < ThemeColorCount + 2; ++i) {
        const double x = static_cast<double>(i);
        plot.AddStroke(Path{{x + 0.1, 1}, {x + 0.9, 1}}, ThemeColor(theme, i), 5);
    }
}
}

ELEM_USER_MAIN() {
    Plot standard, dark, slate, cream;
    setup(standard, ThemePreset::Default, "Default");
    setup(dark, ThemePreset::Dark, "Dark");
    setup(slate, ThemePreset::Slate, "Slate");
    setup(cream, ThemePreset::Cream, "Cream");
    Window window("v....");
    if (window.Attach(standard, "1") < 0 || window.Attach(dark, "2") < 0 ||
        window.Attach(slate, "3") < 0 || window.Attach(cream, "4") < 0) return 1;
    window.Start(1000, 850, WindowResize);
    window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
