#include "canvas_path.h"
#include "canvas_svg.h"
#include "image_buf.h"
#include "plot.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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
        }
    }
    void draw_noaa(elem_object& object, agg::rgba8 color) override { draw(object, color); }
    void clip_logical_area(const agg::rect_i&) override {}
    void reset_clipping() override {}
};

recording_canvas render(plot& value, const agg::rect_i& slot)
{
    recording_canvas result;
    plot::drawing_context context(value);
    value.draw(context, result, slot, &result.info);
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
