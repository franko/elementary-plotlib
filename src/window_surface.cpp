#include "window_surface.h"
#include <climits>
#include <cmath>
#include <cstddef>
#include <stb_image_write.h>

#include "colors.h"
#include "debug_priv.h"

namespace graphics {

namespace {

bool same_view(const std::optional<agg::rect_d>& a, const std::optional<agg::rect_d>& b)
{
    if (!a || !b) {
        return !a && !b;
    }
    return a->x1 == b->x1 && a->x2 == b->x2 && a->y1 == b->y1 && a->y2 == b->y2;
}

}

window_surface::window_surface(const char* split_str)
{
    split(split_str ? split_str : ".");
}

window_surface::~window_surface() = default;

void window_surface::split(const char* split_str)
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    m_part.parse(split_str);
    m_part.split();
    m_plots.clear();
    m_plots.resize(m_part.get_slot_number());
    ++m_attachment_generation;
}

int window_surface::attach(elem_plot* p, const char* slot_str)
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    const int index = m_part.get_slot_index(slot_str);
    if (index >= 0 && m_plots[index].plot_ptr != p) {
        auto& ref = m_plots[index];
        ref = {};
        ref.plot_ptr = p;
        ref.id = m_next_slot_id++;
        ++m_attachment_generation;
    }
    return index;
}

agg::pod_bvector<elem_plot *> window_surface::linked_plots() const
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    agg::pod_bvector<elem_plot *> plots;
    for (const auto& ref : m_plots) {
        if (ref.plot_ptr) {
            plots.add(ref.plot_ptr);
        }
    }
    return plots;
}

bool window_surface::resize(unsigned width, unsigned height, int pixel_width, int pixel_height)
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    m_canvas.reset();
    m_img.clear();
    m_width = m_height = 0;
    for (auto& ref : m_plots) {
        ref.rendered = {};
        ref.fixed_area.reset();
        ref.dirty = true;
    }
    if (!width || !height || pixel_width <= 0 || pixel_height <= 0 ||
        !m_img.resize(pixel_width, pixel_height)) {
        return false;
    }
    m_canvas.reset(new(std::nothrow) canvas(m_img, double(pixel_width) / width,
                                          double(pixel_height) / height, colors::white()));
    m_width = width;
    m_height = height;
    return bool(m_canvas);
}

agg::rect_i window_surface::slot_area(unsigned index) const
{
    return m_part.rect(index, m_width, m_height);
}

void window_surface::render_slot(plot::drawing_context& dc, plot_ref& ref, const agg::rect_i& area)
{
    ref.dirty = true;
    m_canvas->reset_clipping();
    m_canvas->clear_logical_area(area);
    auto& p = *ref.plot_ptr;
    if (ref.view && !plot::valid_view(*ref.view, p.scales())) {
        ref.view.reset();
        ref.fixed_area.reset();
    }
    const plot_view view{ref.view ? &*ref.view : nullptr,
                         ref.fixed_area ? &*ref.fixed_area : nullptr, m_navigation_enabled};
    p.draw(dc, *m_canvas, area, &ref.rendered, view);
    if (ref.view && plot_layout::is_area_defined(ref.rendered.active_area)) {
        ref.fixed_area = ref.rendered.active_area;
    }
    // The queue is protected by the same lock as the layers. Until the producer
    // commits it, a full render needs both to reconstruct the displayed plot.
    if (p.has_drawing_queue()) {
        opt_rect<double> ignored;
        p.draw_queue(dc, *m_canvas, affine_matrix(area), ref.rendered, ignored);
    }
    ref.painted_end = p.pending_draws().end;
    ref.dirty = false;
}

void window_surface::slot_refresh_request(unsigned index)
{
    if (!m_window->send_request(window_request::update, index)) {
        debug_log(1, "window_surface, update request failed");
    }
}

std::optional<uint64_t> window_surface::animation_slot_id(unsigned index) const
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    if (index < m_plots.size() && m_plots[index].plot_ptr) {
        return m_plots[index].id;
    }
    return std::nullopt;
}

void window_surface::post_animation_frame(unsigned index, uint64_t slot_id, sg_drawable_list frame)
{
    std::lock_guard<std::mutex> lock(m_animation_mutex);
    const bool needs_wake = m_animation_frames.empty();
    m_animation_frames.insert_or_assign(index, animation_frame{slot_id, std::move(frame)});
    if (needs_wake && !m_window->post_animation_refresh()) {
        m_animation_frames.clear();
    }
}

void window_surface::refresh_animation_frames()
{
    decltype(m_animation_frames) frames;
    {
        std::lock_guard<std::mutex> lock(m_animation_mutex);
        frames.swap(m_animation_frames);
    }
    for (auto& [index, frame] : frames) {
        {
            std::lock_guard<std::mutex> lock(m_slots_mutex);
            if (index >= m_plots.size() || m_plots[index].id != frame.slot_id) {
                continue;
            }
            auto& plot = *m_plots[index].plot_ptr;
            plot::drawing_context context(plot);
            plot.replace_current_layer(std::move(frame.drawing));
        }
        slot_refresh(index);
    }
}

void window_surface::update_window_area()
{
    if (m_canvas) {
        m_window->update_region(m_img, {0, 0, int(m_img.width()), int(m_img.height())});
    }
}

void window_surface::slot_refresh(unsigned index)
{
    agg::rect_i pixels;
    {
        std::lock_guard<std::mutex> lock(m_slots_mutex);
        if (!m_canvas || index >= m_plots.size() || !m_plots[index].plot_ptr) {
            return;
        }
        auto& ref = m_plots[index];
        auto& p = *ref.plot_ptr;
        plot::drawing_context dc(p);
        auto area = slot_area(index);
        const auto pending = p.pending_draws();
        // Only a queue starting at the painted cursor can be added whole.
        // A cursor inside the queue would replay pixels; one before it missed
        // drawables that have already been committed to the layers.
        const bool needs_draw = ref.painted_end != pending.end;
        if (ref.dirty || p.need_redraw() ||
            ref.rendered.content_generation != p.content_generation() ||
            ref.rendered.layout_generation != p.layout_generation() ||
            (needs_draw && ref.painted_end != pending.begin)) {
            render_slot(dc, ref, area);
        } else {
            if (!needs_draw) {
                return;
            }
            opt_rect<double> damage;
            // A failed paint can leave partial pixels. Retry with a full redraw.
            ref.dirty = true;
            m_canvas->reset_clipping();
            p.draw_queue(dc, *m_canvas, affine_matrix(area), ref.rendered, damage);
            ref.painted_end = pending.end;
            ref.dirty = false;
            if (!damage.is_defined()) {
                return;
            }
            const auto& r = damage.rect();
            constexpr int pad = 4;
            agg::rect_d padded(std::floor(r.x1) - pad, std::floor(r.y1) - pad,
                               std::ceil(r.x2) + pad, std::ceil(r.y2) + pad);
            if (!padded.clip({double(area.x1), double(area.y1), double(area.x2), double(area.y2)})) {
                return;
            }
            area = {int(padded.x1), int(padded.y1), int(padded.x2), int(padded.y2)};
        }
        pixels = m_canvas->hidpi_scaled_rect(area);
    }
    m_window->update_region(m_img, pixels);
}

bool window_surface::write_png(const char* file, unsigned width, unsigned height, double ratio) const
{
    return write_image(file, width, height, ratio, image_format::png, 90);
}

bool window_surface::write_jpeg(const char* file, unsigned width, unsigned height,
                                double ratio, int quality) const
{
    return write_image(file, width, height, ratio, image_format::jpeg, quality);
}

bool window_surface::write_bmp(const char* file, unsigned width, unsigned height, double ratio) const
{
    return write_image(file, width, height, ratio, image_format::bmp, 90);
}

bool window_surface::write_image(const char* file, unsigned width, unsigned height, double ratio,
                                 image_format format, int quality) const
{
    const double pw = std::round(width * ratio);
    const double ph = std::round(height * ratio);
    if (!file || !*file || width > INT_MAX || height > INT_MAX ||
        !(pw >= 1 && pw <= INT_MAX && ph >= 1 && ph <= INT_MAX) ||
        (format == image_format::jpeg && (quality < 1 || quality > 100))) {
        return false;
    }

    const std::size_t row_bytes = std::size_t(pw) * image::pixel_size;
    const std::size_t rows = std::size_t(ph);
    if (format == image_format::png && row_bytes + 1 > std::size_t(INT_MAX) / rows) {
        return false;
    }
    if (format == image_format::bmp) {
        const std::size_t bmp_row_bytes = (row_bytes + 3) & ~std::size_t(3);
        if (bmp_row_bytes > (std::size_t(INT_MAX) - 54) / rows) return false;
    }

    window_surface output(nullptr);
    if (!output.resize(width, height, int(pw), int(ph))) return false;
    output.m_canvas->clear(colors::white());
    {
        std::lock_guard<std::mutex> lock(m_slots_mutex);
        output.m_navigation_enabled = m_navigation_enabled;
        for (unsigned i = 0; i < m_plots.size(); ++i) {
            const auto& source = m_plots[i];
            if (!source.plot_ptr) continue;
            // Recompute layout at the requested size, retaining only the data view.
            plot_ref slot;
            slot.plot_ptr = source.plot_ptr;
            slot.view = source.view;
            plot::drawing_context dc(*slot.plot_ptr);
            output.render_slot(dc, slot, m_part.rect(i, width, height));
        }
    }

    // AGG's negative stride places the top RGB row at the allocation start.
    const int image_width = int(output.m_img.width());
    const int image_height = int(output.m_img.height());
    const void* pixels = output.m_img.buf();
    const auto stride = output.m_img.stride_abs();
    switch (format) {
    case image_format::png:
        return stbi_write_png(file, image_width, image_height, image::pixel_size,
                              pixels, stride) != 0;
    case image_format::jpeg:
        return stbi_write_jpg_strided(file, image_width, image_height, image::pixel_size,
                                      pixels, stride, quality) != 0;
    case image_format::bmp:
        return stbi_write_bmp_strided(file, image_width, image_height, image::pixel_size,
                                      pixels, stride) != 0;
    }
    return false;
}

void window_surface::render()
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    if (!m_canvas) {
        return;
    }
    for (auto& ref : m_plots) {
        ref.dirty = true;
    }
    m_canvas->clear(colors::white());
    for (unsigned i = 0; i < m_plots.size(); ++i) {
        auto& ref = m_plots[i];
        if (ref.plot_ptr) {
            plot::drawing_context dc(*ref.plot_ptr);
            render_slot(dc, ref, slot_area(i));
        }
    }
}

void window_surface::enable_navigation(bool enabled)
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    m_navigation_enabled = enabled;
    for (auto& ref : m_plots) {
        ref.dirty = true;
        if (!enabled) {
            ref.view.reset();
            ref.fixed_area.reset();
        }
    }
}

std::optional<navigation_slot> window_surface::navigation_hit(double x, double y) const
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    for (const auto& ref : m_plots) {
        const auto& area = ref.rendered.active_area;
        if (ref.plot_ptr && plot_layout::is_area_defined(area) &&
            rect_of_slot_matrix<double>(area).hit_test(x, y)) {
            return navigation_slot{ref.id, ref.rendered, ref.view};
        }
    }
    return std::nullopt;
}

bool window_surface::has_navigation_slot(uint64_t id) const
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    return std::any_of(m_plots.begin(), m_plots.end(), [id](const plot_ref& ref) {
        return ref.plot_ptr && ref.id == id;
    });
}

uint64_t window_surface::attachment_generation() const
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    return m_attachment_generation;
}

bool window_surface::set_navigation_view(uint64_t id, const std::optional<agg::rect_d>& view)
{
    std::lock_guard<std::mutex> lock(m_slots_mutex);
    for (auto& ref : m_plots) {
        if (ref.plot_ptr && ref.id == id && !same_view(ref.view, view)) {
            if (view && !plot::valid_view(*view, ref.rendered.scales)) {
                return false;
            }
            if (!view) {
                ref.fixed_area.reset();
            } else if (!ref.fixed_area && plot_layout::is_area_defined(ref.rendered.active_area)) {
                ref.fixed_area = ref.rendered.active_area;
            }
            ref.view = view;
            ref.dirty = true;
            return true;
        }
    }
    return false;
}

bool window_surface::redraw_navigation()
{
    std::vector<agg::rect_i> updates;
    {
        std::lock_guard<std::mutex> lock(m_slots_mutex);
        if (!m_canvas) {
            return false;
        }
        for (unsigned i = 0; i < m_plots.size(); ++i) {
            auto& ref = m_plots[i];
            if (ref.plot_ptr && ref.dirty) {
                plot::drawing_context dc(*ref.plot_ptr);
                const auto area = slot_area(i);
                render_slot(dc, ref, area);
                updates.push_back(m_canvas->hidpi_scaled_rect(area));
            }
        }
    }
    for (const auto& pixels : updates) {
        m_window->update_region(m_img, pixels);
    }
    return !updates.empty();
}

} // namespace graphics
