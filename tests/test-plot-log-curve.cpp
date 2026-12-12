#include "canvas_curve.h"
#include "plot.h"
#include "sg_group.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

struct vertex { unsigned cmd; double x, y; };

template <class Source>
std::vector<vertex> collect(Source& object) {
    std::vector<vertex> result;
    object.rewind(0);
    double x = 0, y = 0;
    for (unsigned cmd; !agg::is_stop(cmd = object.vertex(&x, &y));) {
        require(!agg::is_vertex(cmd) || (std::isfinite(x) && std::isfinite(y)), "nonfinite output");
        result.push_back({cmd, x, y});
    }
    return result;
}

struct recording_canvas : virtual_canvas {
    std::vector<std::vector<vertex>> paths;
    std::vector<agg::rgba8> colors;
    void draw(elem_object& object, agg::rgba8 color) override {
        paths.push_back(collect(object)); colors.push_back(color);
    }
    void draw_noaa(elem_object& object, agg::rgba8 color) override { draw(object, color); }
    void draw_outline_noaa(elem_object& object, agg::rgba8 color) override { draw(object, color); }
    void clip_logical_area(const agg::rect_i&) override {}
    void reset_clipping() override {}
};

void same_bounds(const opt_rect<double>& actual, const agg::rect_d& expected) {
    require(actual.is_defined(), "missing bounds");
    const auto& r = actual.rect();
    if (!(std::abs(r.x1 - expected.x1) < 1e-9 && std::abs(r.y1 - expected.y1) < 1e-9 &&
          std::abs(r.x2 - expected.x2) < 1e-9 && std::abs(r.y2 - expected.y2) < 1e-9)) {
        std::fprintf(stderr, "bounds: %.12g %.12g %.12g %.12g (expected %.12g %.12g %.12g %.12g)\n",
                     r.x1, r.y1, r.x2, r.y2, expected.x1, expected.y1, expected.x2, expected.y2);
    }
    require(std::abs(r.x1 - expected.x1) < 1e-9 && std::abs(r.y1 - expected.y1) < 1e-9 &&
            std::abs(r.x2 - expected.x2) < 1e-9 && std::abs(r.y2 - expected.y2) < 1e-9,
            "incorrect curve bounds");
}

double point_segment_distance(const vertex& p, const vertex& a, const vertex& b) {
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double length = dx * dx + dy * dy;
    const double t = length ? std::clamp(((p.x-a.x)*dx + (p.y-a.y)*dy) / length, 0.0, 1.0) : 0;
    return std::hypot(p.x - a.x - t*dx, p.y - a.y - t*dy);
}

void close_polylines(const std::vector<vertex>& a, const std::vector<vertex>& b) {
    require(a.size() > 2 && b.size() > 2, "curve was not flattened");
    for (const auto& p : a) {
        if (!agg::is_vertex(p.cmd)) continue;
        double distance = std::numeric_limits<double>::infinity();
        for (size_t i = 1; i < b.size(); ++i) {
            if (agg::is_vertex(b[i-1].cmd) && agg::is_line_to(b[i].cmd))
                distance = std::min(distance, point_segment_distance(p, b[i-1], b[i]));
        }
        require(distance < 1.25, "projected curve differs from linear reference");
    }
}

std::unique_ptr<elem_curve> reference_curve(bool log_x, bool log_y, bool transform) {
    auto curve = std::make_unique<elem_curve>();
    const auto x = [&](double v) { return transform && log_x ? std::log10(v) : v; };
    const auto y = [&](double v) { return transform && log_y ? std::log10(v) : v; };
    curve->move_to(x(2), y(3));
    curve->curve3(x(8), y(600), x(70), y(10));
    curve->curve4(x(500), y(5), x(12), y(700), x(600), y(400));
    return curve;
}

std::vector<vertex> render_plot_curve(bool log_x, bool log_y, bool reference, int width, int height) {
    graphics::plot p(0);
    if (!reference) {
        require(p.set_axis_logarithmic(graphics::x_axis, log_x) &&
                p.set_axis_logarithmic(graphics::y_axis, log_y), "cannot enable logarithmic axes");
    }
    require(p.set_limits({reference && log_x ? 0.0 : 1.0, reference && log_y ? 0.0 : 1.0,
                          reference && log_x ? 3.0 : 1000.0, reference && log_y ? 3.0 : 1000.0}),
            "cannot set equivalent limits");
    p.add(reference_curve(log_x, log_y, reference).release(), colors::zero(), 0, colors::black(),
          graphics::property::fill);
    recording_canvas canvas;
    graphics::plot::drawing_context context(p);
    const agg::trans_affine slot(width, 0, 0, height, 0, 0);
    plot_render_info info;
    p.draw(context, canvas, slot, &info);
    canvas.paths.clear(); canvas.colors.clear();
    opt_rect<double> damage;
    p.draw_queue(context, canvas, slot, info, damage);
    require(canvas.paths.size() == 1, "curve not drawn exactly once");
    return canvas.paths.front();
}

void equivalent_plots() {
    for (const auto scales : {axis_scales{true, false}, axis_scales{false, true}, axis_scales{true, true}}) {
        for (const auto size : {std::pair<int, int>{320, 200}, {1100, 800}}) {
            const auto log = render_plot_curve(scales.log_x, scales.log_y, false, size.first, size.second);
            const auto linear = render_plot_curve(scales.log_x, scales.log_y, true, size.first, size.second);
            close_polylines(log, linear);
            close_polylines(linear, log);
        }
    }
    require(render_plot_curve(true, true, false, 1100, 800).size() >
            render_plot_curve(true, true, false, 320, 200).size(), "flattening ignores screen resolution");
}

void screen_resolution() {
    const plot_projection projection(agg::trans_affine(900, 80, -30, 430, 12, 19), {true, true});
    auto curve = reference_curve(true, true, false);
    curve->apply_projection(projection);
    const auto actual = collect(*curve);

    // Build the exact screen-space commands independently, then flatten at
    // AGG's one-pixel scale. A second magnification changes the vertex count.
    const auto screen = [&](double x, double y) {
        require(projection.transform(&x, &y), "invalid test point");
        return agg::point_d(x, y);
    };
    const auto a = screen(2, 3), b = screen(8, 600), c = screen(70, 10);
    const auto d = screen(500, 5), e = screen(12, 700), f = screen(600, 400);
    agg::path_storage path;
    path.move_to(a.x, a.y);
    path.curve3(b.x, b.y, c.x, c.y);
    path.curve4(d.x, d.y, e.x, e.y, f.x, f.y);
    agg::conv_curve<agg::path_storage> flattened(path);
    flattened.approximation_scale(1.0);
    const auto expected = collect(flattened);
    require(actual.size() == expected.size(), "screen magnification was applied twice");
    for (size_t i = 0; i < actual.size(); ++i) {
        require(actual[i].cmd == expected[i].cmd && std::abs(actual[i].x - expected[i].x) < 1e-9 &&
                std::abs(actual[i].y - expected[i].y) < 1e-9, "incorrect screen-space flattening");
    }
}

void gaps_and_fill() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    auto curve = std::make_unique<elem_curve>();
    curve->move_to(1, 1);
    curve->curve3(0, 2, 10, 2);                 // bad quadratic control
    curve->curve4(2, 10000, -1, 20000, 100, 3); // both controls excluded
    curve->curve3(10, 4, 30, 5);                // resume at the previous endpoint
    curve->curve4(nan, 1, 10, 1, -1, 1);       // bad control and endpoint
    curve->line_to(40, 6);                      // next valid endpoint is a move
    curve->line_to(50, 7);
    curve->close_polygon();
    curve->move_to(60, 8);                      // independent contour can close
    curve->curve4(70, 9, 80, 10, 90, 11);
    curve->close_polygon();
    plot_projection projection({}, {true, false});
    same_bounds(curve->model_bounds(projection), {1, 1, 100, 11});
    auto zoom = projection;
    zoom.to_screen = agg::trans_affine(1e8, 0, 0, 1e8, 0, 0);
    same_bounds(curve->model_bounds(zoom), {1, 1, 100, 11});
    curve->apply_projection(projection);
    require(!curve->can_fill_projected(), "broken path was eligible for fill");
    const auto vertices = collect(*curve);
    std::vector<double> moves;
    std::vector<bool> closes;
    for (const auto& v : vertices) {
        if (agg::is_move_to(v.cmd)) moves.push_back(v.x);
        if (agg::is_end_poly(v.cmd)) closes.push_back(agg::is_close(v.cmd));
    }
    require(moves.size() == 5 && std::abs(moves[0]) < 1e-9 &&
            std::abs(moves[1] - 1) < 1e-9 && std::abs(moves[2] - 2) < 1e-9 &&
            std::abs(moves[3] - std::log10(40.0)) < 1e-9 &&
            std::abs(moves[4] - std::log10(60.0)) < 1e-9, "incorrect recovery after gaps");
    require(closes.size() == 2 && !closes[0] && closes[1], "closed across a gap or lost independent close");
    std::unique_ptr<elem_object> copy(curve->copy());
    require(collect(*copy).size() == vertices.size(), "projected copy lost geometry");

    recording_canvas canvas;
    sg_element leaf(curve.release(), agg::rgba8(10, 20, 30), 2, agg::rgba8(90, 80, 70),
                    graphics::property::fill | graphics::property::stroke);
    leaf.draw(canvas, projection);
    require(canvas.paths.size() == 1 && canvas.colors[0].r == 10, "broken path fill was not suppressed");
    require(!canvas.paths[0].empty(), "valid strokes were lost");
}

void start_and_placement() {
    const double inf = std::numeric_limits<double>::infinity();
    elem_curve curve;
    curve.move_to(-5, 1);                       // valid after placement
    curve.curve3(-4, 20, -3, 2);
    curve.curve4(-2, 3, -1, 4, 0, 5);
    curve.move_to(inf, 2);
    curve.curve3(900, 900, 1, 6);              // invalid start; control excluded
    curve.curve4(2, 7, 3, 8, 4, 9);           // resume at previous endpoint
    plot_projection projection({}, {true, true});
    const agg::trans_affine placement(1, 0, 0, 1, 10, 1);
    const auto placed = projection.placed(placement);
    same_bounds(curve.model_bounds(placed), {5, 2, 14, 21});
    curve.apply_projection(placed);
    require(!curve.can_fill_projected(), "invalid start did not suppress fill");
    const auto vertices = collect(curve);
    require(!vertices.empty() && std::abs(vertices.front().x - std::log10(5.0)) < 1e-9 &&
            std::abs(vertices.front().y - std::log10(2.0)) < 1e-9, "placement occurred after projection");

    graphics::plot plot(graphics::plot::auto_limits);
    require(plot.set_axis_logarithmic(graphics::x_axis, true) &&
            plot.set_axis_logarithmic(graphics::y_axis, true), "cannot set auto-limit axes");
    sg_group outer(placement);
    sg_group inner;
    inner.add(curve.copy(), colors::black(), 1, colors::zero(), graphics::property::stroke);
    outer.add_group(std::move(inner));
    plot.add(std::make_unique<sg_group>(std::move(outer)));
    agg::rect_d bounds;
    plot.get_bounding_rect(bounds);
    same_bounds(opt_rect<double>(bounds.x1, bounds.y1, bounds.x2, bounds.y2), {5, 2, 14, 21});
}

void grouped_reference() {
    auto curve = std::make_unique<elem_curve>();
    curve->move_to(-4, -3);
    curve->curve3(-2, -2, 1, -1);
    curve->curve4(2, 0, 3, 1, 4, 2);
    sg_group inner(agg::trans_affine_scaling(2, 3));
    inner.add(curve.release(), colors::zero(), 0, colors::black(), graphics::property::fill);
    sg_group outer(agg::trans_affine_translation(10, 10));
    outer.add_group(std::move(inner));

    auto reference = std::make_unique<elem_curve>();
    reference->move_to(std::log10(2.0), std::log10(1.0));
    reference->curve3(std::log10(6.0), std::log10(4.0), std::log10(12.0), std::log10(7.0));
    reference->curve4(std::log10(14.0), std::log10(10.0), std::log10(16.0), std::log10(13.0),
                      std::log10(18.0), std::log10(16.0));
    sg_element linear(reference.release(), colors::zero(), 0, colors::black(), graphics::property::fill);
    const agg::trans_affine view(400, 0, 0, 300, 5, 7);
    const plot_projection log_view(view, {true, true});
    recording_canvas log_canvas, linear_canvas;
    outer.draw(log_canvas, log_view);
    linear.draw(linear_canvas, view);
    require(log_canvas.paths.size() == 1 && linear_canvas.paths.size() == 1,
            "valid grouped curve was not filled");
    close_polylines(log_canvas.paths[0], linear_canvas.paths[0]);
    close_polylines(linear_canvas.paths[0], log_canvas.paths[0]);
    same_bounds(outer.log_data_bounds(log_view), {2, 1, 18, 16});
}

} // namespace

int main() {
    try {
        equivalent_plots();
        screen_resolution();
        gaps_and_fill();
        start_and_placement();
        grouped_reference();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "log curve regression: %s\n", error.what());
        return 1;
    }
    return 0;
}
