
/* plot.h
 *
 * Copyright (C) 2009-2011 Francesco Abbate
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#pragma once

#include <cstdint>
#include <new>
#include <mutex>

#include "utils.h"
#include "strpp.h"
#include "canvas.h"
#include "units.h"
#include "rect.h"
#include "sg_element.h"
#include "legend.h"
#include "series_book.h"
#include "elem/histogram.h"
#include "elem/normal_qq.h"
#include "text.h"
#include "plot_axis.h"
#include "elem/elem_c.h"

#include "agg_array.h"
#include "agg_bounding_rect.h"
#include "agg_color_rgba.h"
#include "agg_path_storage.h"

template <class Canvas>
class canvas_adapter : public virtual_canvas {
public:
    canvas_adapter(Canvas* c) : m_canvas(c) {}

    virtual void draw(elem_object& vs, agg::rgba8 c) {
        m_canvas->draw(vs, c);
    }

    virtual void draw_outline_noaa(elem_object& vs, agg::rgba8 c) {
        m_canvas->draw_outline_noaa(vs, c);
    }

    virtual void draw_noaa(elem_object& vs, agg::rgba8 c) {
        m_canvas->draw_noaa(vs, c);
    }

    virtual void clip_logical_area(const agg::rect_base<int>& clip) {
        m_canvas->clip_logical_area(clip);
    }

    virtual void reset_clipping() {
        m_canvas->reset_clipping();
    }

private:
    Canvas* m_canvas;
};

enum plot_legend_location_e {
    plot_legend_right = 0,
    plot_legend_left = 1,
    plot_legend_bottom = 2,
    plot_legend_top = 3,
    plot_legend_inside_top_left = 4,
    plot_legend_inside_top_right = 5,
    plot_legend_inside_bottom_left = 6,
    plot_legend_inside_bottom_right = 7,
    plot_legend_inside_top = 8,
    plot_legend_inside_bottom = 9,
    plot_legend_inside_left = 10,
    plot_legend_inside_right = 11,
    plot_legend_location_count = 12,
};

struct plot_layout {
    plot_layout() {
        for (int k = 0; k < plot_legend_location_count; ++k) {
            set_area_undefined(legend_area[k]);
        }
        set_area_undefined(plot_active_area);
    }

    static void set_area_undefined(agg::trans_affine& m) {
        m.sx = -1.0;
    }

    static bool is_area_defined(const agg::trans_affine& m)
    {
        return m.sx > 0.0 && m.sy > 0.0;
    }

    std::unique_ptr<graphics::text> title, x_title, y_title;
    graphics::axis_layout x_ticks{graphics::x_axis}, y_ticks{graphics::y_axis};

    agg::trans_affine legend_area[plot_legend_location_count];
    agg::trans_affine plot_active_area;
};

struct plot_render_info {
    agg::trans_affine active_area = agg::trans_affine_scaling(0.0);
    // On log plots the affine takes axis coordinates (log10 on logged axes).
    agg::trans_affine data_to_screen;
    axis_scales scales;
    agg::rect_d visible_bounds{};
    agg::rect_d axis_bounds{};
    bool interactive_clip = false;
    unsigned layout_generation = 0;
    uint64_t content_generation = 0;
};

struct plot_view {
    const agg::rect_d* bounds = nullptr;
    const agg::trans_affine* fixed_area = nullptr;
    bool clip = false;
};

namespace graphics {

class plot {

    static const unsigned max_layers = 8;

protected:
    struct item_list : sg_drawable_list {
        item_list() = default;
        item_list(const item_list&) = default;
        item_list(item_list&&) noexcept = default;

        // An empty layer (or one with no valid samples) also has cached bounds.
        opt_rect<double> bounds;
        bool bounds_valid = false;
    };

public:
    typedef virtual_canvas canvas_type;

    enum { show_units = 1 << 0, auto_limits = 1 << 1, clip_region = 1 << 2 };

    class drawing_context {
    public:
        explicit drawing_context(const plot& p): m_lock(p.m_drawing_mutex) {
        }
    private:
        std::lock_guard<std::mutex> m_lock;
    };

    plot(unsigned flags) :
        m_clip_flag(flags & clip_region), m_need_redraw(true), m_layers(1),
        m_x_axis(x_axis, flags & show_units), m_y_axis(y_axis, flags & show_units),
        m_auto_limits(flags & auto_limits),
        m_bbox_updated(true), m_layout_dirty(false)
    {
        compute_user_trans();
    };


    plot(const plot& source);

    plot(plot&& source) :
            m_trans(source.m_trans), m_clip_flag(source.m_clip_flag),
            m_need_redraw(source.m_need_redraw), m_rect(source.m_rect),
            m_changes_accu(source.m_changes_accu), m_changes_pending(source.m_changes_pending),
            m_layers(1),
            m_title(source.m_title), m_x_axis(source.m_x_axis), m_y_axis(source.m_y_axis), m_theme(source.m_theme),
            m_auto_limits(source.m_auto_limits), m_limits_explicit(source.m_limits_explicit),
            m_bbox_updated(source.m_bbox_updated),
            m_layout_dirty(source.m_layout_dirty),
            m_layout_generation(source.m_layout_generation),
            m_content_generation(source.m_content_generation),
            m_draw_end(source.m_draw_end),
            m_drawing_mutex() {
        m_drawing_queue = std::move(source.m_drawing_queue);
        m_layers.swap(source.m_layers);
        std::swap(m_series, source.m_series);
        for (unsigned k = 0; k < plot_legend_location_count; k++) {
            m_legend[k] = std::move(source.m_legend[k]);
        }
    }

    ~plot() = default;

    str& title() {
        return m_title;
    }

    void set_title(const char *title) {
        set_string_property(m_title, title);
    }

    void set_x_axis_title(const char *title) {
        set_string_property(m_x_axis.title, title);
    }

    void set_y_axis_title(const char *title) {
        set_string_property(m_y_axis.title, title);
    }

    str& x_axis_title() {
        return m_x_axis.title;
    }
    str& y_axis_title() {
        return m_y_axis.title;
    }

    void set_legend(std::unique_ptr<legend> value, int where) {
        if (where < 0 || where >= plot_legend_location_count) {
            throw std::invalid_argument("invalid legend location");
        }
        if (m_series.location == where) m_series.location = -1;
        m_legend[where] = std::move(value);
        invalidate_layout();
    }

    void clear_legend(int where) {
        if (where < 0 || where >= plot_legend_location_count) {
            throw std::invalid_argument("invalid legend location");
        }
        if (m_series.location == where) m_series.location = -1;
        m_legend[where].reset();
        invalidate_layout();
    }

    axis& get_axis(axis_e axis_dir)
    {
        return (axis_dir == x_axis ? m_x_axis : m_y_axis);
    }

    const axis& get_axis(axis_e axis_dir) const
    {
        return (axis_dir == x_axis ? m_x_axis : m_y_axis);
    }

    void set_axis_labels_angle(axis_e axis, double angle);

    double get_axis_labels_angle(axis_e axis_dir) const
    {
        return get_axis(axis_dir).labels_angle();
    }

    void set_units(bool use_units);

    bool use_units() const {
        return m_x_axis.active;
    };

    void update_units();
    bool set_limits(const agg::rect_d& r);
    void unset_limits();
    bool set_axis_logarithmic(axis_e dir, bool logarithmic);
    bool set_axis_ticks(axis_e dir, const double* positions, const char* const* labels, size_t count);
    bool reset_axis_ticks(axis_e dir);
    elem_series_status add_series(const double*, const char* const*, const double*, size_t,
                                  const char*, elem_series_options);
    legend make_legend() const { return m_series.make_legend(m_theme.labels); }
    bool auto_legend(int location);
    elem_series_status add_histogram(const elem::statistics::Histogram&, const elem_histogram_options&);
    elem_series_status add_normal_qq(const elem::statistics::NormalQQ&, const elem_normal_qq_options&);

    void set_grid(bool enabled) {
        m_x_axis.grid = m_y_axis.grid = enabled;
        invalidate_layout();
    }

    void set_theme(const elem_plot_theme& theme) { m_theme = theme; refresh_legend(); invalidate_layout(); }
    elem_plot_theme theme() const { return m_theme; }

    axis_scales scales() const { return {m_x_axis.logarithmic, m_y_axis.logarithmic}; }

    void set_xaxis_comp_labels(ptr_list<factor_labels>* labels)
    {
        m_x_axis.set_comp_labels(labels);
        invalidate_layout();
    }

    void add(std::unique_ptr<sg_drawable> element);

    // Caller holds the drawing lock, as for add().
    void append_drawables(sg_drawable_list drawing);

    void add(sg_element element) {
        add(std::make_unique<sg_element>(std::move(element)));
    }

    void add(elem_object *object, agg::rgba8 stroke_color, float stroke_width, agg::rgba8 fill_color, unsigned flags = graphics::property::fill|graphics::property::stroke) {
        add(sg_element{object, stroke_color, stroke_width, fill_color, flags});
    }

    void before_draw();

    void get_bounding_rect(agg::rect_base<double>& bb)
    {
        before_draw();

        if (m_rect.is_defined())
            bb = m_rect.rect();
        else
            bb = agg::rect_base<double>(0.0, 0.0, 0.0, 0.0);
    }

    bool push_layer();
    bool pop_layer();
    void clear_current_layer();
    void replace_current_layer(sg_drawable_list drawing);
    bool has_drawing_queue() const { return m_drawing_queue.size() != 0; }

    struct draw_range {
        uint64_t begin, end;
    };

    // Positions survive a commit: it moves the queue into the layers without
    // changing the painter order. Read under the drawing lock.
    draw_range pending_draws() const {
        return {m_draw_end - m_drawing_queue.size(), m_draw_end};
    }

    /* drawing queue related methods */
    void push_drawing_queue();
    void clear_drawing_queue();
    int current_layer_index();

    bool clip_is_active() const {
        return m_clip_flag;
    };
    void set_clip_mode(bool flag) {
        m_clip_flag = flag;
    };

    bool need_redraw() const {
        return m_need_redraw;
    };

    unsigned layout_generation() const {
        return m_layout_generation;
    }
    uint64_t content_generation() const { return m_content_generation; }
    void commit_pending_draw();

    void pad_mode(bool req)
    {
        axis& ax = m_x_axis;
        if (req != ax.pad_units)
        {
            ax.pad_units = req;
            invalidate_layout();
            compute_user_trans();
        }
    };

    bool pad_mode() const {
        return m_x_axis.pad_units;
    }

    bool enable_label_format(axis_e dir, const char* fmt)
    {
        if (!fmt)
        {
            get_axis(dir).clear_label_format();
            invalidate_layout();
            return true;
        }

        units::format_e tag = units::parse_label_format(fmt);
        if (tag == units::format_invalid)
            return false;
        get_axis(dir).set_label_format(tag, fmt);
        invalidate_layout();
        return true;
    }

    void enable_categories(axis_e dir) {
        get_axis(dir).use_categories = true;
    }

    void disable_categories(axis_e dir)
    {
        axis& ax = get_axis(dir);
        ax.use_categories = false;
        ax.categories.clear();
    }

    void add_category_entry(axis_e dir, double v, const char* text)
    {
        axis& ax = get_axis(dir);
        ax.categories.add_item(v, text);
    }

    template <class Canvas>
    void draw_queue(drawing_context& dc, Canvas& canvas, const agg::trans_affine& m, const plot_render_info& inf, opt_rect<double>& bbox);

    template <class Canvas>
    void draw(drawing_context& dc, Canvas& canvas, const agg::trans_affine& m,
              plot_render_info* inf, const plot_view& view = {})
    {
        canvas_adapter<Canvas> vc(&canvas);
        const plot_render_info rendered = draw_virtual_canvas(vc, m, view);
        m_need_redraw = false;
        m_layout_dirty = false;
        if (inf)
            *inf = rendered;
    }

    template <class Canvas>
    void draw(drawing_context& dc, Canvas& canvas, const agg::rect_i& r,
              plot_render_info* inf, const plot_view& view = {})
    {
        draw(dc, canvas, affine_matrix(r), inf, view);
    }

    static bool valid_view(const agg::rect_d& view, axis_scales scales = {});

private:
    plot(const plot& source, const drawing_context&);

    plot_render_info draw_virtual_canvas(canvas_type& canvas, const agg::trans_affine& slot,
                                         const plot_view& view);

    void draw_grid(const axis_e dir, const units& u,
                   const agg::trans_affine& user_mtx,
                   agg::path_storage& ln);

    void draw_elements(canvas_type& canvas, const plot_render_info& info);
    void draw_outside_legends(canvas_type& canvas, const plot_layout& layout,
                              const agg::rect_i& slot_clip);
    void draw_inside_legends(canvas_type& canvas, const agg::trans_affine& active_area,
                             const agg::rect_i& slot_clip,
                              opt_rect<double>* painted_bounds = nullptr,
                              bool interactive_clip = false);

    plot_layout compute_plot_layout(const agg::trans_affine& slot, const agg::trans_affine& data,
                                    const units* x_units, const units* y_units,
                                    const plot_view& view);
    void layout_axes(plot_layout& layout, const agg::trans_affine& area,
                     const agg::trans_affine& data, const units* x_units, const units* y_units,
                     const plot_view& view);

    void clip_plot_area(canvas_type& canvas, const plot_render_info& info);

    void compute_user_trans();

    bool fit_inside(const sg_drawable& elem) const;
    opt_rect<double> data_bounds(const sg_drawable& elem) const;
    void invalidate_auto_bounds();

    void invalidate_layout() {
        m_layout_dirty = true;
        m_need_redraw = true;
        ++m_layout_generation;
    }

    void set_string_property(str& property, const char *new_value) {
        if (strcmp(property.cstr(), new_value) != 0) {
            property = new_value;
            invalidate_layout();
        }
    }

    agg::trans_affine m_trans;
    sg_drawable_list m_drawing_queue;

    bool m_clip_flag;

    bool m_need_redraw;
    opt_rect<double> m_rect;

    // keep trace of the region where changes happened since
    // the last pushlayer or clear
    opt_rect<double> m_changes_accu;
    opt_rect<double> m_changes_pending;
private:
    std::vector<item_list> m_layers;
    series_book m_series;
    void clear_series(bool pop);
    void append_series(series_record, sg_drawable_list, bool categorical = false);
    void refresh_legend();

    str m_title;

    axis m_x_axis, m_y_axis;
    elem_plot_theme m_theme{0xffffffff, 0x000000ff, 0x000000ff, 0x000000ff, 0xd3d3d3ff, 0xedededff};
    std::unique_ptr<legend> m_legend[plot_legend_location_count];

    bool m_auto_limits;
    bool m_limits_explicit = false;
    bool m_bbox_updated;
    bool m_layout_dirty;
    unsigned m_layout_generation = 0;
    uint64_t m_content_generation = 0; // Invalidates pixels after removal.
    uint64_t m_draw_end = 0;
    mutable std::mutex m_drawing_mutex;
};

template <class Canvas>
void plot::draw_queue(plot::drawing_context& dc, Canvas& _canvas, const agg::trans_affine& canvas_mtx, const plot_render_info& inf, opt_rect<double>& bb)
{
    const agg::trans_affine& active_area = inf.active_area;
    if (!plot_layout::is_area_defined(active_area)) {
        return;
    }
    canvas_adapter<Canvas> canvas(&_canvas);
    before_draw();

    clip_plot_area(canvas, inf);

    const bool has_damage = !inf.interactive_clip && m_changes_pending.is_defined();
    const bool repaint_inside_legends = has_drawing_queue() || has_damage;
    const plot_projection projection(inf.data_to_screen, inf.scales);
    for (auto& d : m_drawing_queue)
    {
        opt_rect<double> painted_bounds;
        d->draw(canvas, projection, &painted_bounds);
        bb.add<rect_union>(painted_bounds);
    }
    if (has_damage) {
        bb.add<rect_union>(m_changes_pending);
    }
    canvas.reset_clipping();

    if (repaint_inside_legends) {
        opt_rect<double> inside_bounds;
        draw_inside_legends(canvas, active_area, rect_of_slot_matrix<int>(canvas_mtx),
                             &inside_bounds, inf.interactive_clip);
        bb.add<rect_union>(inside_bounds);
    }
    if (!inf.interactive_clip)
        m_changes_accu.add<rect_union>(bb);
}

} /* namespace graphics */
