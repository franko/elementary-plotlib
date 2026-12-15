#include "plot.h"
#include "elem/elem_cpp.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

struct recording_canvas : virtual_canvas {
    std::vector<unsigned> colors;
    void record(agg::rgba8 c) { colors.push_back((unsigned(c.r) << 24) | (unsigned(c.g) << 16) | (unsigned(c.b) << 8) | c.a); }
    void draw(elem_object&, agg::rgba8 c) override { record(c); }
    void draw_outline_noaa(elem_object&, agg::rgba8 c) override { record(c); }
    void draw_noaa(elem_object&, agg::rgba8 c) override { record(c); }
    void clip_logical_area(const agg::rect_i&) override {}
    void reset_clipping() override {}
};

int main() {
    elem_plot_theme t{};
    assert(!elem_plot_theme_preset(-1, &t));
    assert(!elem_plot_theme_preset(elem_theme_dark, nullptr));
    assert(elem_plot_theme_preset(elem_theme_dark, &t));
    t = {0x112233ff, 0x223344ff, 0x334455ff, 0x445566ff, 0x556677ff, 0x667788ff};
    graphics::plot p(graphics::plot::show_units);
    p.set_title("Title");
    p.set_limits({1, 1, 100, 100});
    p.set_axis_logarithmic(graphics::x_axis, true);
    p.set_grid(true);
    p.set_theme(t);
    graphics::plot copy(p);
    assert(copy.theme().background == t.background);
    recording_canvas canvas;
    plot_render_info info;
    graphics::plot::drawing_context lock(copy);
    copy.draw(lock, canvas, agg::rect_i(0, 0, 600, 400), &info);
    for (unsigned c : {t.background, t.title, t.axis, t.labels, t.major_grid, t.minor_grid})
        assert(std::find(canvas.colors.begin(), canvas.colors.end(), c) != canvas.colors.end());

    elem::Plot public_plot;
    assert(public_plot.SetTheme(t));
    elem::Plot public_copy(public_plot);
    assert(public_copy.GetTheme().background == t.background);
    auto invalid = t;
    invalid.background &= 0xffffff00;
    assert(!public_plot.SetTheme(invalid));
    assert(public_plot.GetTheme().background == t.background);
    assert(elem::Theme(elem::ThemePreset::Default).background == 0xffffffff);
    assert(public_plot.WriteSvg("theme-test.svg", 240, 160));
    std::ifstream svg("theme-test.svg");
    const std::string contents{std::istreambuf_iterator<char>(svg), std::istreambuf_iterator<char>()};
    svg.close();
    assert(contents.find("112233") != std::string::npos || contents.find("17,34,51") != std::string::npos);
    std::remove("theme-test.svg");
    assert(public_plot.WriteBmp("theme-test.bmp", 240, 160));
    std::ifstream bmp("theme-test.bmp", std::ios::binary);
    bmp.seekg(54 + 3 * 5);
    unsigned char pixel[3]{};
    bmp.read(reinterpret_cast<char*>(pixel), 3);
    assert(pixel[0] == 0x33 && pixel[1] == 0x22 && pixel[2] == 0x11);
    bmp.close();
    std::remove("theme-test.bmp");
}
