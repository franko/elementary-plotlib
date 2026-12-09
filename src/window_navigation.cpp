#include "window_navigation.h"

#include <algorithm>
#include <cmath>

namespace graphics {

namespace {

bool usable(const plot_render_info& info)
{
    const auto& m = info.data_to_screen;
    return plot::valid_view(info.visible_bounds, info.scales) && m.sx > 0 && m.sy > 0 &&
           std::isfinite(m.sx) && std::isfinite(m.sy) &&
           std::isfinite(m.tx) && std::isfinite(m.ty);
}

agg::point_d data_point(const plot_render_info& info, double x, double y)
{
    const auto& m = info.data_to_screen;
    return info.scales.inverse({(x - m.tx) / m.sx, (y - m.ty) / m.sy});
}

bool same_view(const agg::rect_d& a, const agg::rect_d& b)
{
    return a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2;
}

}

void window_navigation::enable(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    cancel();
    m_enabled = enabled;
    m_mode.reset();
    m_history.clear();
    m_cursor = 0;
    m_surface.enable_navigation(enabled);
}

void window_navigation::prune_history()
{
    const auto generation = m_surface.attachment_generation();
    if (generation == m_attachment_generation) {
        return;
    }
    m_attachment_generation = generation;
    // A replacement gets a new identity even when it occupies the same slot.
    size_t kept = 0, cursor = 0;
    for (size_t i = 0; i < m_history.size(); ++i) {
        if (m_surface.has_navigation_slot(m_history[i].slot)) {
            m_history[kept++] = m_history[i];
            if (i < m_cursor) {
                ++cursor;
            }
        }
    }
    m_history.resize(kept);
    m_cursor = cursor;
}

bool window_navigation::available(navigation_command command)
{
    if (!m_enabled) {
        return false;
    }
    prune_history();
    switch (command) {
    case navigation_command::home:
    case navigation_command::back:
        return m_cursor != 0;
    case navigation_command::forward:
        return m_cursor < m_history.size();
    default:
        return true;
    }
}

bool window_navigation::active(navigation_command command) const
{
    return m_enabled && m_mode == command;
}

void window_navigation::execute(navigation_command command)
{
    if (!available(command)) {
        return;
    }
    cancel();
    switch (command) {
    case navigation_command::home:
    case navigation_command::back:
        do {
            const auto& entry = m_history[--m_cursor];
            m_surface.set_navigation_view(entry.slot, entry.before);
        } while (command == navigation_command::home && m_cursor != 0);
        break;
    case navigation_command::forward: {
        const auto& entry = m_history[m_cursor++];
        m_surface.set_navigation_view(entry.slot, entry.after);
        break;
    }
    case navigation_command::pan:
    case navigation_command::box_zoom:
        if (m_mode == command) {
            m_mode.reset();
        } else {
            m_mode = command;
        }
        break;
    }
}

void window_navigation::record(change entry)
{
    m_history.resize(m_cursor);
    m_history.push_back(entry);
    ++m_cursor;
}

bool window_navigation::press(double x, double y)
{
    if (!m_enabled || !m_mode || m_drag) {
        return false;
    }
    m_wheel_slot = 0;
    auto slot = m_surface.navigation_hit(x, y);
    if (!slot || !usable(slot->rendered)) {
        return false;
    }
    m_drag = drag{*slot, {x, y}, {x, y}, slot->view};
    return true;
}

void window_navigation::motion(double x, double y)
{
    if (!m_drag) {
        return;
    }
    auto& d = *m_drag;
    d.end = {x, y};
    if (m_mode != navigation_command::pan) {
        return;
    }
    d.moved |= std::abs(x - d.start.x) >= 2 || std::abs(y - d.start.y) >= 2;
    if (!d.moved) {
        return;
    }
    const auto& info = d.slot.rendered;
    const auto& initial = info.axis_bounds;
    const double dx = (x - d.start.x) / info.data_to_screen.sx;
    const double dy = (y - d.start.y) / info.data_to_screen.sy;
    const auto moved = info.scales.inverse_bounds({initial.x1 - dx, initial.y1 - dy,
                                                   initial.x2 - dx, initial.y2 - dy});
    if (plot::valid_view(moved, info.scales)) {
        const view next = dx == 0 && dy == 0 ? d.slot.view : view(moved);
        if (m_surface.set_navigation_view(d.slot.id, next)) {
            d.current = next;
        }
    }
}

std::optional<agg::rect_d> window_navigation::box() const
{
    if (!m_drag || m_mode != navigation_command::box_zoom ||
        !m_surface.has_navigation_slot(m_drag->slot.id)) {
        return std::nullopt;
    }
    const auto& d = *m_drag;
    auto area = rect_of_slot_matrix<double>(d.slot.rendered.active_area);
    const double x = std::clamp(d.end.x, area.x1, area.x2);
    const double y = std::clamp(d.end.y, area.y1, area.y2);
    return agg::rect_d(std::min(d.start.x, x), std::min(d.start.y, y),
                       std::max(d.start.x, x), std::max(d.start.y, y));
}

void window_navigation::release(double x, double y)
{
    if (!m_drag) {
        return;
    }
    motion(x, y);
    const auto d = *m_drag;
    const auto selection = box();
    m_drag.reset();
    if (selection) {
        if (selection->x2 - selection->x1 < 4 || selection->y2 - selection->y1 < 4) {
            return;
        }
        const auto lower = data_point(d.slot.rendered, selection->x1, selection->y1);
        const auto upper = data_point(d.slot.rendered, selection->x2, selection->y2);
        const agg::rect_d target(lower.x, lower.y, upper.x, upper.y);
        if (plot::valid_view(target, d.slot.rendered.scales) && !same_view(target, d.slot.rendered.visible_bounds) &&
            m_surface.set_navigation_view(d.slot.id, target)) {
            record({d.slot.id, d.slot.view, target});
        }
    } else if (m_mode == navigation_command::pan &&
               m_surface.has_navigation_slot(d.slot.id) &&
               (d.slot.view.has_value() != d.current.has_value() ||
                (d.current && !same_view(*d.current, *d.slot.view)))) {
        record({d.slot.id, d.slot.view, d.current});
    }
}

void window_navigation::cancel()
{
    m_wheel_slot = 0;
    if (m_drag) {
        m_surface.set_navigation_view(m_drag->slot.id, m_drag->slot.view);
        m_drag.reset();
    }
}

void window_navigation::wheel(double x, double y, double steps)
{
    if (!m_enabled || m_drag || !std::isfinite(steps) || steps == 0) {
        return;
    }
    auto slot = m_surface.navigation_hit(x, y);
    if (!slot || !usable(slot->rendered)) {
        m_wheel_slot = 0;
        return;
    }
    const auto& area = slot->rendered.active_area;
    const auto mapping = slot->rendered.scales;
    const auto bounds = slot->view ? mapping.forward_bounds(*slot->view) : slot->rendered.axis_bounds;
    // A previous wheel event may still be waiting for the next frame.
    // Use the pointer fraction of the displayed area with the latest bounds.
    const double ax = bounds.x1 + (x - area.tx) / area.sx * (bounds.x2 - bounds.x1);
    const double ay = bounds.y1 + (y - area.ty) / area.sy * (bounds.y2 - bounds.y1);
    const double scale = std::pow(1.2, -std::clamp(steps, -8.0, 8.0));
    const auto target = mapping.inverse_bounds({ax + scale * (bounds.x1 - ax), ay + scale * (bounds.y1 - ay),
                                                ax + scale * (bounds.x2 - ax), ay + scale * (bounds.y2 - ay)});
    if (!plot::valid_view(target, mapping) || !m_surface.set_navigation_view(slot->id, target)) {
        return;
    }
    const auto now = clock::now();
    if (m_wheel_slot == slot->id && m_cursor != 0 && m_cursor == m_history.size() &&
        m_history.back().slot == slot->id && now - m_last_wheel < std::chrono::milliseconds(250)) {
        m_history.back().after = target;
    } else {
        record({slot->id, slot->view, target});
    }
    m_wheel_slot = slot->id;
    m_last_wheel = now;
}

std::optional<agg::point_d> window_navigation::coordinates(double x, double y) const
{
    const auto slot = m_surface.navigation_hit(x, y);
    if (slot && usable(slot->rendered)) {
        const auto p = data_point(slot->rendered, x, y);
        if (slot->rendered.scales.accepts(p.x, p.y)) {
            return p;
        }
    }
    return std::nullopt;
}

} // namespace graphics
