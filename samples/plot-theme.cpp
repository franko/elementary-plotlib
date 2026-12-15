#include <cmath>

#include "elem/elem.h"

using namespace elem;

// Change this to Default, Dark, Slate, or Cream and rebuild the sample.
constexpr ThemePreset selected_theme = ThemePreset::Cream;

ELEM_USER_MAIN() {
    Plot plot;
    auto theme = Theme(selected_theme);
    // Optional: override individual colors, for example:
    // theme.major_grid = color::RGB(100, 110, 120);
    plot.SetTheme(theme);
    plot.SetTitle("Color theme example");
    plot.SetXAxisTitle("Time");
    plot.SetYAxisTitle("Amplitude");
    plot.SetGrid();

    // Data colors are explicit and are not changed by the plot theme.
    const Color curve = (selected_theme == ThemePreset::Dark || selected_theme == ThemePreset::Slate)
        ? color::RGB(102, 195, 255) : color::RGB(0, 100, 170);
    plot.AddStroke(FxLine(0.0, 20.0, [](double t) {
        return std::exp(-t / 12.0) * std::sin(2.0 * t);
    }), curve, 2.0);

    plot.Show(800, 500, WindowResize | WindowNavigation);
    plot.Wait();
    return 0;
}

ELEM_GUI_LOOP()
