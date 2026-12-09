#include "canvas_path.h"
#include "canvas_dashed.h"
#include "canvas_markers.h"
#include "canvas_svg.h"
#include "image_buf.h"
#include "plot.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace {

using graphics::plot;
using graphics::text;

void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct recording_canvas : virtual_canvas {
    struct label {
        std::string content;
        double size;
        agg::rect_d ink;
    };

    std::vector<label> labels;
    std::vector<agg::vertex_d> outline;
    int tick_segments = 0;
    int elements = 0;
    plot_render_info info;

    void draw(elem_object& object, agg::rgba8) override {
        if (auto* value = dynamic_cast<text*>(&object)) {
            agg::rect_d bounds;
            require(value->ink_bounds(bounds), "visible label has no ink");
            labels.push_back({value->get_text(), value->text_height(), bounds});
        } else {
            ++elements;
        }
    }
    void draw_outline_noaa(elem_object& object, agg::rgba8) override {
        double x, y;
        object.rewind(0);
        for (auto cmd = object.vertex(&x, &y); !agg::is_stop(cmd); cmd = object.vertex(&x, &y)) {
            tick_segments += agg::is_line_to(cmd);
            if (agg::is_vertex(cmd)) {
                outline.emplace_back(x, y, cmd);
            }
        }
    }
    void draw_noaa(elem_object& object, agg::rgba8 color) override { draw(object, color); }
    void clip_logical_area(const agg::rect_i&) override {}
    void reset_clipping() override {}
};

recording_canvas render(plot& value, const agg::rect_i& slot, const plot_view& view = {})
{
    recording_canvas result;
    plot::drawing_context context(value);
    value.draw(context, result, slot, &result.info, view);
    return result;
}

int check_labels(const recording_canvas& result, const agg::rect_i& slot)
{
    int x_labels = 0;
    double previous_end = slot.x1;
    for (const auto& item : result.labels) {
        const auto& ink = item.ink;
        require(ink.x1 >= slot.x1 && ink.x2 <= slot.x2 &&
                ink.y1 >= slot.y1 && ink.y2 <= slot.y2, "text escaped its slot");
        if (item.content.rfind("X0", 0) == 0) {
            require(item.size == 14.0, "tick font changed size");
            require(ink.x1 >= previous_end, "adjacent tick labels overlap");
            previous_end = ink.x2;
            ++x_labels;
        } else if (item.content.rfind("Plot", 0) == 0) {
            require(item.size == 18.0, "plot title font changed size");
        } else if (item.content.rfind("Axis", 0) == 0) {
            require(item.size == 15.0, "axis title font changed size");
        } else {
            require(item.size == 14.0, "y tick font changed size");
        }
    }
    return x_labels;
}

void check_layout(plot& value)
{
    const agg::rect_i wide_slot{13, 17, 753, 437};
    const agg::rect_i narrow_slot{753, 17, 1023, 267};
    const auto wide = render(value, wide_slot);
    const auto narrow = render(value, narrow_slot);
    const int wide_labels = check_labels(wide, wide_slot);
    const int narrow_labels = check_labels(narrow, narrow_slot);
    require(wide_labels == 6 && narrow_labels > 0 && narrow_labels < wide_labels,
            "narrowing the slot did not thin the tick labels");
    require(wide.tick_segments == narrow.tick_segments, "thinning removed tick marks");
    require(std::any_of(narrow.labels.begin(), narrow.labels.end(), [](const auto& item) {
        return item.content.rfind("Axis", 0) == 0 && item.content.find("...") != std::string::npos;
    }), "long axis title was not shortened at its original font size");

    auto key = std::make_unique<graphics::legend>();
    auto swatch = std::make_unique<elem_path>();
    swatch->move_to(0, 0);
    swatch->line_to(100, 0);
    sg_group entry;
    entry.add(sg_element(swatch.release(), colors::black(), 2.0, colors::zero(),
                         graphics::property::stroke));
    key->add(std::move(entry));
    value.set_legend(std::move(key), plot_legend_right);
    const auto with_legend = render(value, wide_slot);
    require(with_legend.elements == 1 && with_legend.info.active_area.sx < wide.info.active_area.sx,
            "outside legend did not reserve space");
    require(check_labels(with_legend, wide_slot) > 0, "outside legend displaced all x labels");
    value.clear_legend(plot_legend_right);

    value.set_axis_labels_angle(graphics::x_axis, 0.55);
    const auto rotated = render(value, narrow_slot);
    require(check_labels(rotated, narrow_slot) > 0, "all rotated labels went missing");

    const agg::rect_i tiny_slot{13, 17, 138, 72};
    const auto tiny = render(value, tiny_slot);
    check_labels(tiny, tiny_slot);
    require(tiny.labels.size() == 1 && tiny.labels.front().content.find("...") != std::string::npos &&
            tiny.tick_segments == 0 && !plot_layout::is_area_defined(tiny.info.active_area),
            "tiny slot did not fall back to just its title");

    auto shape = std::make_unique<elem_path>();
    shape->move_to(0, 0);
    shape->line_to(10, 10);
    shape->line_to(0, 10);
    value.add(shape.release(), colors::black(), 0.0, colors::black());
    plot::drawing_context context(value);
    recording_canvas queue;
    opt_rect<double> damaged;
    value.draw_queue(context, queue, affine_matrix(tiny_slot), tiny.info, damaged);
    require(!damaged.is_defined() && queue.elements == 0, "queue drew into a collapsed plot");
    value.draw_queue(context, queue, affine_matrix(narrow_slot), rotated.info, damaged);
    require(queue.elements == 1 && damaged.is_defined(), "queue did not use the resized plot");
    const auto& area = rotated.info.active_area;
    require(std::abs(damaged.rect().x1 - area.tx) < 0.01 &&
            std::abs(damaged.rect().x2 - area.tx - area.sx) < 0.01,
            "layout changed data limits or queue placement");
    value.clear_drawing_queue();
}

void check_deep_zoom_labels()
{
    for (const auto& bounds : {agg::rect_d{1e-11, -2e-11, 2e-11, -1e-11},
                               agg::rect_d{0.012, -5e-12, 0.0120000001, 5e-12}}) {
        for (const auto& range : {std::pair{bounds.x1, bounds.x2}, std::pair{bounds.y1, bounds.y2}}) {
            const units ticks(range.first, range.second);
            units_iterator labels(ticks, units::format_invalid, nullptr);
            std::string previous;
            double value;
            const char* label;
            int count = 0;
            while (labels.next(value, label)) {
                std::string current(label);
                require(current != previous, "adjacent deep-zoom tick labels were repeated");
                require(value == 0 ? current == "0" : current.find('e') != std::string::npos,
                        "deep-zoom tick label did not use compact scientific notation");
                require(std::abs(std::strtod(label, nullptr) - value) <
                        (range.second - range.first) / 1000, "deep-zoom label lost tick precision");
                previous = current;
                ++count;
            }
            require(count >= 2, "deep-zoom range did not generate adjacent ticks");
        }
    }

    const units ordinary(0, 1);
    char label[32];
    ordinary.mark_label(label, sizeof label, 1);
    require(std::string(label) == "0.2", "ordinary ticks stopped using fixed-point notation");

    const units tiny(1e-11, 2e-11);
    tiny.fmt_label(label, sizeof label, units::format_float, "X%.0f", tiny.begin());
    require(std::string(label) == "X0", "deep zoom ignored the custom tick format");
    char short_label[] = {'?', '?', '!'};
    tiny.mark_label(short_label, 2, tiny.begin());
    require(short_label[1] == '\0' && short_label[2] == '!', "tick formatting exceeded the buffer");

    plot value(plot::show_units);
    value.set_limits({0, -1, 1, 0});
    const agg::rect_i slot{0, 0, 740, 420};
    const auto initial = render(value, slot, {nullptr, nullptr, true});
    const auto& fixed = initial.info.active_area;
    const agg::rect_d zoom{1e-11, -2e-11, 2e-11, -1e-11};
    const auto zoomed = render(value, slot, {&zoom, &fixed, true});
    const auto& area = zoomed.info.active_area;
    require(area.tx == fixed.tx && area.ty == fixed.ty && area.sx == fixed.sx && area.sy == fixed.sy,
            "scientific notation moved the zoomed plot area");
    int x_labels = 0, y_labels = 0;
    for (const auto& item : zoomed.labels) {
        require(item.content.find('e') != std::string::npos &&
                item.ink.x1 >= slot.x1 && item.ink.x2 <= slot.x2 &&
                item.ink.y1 >= slot.y1 && item.ink.y2 <= slot.y2,
                "deep-zoom label escaped its slot or did not use scientific notation");
        if (item.content.front() == '-') {
            ++y_labels;
        } else {
            ++x_labels;
        }
    }
    require(x_labels >= 2 && y_labels >= 2, "deep-zoom labels did not fit the fixed gutters");
}

void check_log_axes()
{
    plot value(plot::auto_limits);
    auto path = std::make_unique<elem_path>();
    path->move_to(0, 1);
    path->line_to(9, 10);
    path->line_to(-1, -1000);
    path->line_to(19, 20);
    path->line_to(99, 100);
    sg_group group(agg::trans_affine_translation(1, 0));
    group.add(path.release(), colors::black(), 0, colors::zero(), graphics::property::outline);
    value.add(std::make_unique<sg_group>(std::move(group)));
    value.commit_pending_draw();
    require(value.set_axis_logarithmic(graphics::x_axis, true), "could not enable log X");
    require(value.set_axis_logarithmic(graphics::y_axis, true), "could not enable log Y");

    const agg::rect_i slot{0, 0, 600, 400};
    const auto result = render(value, slot);
    const auto& bounds = result.info.visible_bounds;
    require(bounds.x1 == 1 && bounds.y1 == 1 && bounds.x2 == 100 && bounds.y2 == 100,
            "log auto limits did not use valid, placed samples");
    const auto& vertices = result.outline;
    require(vertices.size() == 4 && agg::is_move_to(vertices[0].cmd) &&
            agg::is_line_to(vertices[1].cmd) && agg::is_move_to(vertices[2].cmd) &&
            agg::is_line_to(vertices[3].cmd), "log projection bridged a gap or subdivided a line");
    require(std::abs(vertices[1].x - 300) < 1e-8 && std::abs(vertices[1].y - 200) < 1e-8,
            "a decade did not land halfway across a two-decade view");

    require(value.set_axis_logarithmic(graphics::y_axis, false), "could not restore linear Y");
    require(value.set_limits({1, 0, 100, 100}), "could not set positive log X limits");
    const auto semilog = render(value, slot);
    const auto& area = semilog.info.active_area;
    require(semilog.outline.size() == 4 &&
            std::abs(semilog.outline[1].y - (area.ty + area.sy / 10)) < 1e-8 && !semilog.info.scales.log_y,
            "linear Y did not remain independent of log X");
    require(!value.set_limits({0, 0, 100, 100}) && render(value, slot).info.visible_bounds.x1 == 1,
            "invalid explicit log limits replaced the current limits");

    value.set_units(true);
    value.get_axis(graphics::y_axis).active = false;
    const auto ticks = render(value, slot);
    require(ticks.labels.size() == 3 && ticks.labels[0].content == "1" &&
            ticks.labels[1].content == "10" && ticks.labels[2].content == "100" && ticks.tick_segments > 8,
            "log axis did not draw decade labels and minor tick marks");
    const agg::rect_d zoom{1.2, 0, 9, 100};
    require(render(value, slot, {&zoom}).labels.size() >= 2,
            "a log view without a visible decade lost its tick labels");
}

void check_log_plot_styles()
{
    plot value(0);
    require(value.set_axis_logarithmic(graphics::x_axis, true) && value.set_limits({1, 0, 100, 2}),
            "could not configure projection for styles");
    const agg::rect_i slot{0, 0, 600, 400};
    const auto initial = render(value, slot);
    const auto& area = initial.info.active_area;
    const double decade = area.tx + area.sx / 2;

    auto dashes = std::make_unique<elem_dashed>();
    dashes->add_dash(12, 8);
    dashes->move_to(1, 1);
    dashes->line_to(100, 1);
    value.add(dashes.release(), colors::black(), 0, colors::zero(), graphics::property::outline);

    auto markers = std::make_unique<elem_markers>(4, new elem_path{{-1, -1}, {1, 1}});
    markers->move_to(0, 1);
    markers->line_to(10, 1);
    markers->line_to(100, 1);
    value.add(markers.release(), colors::black(), 0, colors::zero(), graphics::property::outline);

    recording_canvas queued;
    opt_rect<double> painted;
    plot::drawing_context context(value);
    value.draw_queue(context, queued, affine_matrix(slot), initial.info, painted);
    require(queued.outline.size() > 6 && painted.is_defined(), "log queue did not paint styled paths");
    const auto& v = queued.outline;
    require(std::abs(v[1].x - v[0].x - 12) < 1e-8 && std::abs(v[2].x - v[1].x - 8) < 1e-8,
            "dash and gap lengths did not stay in pixels after projection");
    require(std::abs(v[v.size() - 4].x - (decade - 4)) < 1e-8 &&
            std::abs(v[v.size() - 3].x - (decade + 4)) < 1e-8,
            "marker geometry was warped instead of projecting its anchor");
}

void check_svg(plot& value)
{
    for (const auto dimensions : {std::pair{320, 320}, std::pair{960, 960}}) {
        std::unique_ptr<FILE, decltype(&fclose)> output(tmpfile(), fclose);
        require(bool(output), "could not open a temporary SVG");
        canvas_svg svg(output.get(), dimensions.second);
        const agg::trans_affine_scaling slot(dimensions.first, dimensions.second);
        svg.write_header(dimensions.first, dimensions.second);
        {
            plot::drawing_context context(value);
            value.draw(context, svg, slot, nullptr);
        }
        svg.write_end();
        rewind(output.get());
        std::string xml;
        char buffer[1024];
        while (const size_t size = fread(buffer, 1, sizeof buffer, output.get())) {
            xml.append(buffer, size);
        }
        for (const char* token : {"font-size:18px", "font-size:15px", "font-size:14px",
                                  "Plot &amp; data", "overflow=\"hidden\""}) {
            require(xml.find(token) != std::string::npos, "missing SVG text style or clip");
        }
    }
}

int raster_ink_width(plot& value, int scale)
{
    constexpr int width = 240, height = 50;
    image_gen<3, false> buffer(scale * width, scale * height);
    canvas target(buffer, scale, scale, colors::white());
    target.clear(colors::white());
    plot::drawing_context context(value);
    value.draw(context, target, agg::rect_i(0, 0, width, height), nullptr);
    int left = width * scale, right = 0;
    for (int y = 0; y < height * scale; ++y) {
        for (int x = 0; x < width * scale; ++x) {
            if (buffer.row_ptr(y)[3 * x + 1] < 128) {
                left = std::min(left, x);
                right = std::max(right, x);
            }
        }
    }
    return right - left + 1;
}

} // namespace

int main()
{
    try {
        plot value(plot::show_units);
        value.set_limits({0, 0, 10, 10});
        value.set_title("Plot & data for typography");
        value.set_x_axis_title("Axis with a long horizontal title for testing");
        value.set_y_axis_title("Axis with a vertical title");
        require(value.enable_label_format(graphics::x_axis, "X%010.2f"),
                "could not set tick label format");
        check_layout(value);
        check_deep_zoom_labels();
        check_log_axes();
        check_log_plot_styles();
        value.set_title("Plot & data");
        check_svg(value);
        const int standard = raster_ink_width(value, 1);
        const int hidpi = raster_ink_width(value, 2);
        require(standard > 40 && std::abs(hidpi - 2 * standard) <= 3,
                "HiDPI changed the logical title size");
    } catch (const std::exception& error) {
        std::fprintf(stderr, "plot typography regression: %s\n", error.what());
        return 1;
    }
    return 0;
}
