#pragma once

#include <chrono>

#include "window_surface.h"

namespace graphics {

enum class navigation_command { home, back, forward, pan, box_zoom };

// Coordinates here are logical plot-surface coordinates (positive y is up).
class window_navigation {
public:
    explicit window_navigation(window_surface& surface) : m_surface(surface) {}

    void enable(bool enabled);
    bool enabled() const { return m_enabled; }
    bool available(navigation_command command);
    bool active(navigation_command command) const;
    void execute(navigation_command command);

    bool press(double x, double y);
    void motion(double x, double y);
    void release(double x, double y);
    bool dragging() const { return m_drag.has_value(); }
    void cancel();
    void wheel(double x, double y, double steps);
    std::optional<agg::rect_d> box() const;
    std::optional<agg::point_d> coordinates(double x, double y) const;
    bool redraw() { return m_surface.redraw_navigation(); }

private:
    using view = std::optional<agg::rect_d>;
    using clock = std::chrono::steady_clock;

    struct change {
        uint64_t slot;
        view before, after;
    };

    struct drag {
        navigation_slot slot;
        agg::point_d start, end;
        view current;
        bool moved = false;
    };

    void prune_history();
    void record(change entry);

    window_surface& m_surface;
    bool m_enabled = false;
    std::optional<navigation_command> m_mode;
    std::optional<drag> m_drag;
    std::vector<change> m_history;
    size_t m_cursor = 0;
    uint64_t m_attachment_generation = 0;
    uint64_t m_wheel_slot = 0;
    clock::time_point m_last_wheel;
};

} // namespace graphics
