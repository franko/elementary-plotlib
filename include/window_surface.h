#pragma once

#include <cstdint>
#include <map>
#include <optional>

#include "display_window.h"
#include "elem_plot.h"
#include "image_buf.h"
#include "window_part.h"

namespace graphics {

struct navigation_slot {
    uint64_t id;
    plot_render_info rendered;
    std::optional<agg::rect_d> view;
};

class window_surface {
public:
    window_surface(const char* split);
    ~window_surface();

    void attach_window(display_window* win) { m_window = win; }
    int attach(elem_plot* p, const char* slot_str);
    void split(const char* split_str);
    bool write_png(const char* file, unsigned width, unsigned height, double ratio) const;
    bool write_jpeg(const char* file, unsigned width, unsigned height, double ratio, int quality) const;
    bool write_bmp(const char* file, unsigned width, unsigned height, double ratio) const;
    void slot_refresh_request(unsigned index);
    std::optional<uint64_t> animation_slot_id(unsigned index) const;
    void post_animation_frame(unsigned index, uint64_t slot_id, sg_drawable_list frame);
    agg::pod_bvector<elem_plot *> linked_plots() const;

    // The following operations run on the window's event thread.
    bool resize(unsigned width, unsigned height, int pixel_width, int pixel_height);
    void render();
    void slot_refresh(unsigned index);
    void refresh_animation_frames();
    void update_window_area();

    void enable_navigation(bool enabled);
    std::optional<navigation_slot> navigation_hit(double x, double y) const;
    bool has_navigation_slot(uint64_t id) const;
    uint64_t attachment_generation() const;
    bool set_navigation_view(uint64_t id, const std::optional<agg::rect_d>& view);
    bool redraw_navigation();

private:
    struct plot_ref {
        elem_plot* plot_ptr = nullptr;
        uint64_t id = 0;
        plot_render_info rendered;
        std::optional<agg::rect_d> view;
        std::optional<agg::trans_affine> fixed_area;
        uint64_t painted_end = 0;
        bool dirty = true;
    };

    agg::rect_i slot_area(unsigned index) const;
    void render_slot(plot::drawing_context& dc, plot_ref& ref, const agg::rect_i& area);

    enum class image_format { png, jpeg, bmp };
    bool write_image(const char* file, unsigned width, unsigned height, double ratio,
                     image_format format, int quality) const;

    image m_img;
    window_part m_part;
    mutable std::mutex m_slots_mutex;
    std::vector<plot_ref> m_plots;
    struct animation_frame {
        uint64_t slot_id;
        sg_drawable_list drawing;
    };
    std::mutex m_animation_mutex;
    std::map<unsigned, animation_frame> m_animation_frames;
    uint64_t m_next_slot_id = 1;
    uint64_t m_attachment_generation = 0;
    bool m_navigation_enabled = false;
    display_window* m_window = nullptr;
    std::unique_ptr<canvas> m_canvas;
    int m_width = 0, m_height = 0;
};

} // namespace graphics
