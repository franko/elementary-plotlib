#include "plot.h"
#include "colors.h"
#include "sg_path.h"
#include "plot_style.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace graphics {
namespace {

constexpr double legend_padding = 8.0;
constexpr double minimum_plot_extent = 40.0;
// The glyph outlines can snap to a slightly different position when moved
// from the measurement origin to the final pixel grid.
constexpr double text_clearance = 1.0;

bool area_is_valid(const agg::trans_affine& area)
{
    return area.sx >= minimum_plot_extent && area.sy >= minimum_plot_extent;
}

struct measured_title {
    std::unique_ptr<text> value;
    agg::rect_d ink;

    double width() const { return value ? ink.x2 - ink.x1 : 0.0; }
    double height() const { return value ? ink.y2 - ink.y1 : 0.0; }

    std::unique_ptr<text> place(double left, double bottom) {
        if (value) {
            value->set_point(left - ink.x1, bottom - ink.y1);
        }
        return std::move(value);
    }
};

measured_title measure_title(const char* content, double size, double angle)
{
    measured_title result;
    result.value = std::make_unique<text>(content, size);
    result.value->angle(angle);
    if (!result.value->ink_bounds(result.ink)) {
        result.value.reset();
    }
    return result;
}

measured_title fit_title(const str& content, double size, double angle,
                         double width, double height)
{
    if (str_is_null(&content) || width <= 0.0 || height <= 0.0) {
        return {};
    }
    const auto fits = [&](const measured_title& candidate) {
        return candidate.value && candidate.width() <= width && candidate.height() <= height;
    };
    auto full = measure_title(content.cstr(), size, angle);
    if (!full.value || fits(full)) {
        return full;
    }

    auto best = measure_title("...", size, angle);
    if (!fits(best)) {
        return {};
    }

    // Choose a prefix ending at a character boundary so the exported text
    // remains intact even when the input contains multibyte characters.
    const std::string source(content.cstr());
    std::vector<size_t> ends;
    for (size_t end = 1; end < source.size(); ++end) {
        if ((static_cast<unsigned char>(source[end]) & 0xC0) != 0x80) {
            ends.push_back(end);
        }
    }
    size_t first = 0, last = ends.size();
    while (first < last) {
        const size_t middle = first + (last - first) / 2;
        const std::string shortened = source.substr(0, ends[middle]) + "...";
        auto candidate = measure_title(shortened.c_str(), size, angle);
        if (fits(candidate)) {
            best = std::move(candidate);
            first = middle + 1;
        } else {
            last = middle;
        }
    }
    return best;
}

agg::rgba8 theme_color(elem_color c)
{
    return agg::rgba8(c >> 24, (c >> 16) & 255, (c >> 8) & 255, c & 255);
}

void draw_title(virtual_canvas& canvas, text* title, agg::rgba8 color)
{
    if (title) {
        canvas.draw(*title, color);
    }
}

} // namespace

// The guard must be held before any member initializer reads the source.
plot::plot(const plot& source) : plot(source, drawing_context(source))
{
}

plot::plot(const plot& source, const drawing_context&) :
    m_trans(source.m_trans), m_drawing_queue(source.m_drawing_queue), m_clip_flag(source.m_clip_flag),
    m_need_redraw(source.m_need_redraw), m_rect(source.m_rect),
    m_changes_accu(source.m_changes_accu), m_changes_pending(source.m_changes_pending),
    m_layers(source.m_layers), m_series(source.m_series),
    m_title(source.m_title), m_x_axis(source.m_x_axis), m_y_axis(source.m_y_axis), m_theme(source.m_theme),
    m_auto_limits(source.m_auto_limits), m_limits_explicit(source.m_limits_explicit),
    m_bbox_updated(source.m_bbox_updated),
    m_layout_dirty(source.m_layout_dirty),
    m_layout_generation(source.m_layout_generation),
    m_content_generation(source.m_content_generation),
    m_draw_end(source.m_draw_end)
{
    for (unsigned k = 0; k < plot_legend_location_count; k++) {
        if (const auto* source_legend = source.m_legend[k].get()) {
            m_legend[k] = std::make_unique<legend>(*source_legend);
        }
    }
}

void plot::commit_pending_draw()
{
    push_drawing_queue();
    m_need_redraw = m_layout_dirty;
    m_changes_pending.clear();
}

void plot::add(std::unique_ptr<sg_drawable> elem)
{
    if (!elem) {
        throw std::invalid_argument("drawable must not be null");
    }
    const bool enlarge = m_auto_limits && !fit_inside(*elem);
    m_drawing_queue.add(std::move(elem));
    ++m_draw_end;
    if (enlarge) {
        m_bbox_updated = false;
        m_limits_explicit = false;
        invalidate_layout();
    }
}

void plot::append_drawables(sg_drawable_list drawing)
{
    const auto count = drawing.size();
    if (!count) return;

    bool enlarge = false;
    if (m_auto_limits) {
        for (const auto& elem : drawing) {
            if (!fit_inside(*elem)) {
                enlarge = true;
                break;
            }
        }
    }
    m_drawing_queue.append(std::move(drawing));
    m_draw_end += count;
    if (enlarge) {
        m_bbox_updated = false;
        m_limits_explicit = false;
        invalidate_layout();
    }
}

void plot::push_drawing_queue()
{
    if (has_drawing_queue()) {
        auto& layer = m_layers.back();
        layer.append(std::move(m_drawing_queue));
        layer.bounds_valid = false;
    }
}

void plot::clear_drawing_queue()
{
    if (has_drawing_queue()) {
        invalidate_auto_bounds();
    }
    m_drawing_queue.clear();
    ++m_content_generation;
}

namespace {

agg::trans_affine view_transform(const agg::rect_d& view)
{
    const double sx = 1.0 / (view.x2 - view.x1);
    const double sy = 1.0 / (view.y2 - view.y1);
    return {sx, 0.0, 0.0, sy, -view.x1 * sx, -view.y1 * sy};
}

}

bool plot::valid_view(const agg::rect_d& view, axis_scales scales)
{
    units x, y;
    if (!scales.accepts(view.x1, view.y1) || !scales.accepts(view.x2, view.y2) ||
        !(view.x1 < view.x2 && view.y1 < view.y2) ||
        (!scales.log_x && !x.try_set(view.x1, view.x2)) ||
        (!scales.log_y && !y.try_set(view.y1, view.y2))) {
        return false;
    }
    const auto data = view_transform(scales.forward_bounds(view));
    return std::isfinite(data.sx) && std::isfinite(data.sy) &&
           std::isfinite(data.tx) && std::isfinite(data.ty);
}

plot_render_info plot::draw_virtual_canvas(canvas_type& canvas, const agg::trans_affine& slot,
                                          const plot_view& view)
{
    if (m_x_axis.active || m_y_axis.active || !str_is_null(&m_title) ||
        !str_is_null(&m_x_axis.title) || !str_is_null(&m_y_axis.title)) {
        initialize_fonts();
    }
    before_draw();
    units x_units, y_units;
    const auto mapping = scales();
    const auto* bounds = view.bounds;
    const bool override_view = bounds && valid_view(*bounds, mapping);
    if (override_view) {
        x_units.set(bounds->x1, bounds->x2);
        y_units.set(bounds->y1, bounds->y2);
    }
    const auto data = override_view ? view_transform(mapping.forward_bounds(*bounds)) : m_trans;
    plot_layout layout = compute_plot_layout(slot, data, override_view ? &x_units : nullptr,
                                             override_view ? &y_units : nullptr, view);
    const agg::rect_i clip = rect_of_slot_matrix<int>(slot);
    // Fill each plot's own slot, including its margins and outside legends.
    if (m_theme.background != 0xffffffff) {
        sg_path background;
        auto& box = background.self();
        box.move_to(slot.tx, slot.ty);
        box.line_to(slot.tx + slot.sx, slot.ty);
        box.line_to(slot.tx + slot.sx, slot.ty + slot.sy);
        box.line_to(slot.tx, slot.ty + slot.sy);
        box.close_polygon();
        canvas.clip_logical_area(clip);
        canvas.draw(background, theme_color(m_theme.background));
        canvas.reset_clipping();
    }
    if (layout.title) {
        canvas.clip_logical_area(clip);
        draw_title(canvas, layout.title.get(), theme_color(m_theme.title));
        canvas.reset_clipping();
    }
    plot_render_info info;
    info.scales = mapping;
    info.active_area = layout.plot_active_area;
    info.interactive_clip = view.clip || override_view;
    info.layout_generation = m_layout_generation;
    info.content_generation = m_content_generation;
    const auto& active_area = info.active_area;
    if (plot_layout::is_area_defined(active_area)) {
        info.data_to_screen = data;
        trans_affine_compose(info.data_to_screen, active_area);
        info.axis_bounds = override_view ? mapping.forward_bounds(*bounds) :
            agg::rect_d(-data.tx / data.sx, -data.ty / data.sy,
                        (1.0 - data.tx) / data.sx, (1.0 - data.ty) / data.sy);
        info.visible_bounds = override_view ? *bounds : mapping.inverse_bounds(info.axis_bounds);
        draw_outside_legends(canvas, layout, clip);
        canvas.clip_logical_area(clip);
        if (m_x_axis.grid) {
            layout.x_ticks.draw_grid(canvas, active_area, theme_color(m_theme.major_grid), theme_color(m_theme.minor_grid));
            layout.y_ticks.draw_grid(canvas, active_area, theme_color(m_theme.major_grid), theme_color(m_theme.minor_grid));
        }
        layout.x_ticks.draw(canvas, active_area, theme_color(m_theme.labels));
        layout.y_ticks.draw(canvas, active_area, theme_color(m_theme.labels));
        draw_title(canvas, layout.x_title.get(), theme_color(m_theme.title));
        draw_title(canvas, layout.y_title.get(), theme_color(m_theme.title));
        canvas.reset_clipping();
        draw_elements(canvas, info);
        draw_inside_legends(canvas, active_area, clip, nullptr, info.interactive_clip);
    }
    return info;
}

void plot::clip_plot_area(canvas_type& canvas, const plot_render_info& info)
{
    if (clip_is_active() || info.interactive_clip)
    {
        agg::rect_base<int> clip = rect_of_slot_matrix<int>(info.active_area);
        canvas.clip_logical_area(clip);
    }
}

void plot::draw_elements(canvas_type& canvas, const plot_render_info& info)
{
    clip_plot_area(canvas, info);
    const plot_projection projection(info.data_to_screen, info.scales);

    for (auto& layer : m_layers)
    {
        for (auto& element : layer) {
            element->draw(canvas, projection);
        }
    }

    canvas.reset_clipping();
}

void plot::compute_user_trans()
{
    agg::rect_d rin = m_rect.is_defined() ? m_rect.rect() : agg::rect_d(0, 0, 1, 1);
    agg::rect_d r;
    m_x_axis.get_limits(rin.x1, rin.x2, r.x1, r.x2);
    m_y_axis.get_limits(rin.y1, rin.y2, r.y1, r.y2);
    const double dx = r.x2 - r.x1, dy = r.y2 - r.y1;
    const double fx = (dx == 0 ? 1.0 : 1/dx), fy = (dy == 0 ? 1.0 : 1/dy);
    this->m_trans = agg::trans_affine(fx, 0.0, 0.0, fy, -r.x1 * fx, -r.y1 * fy);
}

void plot::draw_grid(const axis_e dir, const units& u,
                         const agg::trans_affine& user_mtx,
                         agg::path_storage& ln)
{
    const double eps = 1.0e-3;
    const bool isx = (dir == x_axis);

    int jinf = u.begin(), jsup = u.end();
    for (int j = jinf+1; j < jsup; j++)
    {
        double uq = u.mark_value(j);
        double x = (isx ? uq : 0), y = (isx ? 0.0 : uq);
        user_mtx.transform(&x, &y);
        const double q = (isx ? x : y);

        if (q >= -eps && q <= 1.0 + eps)
        {
            ln.move_to(isx ? q : 0.0, isx ? 0.0 : q);
            ln.line_to(isx ? q : 1.0, isx ? 1.0 : q);
        }
    }
}

plot_layout plot::compute_plot_layout(const agg::trans_affine& slot, const agg::trans_affine& data,
                                     const units* x_units, const units* y_units,
                                     const plot_view& view)
{
    plot_layout layout;
    agg::rect_d inner(slot.tx + plot_margin, slot.ty + plot_margin,
                      slot.tx + slot.sx - plot_margin, slot.ty + slot.sy - plot_margin);
    auto title = fit_title(m_title, plot_title_size, 0.0, inner.x2 - inner.x1,
                           inner.y2 - inner.y1);
    if (title.value) {
        const double left = (inner.x1 + inner.x2 - title.width()) / 2.0;
        inner.y2 -= title.height();
        layout.title = title.place(left, inner.y2);
        inner.y2 -= title_gap;
    }

    auto place_side_legend = [&](int location, bool left) {
        legend* value = m_legend[location].get();
        if (!value || value->empty()) {
            return;
        }
        const legend_size size = value->measure(legend_direction::vertical);
        const double width = size.width + 2.0 * legend_padding;
        const double height = std::min(size.height + 2.0 * legend_padding,
                                       std::max(0.0, inner.y2 - inner.y1));
        const double x = left ? inner.x1 : inner.x2 - width;
        const double y = (inner.y1 + inner.y2 - height) / 2.0;
        layout.legend_area[location] = agg::trans_affine(width, 0.0, 0.0, height, x, y);
        if (left) {
            inner.x1 += width;
        } else {
            inner.x2 -= width;
        }
    };
    place_side_legend(plot_legend_right, false);
    place_side_legend(plot_legend_left, true);

    auto place_row_legend = [&](int location, bool top) {
        legend* value = m_legend[location].get();
        if (!value || value->empty()) {
            return;
        }
        const double max_width = std::max(0.0, inner.x2 - inner.x1 - 2.0 * legend_padding);
        const legend_size size = value->measure(legend_direction::horizontal, max_width);
        const double width = std::min(size.width + 2.0 * legend_padding,
                                      std::max(0.0, inner.x2 - inner.x1));
        const double height = size.height + 2.0 * legend_padding;
        const double x = (inner.x1 + inner.x2 - width) / 2.0;
        const double y = top ? inner.y2 - height : inner.y1;
        layout.legend_area[location] = agg::trans_affine(width, 0.0, 0.0, height, x, y);
        if (top) {
            inner.y2 -= height;
        } else {
            inner.y1 += height;
        }
    };
    place_row_legend(plot_legend_bottom, false);
    place_row_legend(plot_legend_top, true);

    const agg::trans_affine area(inner.x2 - inner.x1, 0.0, 0.0,
                                 inner.y2 - inner.y1, inner.x1, inner.y1);
    if (area_is_valid(area)) {
        layout_axes(layout, area, data, x_units, y_units, view);
    }

    return layout;
}

void plot::layout_axes(plot_layout& layout, const agg::trans_affine& area,
                      const agg::trans_affine& data, const units* x_units, const units* y_units,
                      const plot_view& view)
{
    layout.x_ticks = m_x_axis.prepare(data, tick_label_size, x_units, theme_color(m_theme.axis));
    layout.y_ticks = m_y_axis.prepare(data, tick_label_size, y_units, theme_color(m_theme.axis));
    auto x_title = fit_title(m_x_axis.title, axis_title_size, 0.0, area.sx, area.sy);
    auto y_title = fit_title(m_y_axis.title, axis_title_size, M_PI / 2.0, area.sx, area.sy);

    const auto place_titles = [&](const agg::trans_affine& active) {
        if (x_title.width() > active.sx) {
            x_title = fit_title(m_x_axis.title, axis_title_size, 0.0, active.sx, x_title.height());
        }
        if (y_title.height() > active.sy) {
            y_title = fit_title(m_y_axis.title, axis_title_size, M_PI / 2.0, y_title.width(), active.sy);
        }
        layout.x_title = x_title.place(active.tx + (active.sx - x_title.width()) / 2.0, area.ty);
        layout.y_title = y_title.place(area.tx, active.ty + (active.sy - y_title.height()) / 2.0);
        layout.plot_active_area = active;
    };

    const auto measure_ends = [](const axis_layout& ticks, double length) {
        // A long endpoint label must not use up the space needed by the data
        // and interior labels. Budget at most half the spare length for both
        // endpoint gutters, then test label positions on the resolved axis.
        const double budget = std::max(0.0, length - minimum_plot_extent) / 4.0;
        return ticks.measure(std::max(0.0, length - 2.0 * budget),
                             std::max(0.0, length), budget);
    };

    axis_layout::margins x_ticks, y_ticks;
    const auto measure_area = [&]() {
        double x_depth = layout.x_ticks.measure(area.sx, area.sx).depth;
        double y_depth = layout.y_ticks.measure(area.sy, area.sy).depth;
        // Leave room for the additional digits that commonly appear on zoom.
        if (view.clip && m_x_axis.active) {
            x_depth = std::max(x_depth, std::min(32.0, area.sy * 0.16));
        }
        if (view.clip && m_y_axis.active) {
            y_depth = std::max(y_depth, std::min(60.0, area.sx * 0.20));
        }
        const double bottom = x_depth + text_clearance +
                              (x_title.value ? x_title.height() + title_gap : 0.0);
        const double left = y_depth + text_clearance +
                            (y_title.value ? y_title.width() + title_gap : 0.0);
        x_ticks = measure_ends(layout.x_ticks, area.sx - left - text_clearance);
        y_ticks = measure_ends(layout.y_ticks, area.sy - bottom - text_clearance);
        // Keep endpoint labels in their own bands at the lower-left corner.
        const double x = left + x_ticks.start;
        const double y = bottom + y_ticks.start;
        return agg::trans_affine(area.sx - x - x_ticks.end - text_clearance, 0.0, 0.0,
                                 area.sy - y - y_ticks.end - text_clearance,
                                 area.tx + x, area.ty + y);
    };
    if (view.fixed_area) {
        const auto& fixed = *view.fixed_area;
        const double left = fixed.tx - area.tx;
        const double bottom = fixed.ty - area.ty;
        const double right = area.sx - left - fixed.sx;
        const double top = area.sy - bottom - fixed.sy;
        const double x_title_band = x_title.value ? x_title.height() + title_gap : 0;
        const double y_title_band = y_title.value ? y_title.width() + title_gap : 0;
        if (left >= y_title_band && bottom >= x_title_band && right >= 0 && top >= 0) {
            // New tick labels must fit the gutters of the displayed view so
            // changing tick precision doesn't move the data under the pointer.
            const double x_depth = std::max(0.0, bottom - x_title_band - text_clearance);
            const double y_depth = std::max(0.0, left - y_title_band - text_clearance);
            const double x_label_band = std::min(x_depth, layout.x_ticks.measure(fixed.sx, fixed.sx).depth);
            const double y_label_band = std::min(y_depth, layout.y_ticks.measure(fixed.sy, fixed.sy).depth);
            layout.x_ticks.fit_labels(fixed.sx, y_depth - y_label_band, right, x_depth);
            layout.y_ticks.fit_labels(fixed.sy, x_depth - x_label_band, top, y_depth);
            place_titles(fixed);
            return;
        }
    }

    auto active = measure_area();
    if (active.sx < minimum_plot_extent) {
        layout.y_ticks.clear_labels();
    }
    if (active.sy < minimum_plot_extent) {
        layout.x_ticks.clear_labels();
    }
    if (!area_is_valid(active)) {
        active = measure_area();
    }
    if (!area_is_valid(active)) {
        layout.x_ticks.clear_labels();
        layout.y_ticks.clear_labels();
        x_title.value.reset();
        y_title.value.reset();
        active = measure_area();
    }
    if (!area_is_valid(active)) {
        return;
    }

    layout.x_ticks.fit_labels(active.sx, x_ticks.start, x_ticks.end);
    layout.y_ticks.fit_labels(active.sy, y_ticks.start, y_ticks.end);
    place_titles(active);
}

void plot::draw_outside_legends(canvas_type& canvas, const plot_layout& layout,
                                const agg::rect_i& slot_clip)
{
    for (int k = plot_legend_right; k <= plot_legend_top; ++k) {
        legend* value = m_legend[k].get();
        const agg::trans_affine& area = layout.legend_area[k];
        if (!value || !plot_layout::is_area_defined(area)) {
            continue;
        }

        agg::rect_i clip = rect_of_slot_matrix<int>(area);
        if (!clip.clip(slot_clip)) {
            continue;
        }
        canvas.clip_logical_area(clip);
        const legend_direction direction =
            (k == plot_legend_bottom || k == plot_legend_top)
                ? legend_direction::horizontal
                : legend_direction::vertical;
        value->draw_outside(canvas, area, direction);
        canvas.reset_clipping();
    }
}

void plot::draw_inside_legends(canvas_type& canvas, const agg::trans_affine& active_area,
                              const agg::rect_i& slot_clip,
                              opt_rect<double>* painted_bounds, bool interactive_clip)
{
    bool clipped = false;
    for (int k = plot_legend_inside_top_left;
         k <= plot_legend_inside_right; ++k) {
        legend* value = m_legend[k].get();
        if (!value) {
            continue;
        }
        if (!clipped) {
            canvas.clip_logical_area((clip_is_active() || interactive_clip)
                                     ? rect_of_slot_matrix<int>(active_area) : slot_clip);
            clipped = true;
        }

        switch (k) {
        case plot_legend_inside_top_left:
            value->draw_inside(canvas, active_area, legend_corner::top_left, painted_bounds);
            break;
        case plot_legend_inside_top_right:
            value->draw_inside(canvas, active_area, legend_corner::top_right, painted_bounds);
            break;
        case plot_legend_inside_bottom_left:
            value->draw_inside(canvas, active_area, legend_corner::bottom_left, painted_bounds);
            break;
        case plot_legend_inside_bottom_right:
            value->draw_inside(canvas, active_area, legend_corner::bottom_right, painted_bounds);
            break;
        case plot_legend_inside_top:
            value->draw_inside_edge(canvas, active_area, legend_edge::top, painted_bounds);
            break;
        case plot_legend_inside_bottom:
            value->draw_inside_edge(canvas, active_area, legend_edge::bottom, painted_bounds);
            break;
        case plot_legend_inside_left:
            value->draw_inside_edge(canvas, active_area, legend_edge::left, painted_bounds);
            break;
        case plot_legend_inside_right:
            value->draw_inside_edge(canvas, active_area, legend_edge::right, painted_bounds);
            break;
        }
    }

    if (clipped) {
        canvas.reset_clipping();
    }
}

void plot::set_axis_labels_angle(axis_e axis_dir, double angle)
{
    get_axis(axis_dir).set_labels_angle(angle);
    invalidate_layout();
}

void plot::set_units(bool _use_units)
{
    if (use_units() != _use_units)
    {
        m_x_axis.active = _use_units;
        m_y_axis.active = _use_units;
        invalidate_layout();
        compute_user_trans();
    }
}

void plot::update_units()
{
    units& ux = m_x_axis.u;
    units& uy = m_y_axis.u;
    if (m_rect.is_defined())
    {
        const rect_base<double>& r = m_rect.rect();
        ux.set(r.x1, r.x2);
        uy.set(r.y1, r.y2);
    }
    else
    {
        ux.clear();
        uy.clear();
    }

    compute_user_trans();
}

bool plot::set_limits(const agg::rect_d& r)
{
    const auto mapping = scales();
    if ((mapping.log_x && !(r.x1 > 0 && r.x1 < r.x2 && std::isfinite(r.x2))) ||
        (mapping.log_y && !(r.y1 > 0 && r.y1 < r.y2 && std::isfinite(r.y2)))) {
        return false;
    }
    m_limits_explicit = true;
    m_bbox_updated = true;
    m_rect.set(r);
    update_units();
    invalidate_layout();
    return true;
}

void plot::unset_limits()
{
    m_limits_explicit = false;
    m_rect.clear();
    update_units();
    invalidate_layout();
}

bool plot::set_axis_logarithmic(axis_e dir, bool logarithmic)
{
    if (logarithmic && m_series.requires_linear_axes()) return false;
    auto& ax = get_axis(dir);
    if (ax.logarithmic == logarithmic) {
        return true;
    }
    if (logarithmic && ax.use_categories) {
        for (size_t i = 0; i < ax.categories.size(); ++i) {
            if (!(ax.categories[i].value > 0)) return false;
        }
    }
    if (logarithmic && m_limits_explicit && m_rect.is_defined()) {
        const auto& r = m_rect.rect();
        const double low = dir == x_axis ? r.x1 : r.y1;
        const double high = dir == x_axis ? r.x2 : r.y2;
        if (!(low > 0 && low < high && std::isfinite(high))) {
            return false;
        }
    }
    ax.logarithmic = logarithmic;
    for (auto& layer : m_layers) {
        layer.bounds_valid = false;
    }
    m_bbox_updated = m_limits_explicit;
    update_units();
    invalidate_layout();
    return true;
}

bool plot::set_axis_ticks(axis_e dir, const double* positions, const char* const* labels, size_t count)
{
    auto& ax = get_axis(dir);
    if (count && (!positions || !labels)) return false;
    if (dir == x_axis && m_series.categorical()) return false;
    for (size_t i = 0; i < count; ++i) {
        if (!labels[i] || !std::isfinite(positions[i]) || (ax.logarithmic && positions[i] <= 0))
            return false;
    }
    category_map replacement;
    for (size_t i = 0; i < count; ++i) replacement.add_item(positions[i], labels[i]);
    ax.categories.swap(replacement);
    ax.use_categories = true;
    invalidate_layout();
    return true;
}

bool plot::reset_axis_ticks(axis_e dir)
{
    if (dir == x_axis && m_series.categorical()) return false;
    disable_categories(dir);
    invalidate_layout();
    return true;
}

bool plot::push_layer()
{
    if (m_layers.size() >= max_layers)
        return false;

    try {
        m_layers.reserve(m_layers.size() + 1);
        before_draw();
        push_drawing_queue();
        m_series.push();
        m_layers.emplace_back();
    } catch (const std::bad_alloc&) {
        return false;
    }

    return true;
}

bool plot::pop_layer()
{
    if (m_layers.size() <= 1)
        return false;

    m_layers.pop_back();
    clear_series(true);

    clear_drawing_queue();
    invalidate_layout();

    m_bbox_updated = m_limits_explicit;
    return true;
}

void plot::invalidate_auto_bounds()
{
    if (m_auto_limits && !m_limits_explicit && m_bbox_updated) {
        m_bbox_updated = false;
        invalidate_layout();
    }
}

void plot::clear_current_layer()
{
    clear_series(false);
    clear_drawing_queue();
    auto& layer = m_layers.back();
    layer.clear();
    layer.bounds_valid = false;
    m_changes_pending = m_changes_accu;
    m_changes_accu.clear();
    invalidate_auto_bounds();
}

void plot::replace_current_layer(sg_drawable_list drawing)
{
    clear_current_layer();
    static_cast<sg_drawable_list&>(m_layers.back()) = std::move(drawing);
    if (m_auto_limits) {
        m_limits_explicit = false;
        invalidate_auto_bounds();
    }
}

int plot::current_layer_index()
{
    return m_layers.size();
}

bool plot::fit_inside(const sg_drawable& elem) const
{
    const opt_rect<double> bounds = data_bounds(elem);
    if (!bounds.is_defined()) {
        return true;
    }
    if (!m_bbox_updated || !m_rect.is_defined()) {
        return false;
    }

    const agg::rect_d& r = bounds.rect();
    const agg::rect_d& bb = m_rect.rect();
    return bb.hit_test(r.x1, r.y1) && bb.hit_test(r.x2, r.y2);
}


opt_rect<double> plot::data_bounds(const sg_drawable& elem) const
{
    const auto mapping = scales();
    return mapping.logarithmic() ? elem.log_data_bounds(plot_projection({}, mapping)) : elem.data_bounds();
}

void plot::before_draw()
{
    if (!m_auto_limits || m_bbox_updated) return;

    opt_rect<double> box;
    for (auto& layer : m_layers) {
        if (!layer.bounds_valid) {
            layer.bounds.clear();
            for (const auto& d : layer) {
                layer.bounds.add<rect_union>(data_bounds(*d));
            }
            layer.bounds_valid = true;
        }
        box.add<rect_union>(layer.bounds);
    }
    for (const auto& d : m_drawing_queue) {
        box.add<rect_union>(data_bounds(*d));
    }
    m_rect = box;
    update_units();
    m_bbox_updated = true;
}

} /* namespace graphics */
