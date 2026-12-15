#include "elem/elem.h"
#include "elem_plot.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

extern "C" int exercise_c_ticks(elem_plot*);

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

struct recording_canvas : virtual_canvas {
    struct segment { double x1, y1, x2, y2; };
    std::vector<std::string> labels;
    std::vector<std::pair<double, double>> anchors;
    std::vector<segment> lines;
    void draw(elem_object& object, agg::rgba8) override {
        if (auto* text = dynamic_cast<graphics::text*>(&object)) {
            double x, y, x2, y2;
            text->bounding_box(&x, &y, &x2, &y2);
            labels.emplace_back(text->get_text());
            anchors.emplace_back(x, y);
        }
    }
    void draw_outline_noaa(elem_object& object, agg::rgba8) override {
        double x, y, px = 0, py = 0;
        object.rewind(0);
        for (auto cmd = object.vertex(&x, &y); !agg::is_stop(cmd); cmd = object.vertex(&x, &y)) {
            if (agg::is_line_to(cmd)) lines.push_back({px, py, x, y});
            px = x; py = y;
        }
    }
    void draw_noaa(elem_object& object, agg::rgba8 color) override { draw(object, color); }
    void clip_logical_area(const agg::rect_i&) override {}
    void reset_clipping() override {}
};

recording_canvas render(graphics::plot& plot, plot_render_info& info, const plot_view& view = {}) {
    recording_canvas canvas;
    graphics::plot::drawing_context lock(plot);
    plot.draw(lock, canvas, agg::rect_i(0, 0, 1000, 600), &info, view);
    return canvas;
}

bool has_label(const recording_canvas& canvas, const char* label) {
    return std::find(canvas.labels.begin(), canvas.labels.end(), label) != canvas.labels.end();
}

std::pair<double, double> anchor(const recording_canvas& canvas, const char* label) {
    const auto it = std::find(canvas.labels.begin(), canvas.labels.end(), label);
    require(it != canvas.labels.end(), "missing label anchor");
    return canvas.anchors[it - canvas.labels.begin()];
}

bool has_x_tick(const recording_canvas& canvas, double x) {
    for (const auto& line : canvas.lines)
        if (std::abs(line.x1 - x) < 1e-6 && std::abs(line.x2 - x) < 1e-6 &&
            std::abs(std::abs(line.y2 - line.y1) - 5) < 1e-6) return true;
    return false;
}

std::string svg(elem::Plot& plot) {
    const char* name = "custom-ticks-test.svg";
    require(plot.WriteSvg(name, 1000, 600), "SVG export failed");
    std::ifstream input(name);
    std::string result{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    input.close();
    std::remove(name);
    return result;
}

void test_c_api() {
    auto* plot = elem_plot_new(elem_plot_show_units);
    elem_plot_set_limits(plot, 0, 0, 11, 10);
    require(exercise_c_ticks(plot), "C validation failed");
    const auto& y = plot->get_axis(graphics::y_axis);
    require(y.use_categories && y.categories.size() == 3 && y.categories[0].value == 2 &&
            y.categories[0].text == "low", "C input was not copied");

    double x[] = {10, 1, 2};
    const char* labels[] = {"ten", "one", "two"};
    auto generation = plot->layout_generation();
    require(elem_plot_set_axis_ticks(plot, elem_x_axis, x, 3, labels, 3) &&
            plot->layout_generation() > generation, "custom ticks did not invalidate layout");
    plot_render_info info;
    auto canvas = render(*plot, info);
    const auto& area = info.active_area;
    require(canvas.lines.size() == 8 && info.visible_bounds.x1 == 0 && info.visible_bounds.x2 == 11,
            "custom ticks added extra marks or changed data limits");
    for (double v : {1., 2., 10.})
        require(has_x_tick(canvas, area.tx + area.sx * v / 11), "tick not at its numeric position");
    require(has_label(canvas, "one") && has_label(canvas, "two") && has_label(canvas, "ten") &&
            has_label(canvas, "low"), "custom labels missing");
    const double one = anchor(canvas, "one").first, two = anchor(canvas, "two").first;
    const double ten = anchor(canvas, "ten").first;
    require(std::abs(one - (area.tx + area.sx / 11)) < 1e-6 &&
            std::abs((ten - two) - 8 * (two - one)) < 1e-6 &&
            std::abs(anchor(canvas, "low").second - (area.ty + area.sy * 2 / 10)) < 1e-6,
            "labels are not anchored to numeric positions on both axes");
    require(canvas.labels[0] == "one" && canvas.labels[1] == "two" && canvas.labels[2] == "ten",
            "out-of-order ticks were not sorted for layout");

    const char* replacement[] = {"C", "A", "B"};
    require(elem_plot_set_axis_ticks(plot, elem_x_axis, x, 3, replacement, 3), "replacement failed");
    canvas = render(*plot, info);
    require(has_label(canvas, "A") && has_label(canvas, "B") && has_label(canvas, "C") &&
            !has_label(canvas, "one") && has_label(canvas, "low"), "replacement affected wrong labels");
    generation = plot->layout_generation();
    double invalid[] = {1, std::numeric_limits<double>::infinity(), 10};
    require(!elem_plot_set_axis_ticks(plot, elem_x_axis, invalid, 3, labels, 3) &&
            plot->layout_generation() == generation, "invalid tick changed layout");
    canvas = render(*plot, info);
    require(has_label(canvas, "A") && !has_label(canvas, "one"), "invalid tick changed labels");

    const agg::rect_d view{1.5, 0, 10.5, 10};
    canvas = render(*plot, info, {&view});
    require(!has_label(canvas, "A") && has_label(canvas, "B") && has_label(canvas, "C"),
            "custom ticks ignored the visible range");
    require(elem_plot_set_axis_ticks(plot, elem_x_axis, nullptr, 0, nullptr, 0), "empty ticks failed");
    canvas = render(*plot, info);
    require(!has_label(canvas, "A") && !has_label(canvas, "0") && has_label(canvas, "low"),
            "empty custom ticks did not suppress automatic ticks");
    generation = plot->layout_generation();
    require(elem_plot_reset_axis_ticks(plot, elem_x_axis) && plot->layout_generation() > generation,
            "reset did not invalidate layout");
    canvas = render(*plot, info);
    require(has_label(canvas, "0") && !has_label(canvas, "A") && has_label(canvas, "low"),
            "automatic ticks not restored independently");
    const double old_left = info.active_area.tx;
    double y_pos[] = {5};
    const char* wide[] = {"a much longer vertical axis label"};
    require(elem_plot_set_axis_ticks(plot, elem_y_axis, y_pos, 1, wide, 1), "wide label failed");
    canvas = render(*plot, info);
    require(has_label(canvas, wide[0]) && info.active_area.tx > old_left,
            "replacement did not recompute axis layout");
    require(elem_plot_reset_axis_ticks(plot, elem_y_axis), "Y reset failed");

    require(elem_plot_set_axis_logarithmic(plot, elem_x_axis, true) == false,
            "log scale accepted incompatible limits");
    elem_plot_set_limits(plot, 1, 0, 100, 10);
    require(elem_plot_set_axis_logarithmic(plot, elem_x_axis, true), "log scale failed");
    double log_ticks[] = {1, 10, 100};
    require(elem_plot_set_axis_ticks(plot, elem_x_axis, log_ticks, 3, labels, 3), "log ticks failed");
    canvas = render(*plot, info);
    require(has_x_tick(canvas, info.active_area.tx + info.active_area.sx / 2), "log tick not projected");
    double zero[] = {0};
    require(!elem_plot_set_axis_ticks(plot, elem_x_axis, zero, 1, labels, 1), "log accepted zero");
    require(elem_plot_set_axis_logarithmic(plot, elem_x_axis, false), "linear scale failed");
    require(elem_plot_set_axis_ticks(plot, elem_x_axis, zero, 1, labels, 1), "linear zero failed");
    require(!elem_plot_set_axis_logarithmic(plot, elem_x_axis, true), "log accepted existing zero tick");
    elem_plot_free(plot);
}

void test_cpp_api() {
    elem::Plot plot;
    plot.SetLimits(0, 0, 11, 10);
    std::vector<double> positions{1, 2, 10};
    std::vector<std::string> labels{"first", "second", "third"};
    require(plot.SetAxisTicks(elem::xAxis, positions, labels), "C++ ticks failed");
    labels[0] = "mutated";
    positions[0] = 50;
    elem::Plot copy(plot);
    require(!plot.SetAxisTicks(elem::xAxis, {1, 2}, {"mismatch"}), "C++ count mismatch accepted");
    auto output = svg(copy);
    require(output.find("first</tspan>") != std::string::npos &&
            output.find("mutated</tspan>") == std::string::npos, "C++ plot copy lost custom labels");
    require(plot.SetAxisTicks(elem::xAxis, {1, 2, 10}, {"new1", "new2", "new3"}), "C++ replacement failed");
    require(svg(copy).find("first</tspan>") != std::string::npos, "plot copy shares ticks");
    require(plot.ResetAxisTicks(elem::xAxis), "C++ reset failed");
    output = svg(plot);
    require(output.find("new1</tspan>") == std::string::npos && output.find(">0</tspan>") != std::string::npos,
            "C++ reset did not restore automatic labels");
}
}

int main() {
    try {
        elem::InitializeFonts();
        test_c_api();
        test_cpp_api();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "custom ticks: %s\n", error.what());
        return 1;
    }
    return 0;
}
