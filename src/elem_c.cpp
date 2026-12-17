// public declarations header.
#include "elem/elem_c.h"

// the following are private headers.
#include "elem_group.h"
#include "elem_legend.h"
#include "elem_plot.h"
#include "elem/elem_c_forward.h"
#include "canvas_svg.h"
#include "canvas_object.h"
#include "canvas_path.h"
#include "canvas_curve.h"
#include "canvas_dashed.h"
#include "canvas_markers.h"
#include "plot.h"
#include "plot_agent.h"
#include "elem_window.h"
#include "markers.h"
#include "text.h"

#include <cmath>

static agg::rgba8 ColorToRgba8(const elem_color& c) {
    return agg::rgba8((c >> 24) & 0xff, (c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
}

static agg::trans_affine AffineToTransform(const elem_affine& m) {
    // AGG stores sx, shy, shx, sy, tx, ty in that order, matching a, b, c, d.
    agg::trans_affine transform(m.a, m.b, m.c, m.d, m.tx, m.ty);
    check_finite_affine(transform);
    return transform;
}

static void plot_update_windows_and_commit(elem_plot *plot) {
    plot->update_windows();
    elem_plot_commit_pending_draw(plot);
}

void elem_plot::append_drawables_and_update(sg_drawable_list drawing) {
    if (!drawing.size()) return;
    {
        graphics::plot::drawing_context dc(*this);
        graphics::plot::append_drawables(std::move(drawing));
    }
    plot_update_windows_and_commit(this);
}

elem_object *elem_object_copy(const elem_object *obj) {
    return obj->copy();
}

void elem_object_free(elem_object *obj) {
    delete obj;
}

elem_path *elem_path_new() {
    return new elem_path{};
}

elem_path *elem_path_copy(const elem_path *path) {
    return (elem_path *) path->copy();
}

void elem_path_free(elem_path *path) {
    delete path;
}

void elem_path_move_to(elem_path *path, double x, double y) {
    path->move_to(x, y);
}

void elem_path_line_to(elem_path *path, double x, double y) {
    path->line_to(x, y);
}

void elem_path_close_polygon(elem_path *path) {
    path->close_polygon();
}

elem_curve *elem_curve_new() {
    return new elem_curve{};
}

elem_curve *elem_curve_copy(const elem_curve *source) {
    return (elem_curve *) source->copy();
}

void elem_curve_free(elem_curve *curve) {
    delete curve;
}

void elem_curve_move_to(elem_curve *curve, double x, double y) {
    curve->move_to(x, y);
}

void elem_curve_line_to(elem_curve *curve, double x, double y) {
    curve->line_to(x, y);
}

void elem_curve_curve3(elem_curve *curve, double x_ctrl, double y_ctrl, double x_to, double y_to) {
    curve->curve3(x_ctrl, y_ctrl, x_to, y_to);
}

void elem_curve_curve4(elem_curve *curve, double x_ctrl1, double y_ctrl1, double x_ctrl2, double y_ctrl2, double x_to, double y_to) {
    curve->curve4(x_ctrl1, y_ctrl1, x_ctrl2, y_ctrl2, x_to, y_to);
}

void elem_curve_arc_to(elem_curve *curve, double rx, double ry, double angle, bool large_arc_flag, bool sweep_flag, double x, double y) {
    curve->arc_to(rx, ry, angle, large_arc_flag, sweep_flag, x, y);
}

void elem_curve_close_polygon(elem_curve *curve) {
    curve->close_polygon();
}

elem_dashed *elem_dashed_new(double dash_len, double gap_len) {
    elem_dashed *dashed = new elem_dashed{};
    dashed->add_dash(dash_len, gap_len);
    return dashed;
}

elem_dashed *elem_dashed_copy(const elem_dashed *path) {
    return (elem_dashed *) path->copy();
}

void elem_dashed_free(elem_dashed *path) {
    delete path;
}

void elem_dashed_add_dash(elem_dashed *path, double dash_len, double gap_len) {
    path->add_dash(dash_len, gap_len);
}

elem_object *elem_marker_symbol_by_index(int index) {
    return new_marker_symbol(index);
}

elem_object *elem_marker_symbol_by_name(const char *name) {
    return new_marker_symbol(name);
}

elem_markers *elem_markers_new(double size, elem_object *marker_symbol) {
    return new elem_markers(size, marker_symbol);
}

elem_markers *elem_markers_copy(const elem_markers *markers) {
    return (elem_markers *) markers->copy();
}

void elem_markers_free(elem_markers *markers) {
    delete markers;
}

elem_object *elem_text_new(const char *text, double size, double hjustif, double vjustif) {
    return new graphics::text(text, size, hjustif, vjustif);
}

void elem_text_set_position(elem_object *object, double x, double y) {
    static_cast<graphics::text *>(object)->set_point(x, y);
}

void elem_text_set_angle(elem_object *object, double angle) {
    static_cast<graphics::text *>(object)->angle(angle);
}

elem_group *elem_group_new() {
    return new elem_group{};
}

elem_group *elem_group_copy(const elem_group *group) {
    return new elem_group{*group};
}

void elem_group_free(elem_group *group) {
    delete group;
}

void elem_group_add(elem_group *group, elem_object *obj, elem_color stroke_color, float stroke_width, elem_color fill_color, int flags) {
    // sg_element owns the geometry from here on, including if the insertion throws.
    group->add(sg_element{obj, ColorToRgba8(stroke_color), stroke_width, ColorToRgba8(fill_color), unsigned(flags)});
}

void elem_group_add_group(elem_group *group, elem_group *child, elem_affine placement) {
    std::unique_ptr<elem_group> owned_child{child};
    group->add_group(std::move(*owned_child), AffineToTransform(placement));
}

bool elem_group_get_screen_bounds(const elem_group *group, elem_affine nominal, elem_bounds *bounds) {
    if (!group || !bounds) {
        return false;
    }

    const opt_rect<double> measured = group->screen_bounds(AffineToTransform(nominal));
    if (!measured.is_defined()) {
        return false;
    }

    const agg::rect_d& rect = measured.rect();
    bounds->x1 = rect.x1;
    bounds->y1 = rect.y1;
    bounds->x2 = rect.x2;
    bounds->y2 = rect.y2;
    return true;
}

elem_plot *elem_plot_new(unsigned int flags) {
    return new elem_plot{flags};
}

void elem_plot_free(elem_plot *plot) {
    plot->release();
}

void elem_plot_set_title(elem_plot *plot, const char *title) {
    {
        graphics::plot::drawing_context dc(*plot);
        plot->set_title(title);
    }
    plot_update_windows_and_commit(plot);
}

void elem_plot_set_x_axis_title(elem_plot *plot, const char *axis_title) {
    {
        graphics::plot::drawing_context dc(*plot);
        plot->set_x_axis_title(axis_title);
    }
    plot_update_windows_and_commit(plot);
}

void elem_plot_set_y_axis_title(elem_plot *plot, const char *axis_title) {
    {
        graphics::plot::drawing_context dc(*plot);
        plot->set_y_axis_title(axis_title);
    }
    plot_update_windows_and_commit(plot);
}

void elem_plot_set_label_angle(elem_plot *plot, int axis, float angle) {
    {
        graphics::plot::drawing_context dc(*plot);
        plot->set_axis_labels_angle(axis == elem_x_axis ? graphics::x_axis : graphics::y_axis, angle);
    }
    plot_update_windows_and_commit(plot);
}

void elem_plot_enable_label_format(elem_plot *plot, int axis, const char *fmt) {
    {
        graphics::plot::drawing_context dc(*plot);
        plot->enable_label_format(axis == elem_x_axis ? graphics::x_axis : graphics::y_axis, fmt);
    }
    plot_update_windows_and_commit(plot);
}

void elem_plot_set_clip_mode(elem_plot *plot, bool flag) {
    graphics::plot::drawing_context dc(*plot);
    plot->set_clip_mode(flag);
}

bool elem_plot_push_layer(elem_plot *plot) {
    bool success = false;
    {
        graphics::plot::drawing_context dc(*plot);
        success = plot->push_layer();
    }
    if (success) {
        plot_update_windows_and_commit(plot);
    }
    return success;
}

bool elem_plot_pop_layer(elem_plot *plot) {
    bool success = false;
    {
        graphics::plot::drawing_context dc(*plot);
        success = plot->pop_layer();
    }
    if (success) {
        plot_update_windows_and_commit(plot);
    }
    return success;
}

void elem_plot_clear_layer(elem_plot *plot) {
    {
        graphics::plot::drawing_context dc(*plot);
        plot->clear_current_layer();
    }
    plot_update_windows_and_commit(plot);
}

bool elem_plot_theme_preset(int preset, elem_plot_theme *theme) {
    if (!theme) return false;
    switch (preset) {
    case elem_theme_default: *theme = {0xffffffff, 0x000000ff, 0x000000ff, 0x000000ff, 0xd3d3d3ff, 0xedededff}; break;
    case elem_theme_dark: *theme = {0x202124ff, 0xf1f3f4ff, 0xbdc1c6ff, 0xe8eaedff, 0x5f6368ff, 0x393c40ff}; break;
    case elem_theme_slate: *theme = {0x253448ff, 0xf4f7fbff, 0xa9bacdff, 0xdce6f0ff, 0x52667eff, 0x394b60ff}; break;
    case elem_theme_cream: *theme = {0xfaf6ebff, 0x40372bff, 0x675a49ff, 0x514638ff, 0xd7c9b3ff, 0xebe2d3ff}; break;
    default: return false;
    }
    return true;
}

namespace {
// WCAG relative luminance of the opaque RGB components.
double theme_luminance(elem_color color) {
    auto linear = [](unsigned channel) {
        const double s = channel / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear((color >> 24) & 255) +
           0.7152 * linear((color >> 16) & 255) +
           0.0722 * linear((color >> 8) & 255);
}

double theme_contrast(double a, double b) {
    return a > b ? (a + 0.05) / (b + 0.05) : (b + 0.05) / (a + 0.05);
}

elem_color theme_mix(elem_color color, unsigned target, unsigned amount) {
    auto mix = [target, amount](unsigned channel) {
        return (channel * (255 - amount) + target * amount + 127) / 255;
    };
    return (mix((color >> 24) & 255) << 24) | (mix((color >> 16) & 255) << 16) |
           (mix((color >> 8) & 255) << 8) | 255;
}
}

elem_color elem_plot_theme_color(const elem_plot_theme *theme, size_t index) {
    if (!theme) return elem_color_none;
    static constexpr elem_color on_light[elem_theme_color_count] = {
        0x006cb8ff, 0xd13d20ff, 0x007c51ff, 0x8c4eb5ff,
        0x875d00ff, 0x007c83ff, 0xb52e73ff, 0x4a5568ff
    };
    static constexpr elem_color on_dark[elem_theme_color_count] = {
        0x56b4e9ff, 0xe69f00ff, 0x5fdb9bff, 0xf08fb6ff,
        0xf0db5aff, 0x57d4d0ff, 0xbc9af0ff, 0xff8f71ff
    };
    const double background = theme_luminance(theme->background);
    // Choose the end of the luminance range with the greatest contrast.
    const bool use_light = (1.05 / (background + 0.05)) > ((background + 0.05) / 0.05);
    const elem_color base = (use_light ? on_dark : on_light)[index % elem_theme_color_count];
    if (theme_contrast(background, theme_luminance(base)) >= 3.0) return base;

    // Custom mid-tone backgrounds may need more contrast. Blend only as far
    // as necessary toward white or black, retaining as much hue as possible.
    const unsigned target = use_light ? 255 : 0;
    unsigned low = 0, high = 255;
    while (low + 1 < high) {
        const unsigned mid = (low + high) / 2;
        if (theme_contrast(background, theme_luminance(theme_mix(base, target, mid))) >= 3.0)
            high = mid;
        else
            low = mid;
    }
    return theme_mix(base, target, high);
}

bool elem_plot_set_theme(elem_plot *plot, const elem_plot_theme *theme) {
    if (!plot || !theme || (theme->background & 255) != 255) return false;
    {
        graphics::plot::drawing_context dc(*plot);
        plot->set_theme(*theme);
    }
    plot_update_windows_and_commit(plot);
    return true;
}

bool elem_plot_get_theme(elem_plot *plot, elem_plot_theme *theme) {
    if (!plot || !theme) return false;
    graphics::plot::drawing_context dc(*plot);
    *theme = plot->theme();
    return true;
}

void elem_plot_set_grid(elem_plot *plot, bool enabled) {
    if (!plot) return;
    {
        graphics::plot::drawing_context dc(*plot);
        plot->set_grid(enabled);
    }
    plot_update_windows_and_commit(plot);
}

bool elem_plot_set_axis_logarithmic(elem_plot *plot, int axis, bool logarithmic) {
    if (!plot || (axis != elem_x_axis && axis != elem_y_axis)) {
        return false;
    }
    {
        graphics::plot::drawing_context dc(*plot);
        if (!plot->set_axis_logarithmic(axis == elem_x_axis ? graphics::x_axis : graphics::y_axis, logarithmic)) {
            return false;
        }
    }
    plot_update_windows_and_commit(plot);
    return true;
}

void elem_plot_set_limits(elem_plot *plot, float x1, float y1, float x2, float y2) {
    {
        graphics::plot::drawing_context dc(*plot);
        if (!plot->set_limits(agg::rect_d(x1, y1, x2, y2))) {
            return;
        }
    }
    plot_update_windows_and_commit(plot);
}

void elem_plot_commit_pending_draw(elem_plot *plot) {
    graphics::plot::drawing_context dc(*plot);
    plot->commit_pending_draw();
}

// The plot takes implicitly the ownership of the object.
void elem_plot_add(elem_plot *plot, elem_object *obj, elem_color stroke_color, float stroke_width, elem_color fill_color, int flags) {
    sg_element element(obj, ColorToRgba8(stroke_color), stroke_width, ColorToRgba8(fill_color), flags);
    {
        graphics::plot::drawing_context dc(*plot);
        plot->add(std::move(element));
    }
    plot_update_windows_and_commit(plot);
}

// The plot takes implicitly the ownership of the group.
void elem_plot_add_group(elem_plot *plot, elem_group *group, elem_affine placement) {
    std::unique_ptr<elem_group> owned_group{group};
    owned_group->place(AffineToTransform(placement));
    // One drawable root, inserted under one lock and one window update.
    auto root = std::make_unique<sg_group>(std::move(*owned_group));
    {
        graphics::plot::drawing_context dc(*plot);
        plot->add(std::move(root));
    }
    plot_update_windows_and_commit(plot);
}

// The plot takes implicitly the ownership of the group.
void elem_plot_add_annotation(elem_plot *plot, elem_group *group, elem_point anchor, elem_affine placement) {
    std::unique_ptr<elem_group> owned_group{group};
    owned_group->place(AffineToTransform(placement));
    auto root = std::make_unique<sg_annotation>(std::move(*owned_group), anchor.x, anchor.y);
    {
        graphics::plot::drawing_context dc(*plot);
        plot->add(std::move(root));
    }
    plot_update_windows_and_commit(plot);
}

static elem_series_status add_series(elem_plot *plot, const double *x, const char *const *labels,
                                     const double *y, size_t n, const char *fmt, const elem_series_options *opt) {
    if (!plot) return elem_series_invalid_data;
    try {
        graphics::plot::drawing_context lock(*plot);
        auto status = plot->add_series(x, labels, y, n, fmt, opt ? *opt : elem_series_options{});
        if (status != elem_series_ok) return status;
    } catch (const std::bad_alloc&) {
        return elem_series_allocation_failure;
    }
    plot_update_windows_and_commit(plot);
    return elem_series_ok;
}

elem_series_status elem_plot_add_xy(elem_plot *p, const double *x, const double *y, size_t n,
                                    const char *fmt, const elem_series_options *opt) {
    return x ? add_series(p, x, nullptr, y, n, fmt, opt) : elem_series_invalid_data;
}

elem_series_status elem_plot_add_y(elem_plot *p, const double *y, size_t n,
                                   const char *fmt, const elem_series_options *opt) {
    return add_series(p, nullptr, nullptr, y, n, fmt, opt);
}

elem_series_status elem_plot_add_categories(elem_plot *p, const char *const *labels, const double *y,
                                            size_t n, const char *fmt, const elem_series_options *opt) {
    return labels ? add_series(p, nullptr, labels, y, n, fmt, opt) : elem_series_invalid_data;
}

elem_series_status elem_plot_add_normal_qq(elem_plot *plot, const double *samples, size_t count,
                                           const elem_normal_qq_options *options) {
    if (!plot) return elem_series_invalid_data;
    try {
        elem::statistics::NormalQQ qq;
        if (!elem::statistics::ComputeNormalQQ(samples, count, qq)) return elem_series_invalid_data;
        graphics::plot::drawing_context lock(*plot);
        auto result = plot->add_normal_qq(qq, options ? *options : elem_normal_qq_options{});
        if (result != elem_series_ok) return result;
    } catch (const std::bad_alloc&) {
        return elem_series_allocation_failure;
    }
    plot_update_windows_and_commit(plot);
    return elem_series_ok;
}

elem_series_status elem_plot_add_histogram(elem_plot *plot, const double *samples, size_t count,
                                           const elem_histogram_options *options) {
    if (!plot) return elem_series_invalid_data;
    const auto o = options ? *options : elem_histogram_options{};
    try {
        using namespace elem::statistics;
        Histogram h;
        auto status = ComputeHistogram(samples, count, h, {o.bins, o.edges, o.edge_count});
        if (status == HistogramStatus::InvalidBins) return elem_series_invalid_options;
        if (status == HistogramStatus::NoSamples) return elem_series_invalid_data;
        graphics::plot::drawing_context lock(*plot);
        auto result = plot->add_histogram(h, o);
        if (result != elem_series_ok) return result;
    } catch (const std::bad_alloc&) {
        return elem_series_allocation_failure;
    }
    plot_update_windows_and_commit(plot);
    return elem_series_ok;
}

bool elem_plot_auto_legend(elem_plot *plot, int location) {
    if (!plot) return false;
    {
        graphics::plot::drawing_context lock(*plot);
        if (!plot->auto_legend(location)) return false;
    }
    plot_update_windows_and_commit(plot);
    return true;
}

elem_legend *elem_plot_make_legend(elem_plot *plot) {
    if (!plot) return nullptr;
    graphics::plot::drawing_context lock(*plot);
    auto result = std::make_unique<elem_legend>();
    result->value() = plot->make_legend();
    return result.release();
}

elem_legend *elem_legend_new() {
    return new elem_legend{};
}

void elem_legend_free(elem_legend *legend) {
    delete legend;
}

void elem_legend_add_group(elem_legend *legend, elem_group *entry) {
    std::unique_ptr<elem_group> owned_entry{entry};
    if (!legend || !owned_entry) {
        return;
    }
    legend->add(std::move(*owned_entry));
}

void elem_plot_set_legend(elem_plot *plot, elem_legend *value, int location) {
    std::unique_ptr<elem_legend> owned_value{value};
    if (!plot || !owned_value) {
        return;
    }

    auto grouped = std::make_unique<graphics::legend>(
        std::move(owned_value->value()));
    {
        graphics::plot::drawing_context dc(*plot);
        plot->set_legend(std::move(grouped), location);
    }
    plot_update_windows_and_commit(plot);
}

void elem_plot_clear_legend(elem_plot *plot, int location) {
    if (!plot) {
        return;
    }
    {
        graphics::plot::drawing_context dc(*plot);
        plot->clear_legend(location);
    }
    plot_update_windows_and_commit(plot);
}

int elem_plot_write_png(elem_plot *plot, const char *file, unsigned w, unsigned h, double ratio) {
    if (!plot) return false;
    graphics::window_surface surface(nullptr);
    return surface.attach(plot, "") >= 0 && surface.write_png(file, w, h, ratio);
}

int elem_window_write_png(elem_window *win, const char *file, unsigned w, unsigned h, double ratio) {
    return win && win->get_window_surface()->write_png(file, w, h, ratio);
}

bool elem_plot_set_axis_ticks(elem_plot *plot, int axis, const double *positions, size_t position_count,
                              const char *const *labels, size_t label_count) {
    if (!plot || (axis != elem_x_axis && axis != elem_y_axis) || position_count != label_count) return false;
    try {
        graphics::plot::drawing_context dc(*plot);
        if (!plot->set_axis_ticks(axis == elem_x_axis ? graphics::x_axis : graphics::y_axis,
                                  positions, labels, position_count)) return false;
    } catch (const std::bad_alloc&) {
        return false;
    }
    plot_update_windows_and_commit(plot);
    return true;
}

bool elem_plot_reset_axis_ticks(elem_plot *plot, int axis) {
    if (!plot || (axis != elem_x_axis && axis != elem_y_axis)) return false;
    {
        graphics::plot::drawing_context dc(*plot);
        if (!plot->reset_axis_ticks(axis == elem_x_axis ? graphics::x_axis : graphics::y_axis)) return false;
    }
    plot_update_windows_and_commit(plot);
    return true;
}

int elem_plot_write_jpeg(elem_plot *plot, const char *file, unsigned w, unsigned h,
                         double ratio, int quality) {
    if (!plot) return false;
    graphics::window_surface surface(nullptr);
    return surface.attach(plot, "") >= 0 && surface.write_jpeg(file, w, h, ratio, quality);
}

int elem_window_write_jpeg(elem_window *win, const char *file, unsigned w, unsigned h,
                           double ratio, int quality) {
    return win && win->get_window_surface()->write_jpeg(file, w, h, ratio, quality);
}

int elem_plot_write_bmp(elem_plot *plot, const char *file, unsigned w, unsigned h, double ratio) {
    if (!plot) return false;
    graphics::window_surface surface(nullptr);
    return surface.attach(plot, "") >= 0 && surface.write_bmp(file, w, h, ratio);
}

int elem_window_write_bmp(elem_window *win, const char *file, unsigned w, unsigned h, double ratio) {
    return win && win->get_window_surface()->write_bmp(file, w, h, ratio);
}

int elem_plot_write_svg(elem_plot *plot, const char *filename, double width, double height) {
    FILE *svg_file = fopen(filename, "w");
    if (!svg_file) {
        return false;
    }
    canvas_svg canvas{svg_file, height};
    agg::trans_affine_scaling m(width, height);
    canvas.write_header(width, height);
    graphics::plot::drawing_context dc(*plot);
    plot->draw(dc, canvas, m, nullptr);
    canvas.write_end();
    fclose(svg_file);
    return true;
}

void elem_initialize_fonts() {
    graphics::initialize_fonts();
}
