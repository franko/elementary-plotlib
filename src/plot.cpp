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

void draw_title(virtual_canvas& canvas, text* title)
{
    if (title) {
        canvas.draw(*title, colors::black());
    }
}

} // namespace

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
    if (enlarge) {
        m_bbox_updated = false;
        m_need_redraw = true;
        m_enlarged_layer = true;
    }
}

void plot::push_drawing_queue()
{
    current_layer()->append(std::move(m_drawing_queue));
}

void plot::clear_drawing_queue()
{
    m_drawing_queue.clear();
}

agg::trans_affine plot::draw_virtual_canvas(canvas_type& canvas, const agg::trans_affine& slot)
{
    if (!global_fonts_initialized &&
        (m_x_axis.active || m_y_axis.active || !str_is_null(&m_title) ||
         !str_is_null(&m_x_axis.title) || !str_is_null(&m_y_axis.title))) {
        initialize_fonts();
    }
    before_draw();
    plot_layout layout = compute_plot_layout(slot);
    const agg::rect_i clip = rect_of_slot_matrix<int>(slot);
    if (layout.title) {
        canvas.clip_logical_area(clip);
        draw_title(canvas, layout.title.get());
        canvas.reset_clipping();
    }
    const auto& active_area = layout.plot_active_area;
    if (plot_layout::is_area_defined(active_area)) {
        draw_outside_legends(canvas, layout, clip);
        canvas.clip_logical_area(clip);
        layout.x_ticks.draw(canvas, active_area);
        layout.y_ticks.draw(canvas, active_area);
        draw_title(canvas, layout.x_title.get());
        draw_title(canvas, layout.y_title.get());
        canvas.reset_clipping();
        draw_elements(canvas, active_area);
        draw_inside_legends(canvas, active_area, clip);
    }
    return active_area;
}

agg::trans_affine plot::get_model_matrix(const agg::trans_affine& active_area)
{
    agg::trans_affine m = m_trans;
    trans_affine_compose(m, active_area);
    return m;
}

void plot::clip_plot_area(canvas_type& canvas, const agg::trans_affine& area_mtx)
{
    if (this->clip_is_active())
    {
        agg::rect_base<int> clip = rect_of_slot_matrix<int>(area_mtx);
        canvas.clip_logical_area(clip);
    }
}

void plot::draw_elements(canvas_type& canvas, const agg::trans_affine& active_area)
{
    const agg::trans_affine m = get_model_matrix(active_area);

    clip_plot_area(canvas, active_area);

    for (auto& layer : m_layers)
    {
        for (auto& element : layer) {
            element->draw(canvas, m);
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

plot_layout plot::compute_plot_layout(const agg::trans_affine& slot)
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
        layout_axes(layout, area);
    }

    return layout;
}

void plot::layout_axes(plot_layout& layout, const agg::trans_affine& area)
{
    layout.x_ticks = m_x_axis.prepare(m_trans, tick_label_size);
    layout.y_ticks = m_y_axis.prepare(m_trans, tick_label_size);
    auto x_title = fit_title(m_x_axis.title, axis_title_size, 0.0, area.sx, area.sy);
    auto y_title = fit_title(m_y_axis.title, axis_title_size, M_PI / 2.0, area.sx, area.sy);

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
        const double bottom = layout.x_ticks.measure(area.sx, area.sx).depth +
                              (x_title.value ? x_title.height() + title_gap : 0.0) +
                              text_clearance;
        const double left = layout.y_ticks.measure(area.sy, area.sy).depth +
                            (y_title.value ? y_title.width() + title_gap : 0.0) +
                            text_clearance;
        x_ticks = measure_ends(layout.x_ticks, area.sx - left - text_clearance);
        y_ticks = measure_ends(layout.y_ticks, area.sy - bottom - text_clearance);
        // Keep endpoint labels in their own bands at the lower-left corner.
        const double x = left + x_ticks.start;
        const double y = bottom + y_ticks.start;
        return agg::trans_affine(area.sx - x - x_ticks.end - text_clearance, 0.0, 0.0,
                                 area.sy - y - y_ticks.end - text_clearance,
                                 area.tx + x, area.ty + y);
    };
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
    if (x_title.width() > active.sx) {
        x_title = fit_title(m_x_axis.title, axis_title_size, 0.0, active.sx, x_title.height());
    }
    if (y_title.height() > active.sy) {
        y_title = fit_title(m_y_axis.title, axis_title_size, M_PI / 2.0, y_title.width(), active.sy);
    }
    layout.x_title = x_title.place(active.tx + (active.sx - x_title.width()) / 2.0, area.ty);
    layout.y_title = y_title.place(area.tx, active.ty + (active.sy - y_title.height()) / 2.0);
    layout.plot_active_area = active;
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
                               opt_rect<double>* painted_bounds)
{
    bool clipped = false;
    for (int k = plot_legend_inside_top_left;
         k <= plot_legend_inside_right; ++k) {
        legend* value = m_legend[k].get();
        if (!value) {
            continue;
        }
        if (!clipped) {
            canvas.clip_logical_area(clip_is_active() ? rect_of_slot_matrix<int>(active_area)
                                                      : slot_clip);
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

void plot::set_limits(const agg::rect_base<double>& r)
{
    m_rect.set(r);
    update_units();
    m_need_redraw = true;
}

void plot::unset_limits()
{
    m_rect.clear();
    update_units();
    m_need_redraw = true;
}

bool plot::push_layer()
{
    if (m_layers.size() >= max_layers)
        return false;

    try {
        m_layers.reserve(m_layers.size() + 1);
        before_draw();
        push_drawing_queue();
        m_layers.emplace_back();
    } catch (const std::bad_alloc&) {
        return false;
    }

    if (m_auto_limits) {
        if (m_rect.is_defined()) {
            parent_layer()->set_bounding_box(m_rect.rect());
        }
        m_bbox_updated = true;
        m_enlarged_layer = false;
    }

    return true;
}

bool plot::pop_layer()
{
    if (m_layers.size() <= 1)
        return false;

    m_layers.pop_back();

    clear_drawing_queue();
    m_need_redraw = true;

    if (m_auto_limits) {
        if (m_enlarged_layer)
            m_bbox_updated = false;
        m_enlarged_layer = true;
    }

    return true;
}

void plot::set_opt_limits(const opt_rect<double>& r) {
    if (r.is_defined()) {
        set_limits(r.rect());
    } else {
        unset_limits();
    }
}

void plot::clear_current_layer()
{
    item_list* current = current_layer();
    clear_drawing_queue();
    current->clear();
    m_changes_pending = m_changes_accu;
    m_changes_accu.clear();

    if (m_auto_limits) {
        if (m_enlarged_layer) {
            item_list* parent = parent_layer();
            if (parent) {
                set_opt_limits(parent->bounding_box());
            } else {
                unset_limits();
            }
        }
        m_bbox_updated = true;
        m_enlarged_layer = false;
    }
}

int plot::current_layer_index()
{
    return m_layers.size();
}

bool plot::fit_inside(const sg_drawable& elem) const
{
    const opt_rect<double> bounds = elem.data_bounds();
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


void plot::calc_layer_bounding_box(plot::item_list* layer, opt_rect<double>& rect)
{
    for (const auto& d : *layer) {
        rect.add<rect_union>(d->data_bounds());
    }
}

void plot::calc_bounding_box()
{
    opt_rect<double> box;
    unsigned n = nb_layers();
    for (unsigned j = 0; j < n-1; j++) {
        box.add<rect_union>(get_layer(j)->bounding_box());
    }

    calc_layer_bounding_box(get_layer(n-1), box);
    for (const auto& d : m_drawing_queue)
    {
        box.add<rect_union>(d->data_bounds());
    }

    m_rect = box;
}

void plot::check_bounding_box()
{
    calc_bounding_box();
    update_units();
    m_bbox_updated = true;
}

void plot::before_draw()
{
    if (m_auto_limits && !m_bbox_updated) {
        check_bounding_box();
    }
}

} /* namespace graphics */
