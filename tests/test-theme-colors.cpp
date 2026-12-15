#include "elem/elem_cpp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" int exercise_c_theme_colors(void);

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

double luminance(elem::Color c) {
    auto linear = [](unsigned value) {
        const double s = value / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear((c >> 24) & 255) + 0.7152 * linear((c >> 16) & 255) +
           0.0722 * linear((c >> 8) & 255);
}

double contrast(elem::Color a, elem::Color b) {
    double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

void check_theme(elem::PlotTheme theme, bool distinct) {
    std::vector<elem::Color> colors;
    for (std::size_t i = 0; i < elem::ThemeColorCount; ++i) {
        const elem::Color color = elem::ThemeColor(theme, i);
        require((color & 255) == 255, "palette color is not opaque");
        require(contrast(color, theme.background) >= 3.0, "insufficient contrast");
        require(color == elem::ThemeColor(theme, i) &&
                color == elem_plot_theme_color(&theme, i + elem::ThemeColorCount),
                "palette is not deterministic or does not wrap");
        (void)elem::ThemeColor(theme, i + 1);
        require(color == elem::ThemeColor(theme, i), "another index changed the color");
        if (distinct) require(std::find(colors.begin(), colors.end(), color) == colors.end(),
                              "built-in theme palette has duplicate colors");
        colors.push_back(color);
    }
    const std::size_t last = std::numeric_limits<std::size_t>::max();
    require(elem::ThemeColor(theme, last) == elem::ThemeColor(theme, last % elem::ThemeColorCount),
            "large index did not wrap");
    auto modified = theme;
    modified.title ^= 0xffffff00;
    modified.major_grid ^= 0xffffff00;
    require(elem::ThemeColor(theme, 0) == elem::ThemeColor(modified, 0),
            "non-background theme fields changed the palette");
}

void check_strokes(elem::ThemePreset preset) {
    const auto theme = elem::Theme(preset);
    elem::Plot plot;
    require(plot.SetTheme(theme), "could not set theme");
    plot.SetLimits(0, 0, elem::ThemeColorCount + 2, 2);
    for (std::size_t i = 0; i < elem::ThemeColorCount + 2; ++i) {
        const double x = static_cast<double>(i);
        plot.AddStroke(elem::Path{{x + 0.1, 1}, {x + 0.9, 1}}, elem::ThemeColor(theme, i), 5);
    }
    const char* filename = "theme-colors-test.svg";
    require(plot.WriteSvg(filename, 1000, 200), "SVG export failed");
    std::ifstream input(filename);
    const std::string svg{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    input.close();
    std::remove(filename);
    for (std::size_t i = 0; i < elem::ThemeColorCount; ++i) {
        char stroke[32];
        std::snprintf(stroke, sizeof(stroke), "stroke:#%06X;", unsigned(elem::ThemeColor(theme, i) >> 8));
        const auto first = svg.find(stroke);
        require(first != std::string::npos, "palette stroke missing from SVG");
        if (i < 2) require(svg.find(stroke, first + 1) != std::string::npos,
                           "wrapped stroke missing from SVG");
    }
}
}

int main() {
    require(exercise_c_theme_colors(), "C API failed");
    for (auto preset : {elem::ThemePreset::Default, elem::ThemePreset::Dark,
                        elem::ThemePreset::Slate, elem::ThemePreset::Cream}) {
        check_theme(elem::Theme(preset), true);
        check_strokes(preset);
    }
    auto custom = elem::Theme(elem::ThemePreset::Default);
    // Exercise both palette choices and the mid-tone contrast adjustment.
    for (unsigned gray = 0; gray <= 255; ++gray) {
        custom.background = elem::color::RGB(gray, gray, gray);
        check_theme(custom, false);
    }
    for (elem::Color color : {0xff0000ffu, 0x00ff00ffu, 0x0000ffffu, 0xc05080ffu}) {
        custom.background = color;
        check_theme(custom, false);
    }
}
