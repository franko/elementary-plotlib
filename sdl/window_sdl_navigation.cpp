#include "sdl/window_sdl.h"

#include "sg_path.h"

#include <array>
#include <cstdio>

namespace {

using graphics::navigation_command;
using clock_type = std::chrono::steady_clock;

struct toolbar_button {
    const char* label;
    navigation_command command;
};

constexpr std::array<toolbar_button, 5> buttons{{
    {"Home", navigation_command::home},
    {"Back", navigation_command::back},
    {"Forward", navigation_command::forward},
    {"Pan", navigation_command::pan},
    {"Box zoom", navigation_command::box_zoom}
}};

SDL_Rect button_rect(int index, int width)
{
    const int step = std::clamp((width - 8) / int(buttons.size()), 1, 69);
    return {4 + index * step, 4, std::max(1, step - 3), 26};
}

int hit_button(int x, int y, int width, int toolbar_height)
{
    SDL_Point point{x, y};
    if (y >= toolbar_height) {
        return -1;
    }
    for (int i = 0; i < int(buttons.size()); ++i) {
        const auto rect = button_rect(i, width);
        if (SDL_PointInRect(&point, &rect)) {
            return i;
        }
    }
    return -1;
}

void fill(canvas& canvas, const agg::rect_i& rect, agg::rgba8 color)
{
    sg_path shape;
    auto& path = shape.self();
    path.move_to(rect.x1, rect.y1);
    path.line_to(rect.x2, rect.y1);
    path.line_to(rect.x2, rect.y2);
    path.line_to(rect.x1, rect.y2);
    path.close_polygon();
    canvas.draw(shape, color);
}

} // namespace

void window_sdl::cancel_navigation()
{
    if (m_navigation.dragging()) {
        SDL_CaptureMouse(SDL_FALSE);
    }
    m_navigation.cancel();
    m_pressed_button = -1;
}

void window_sdl::process_navigation_event(const SDL_Event& event)
{
    if (!m_navigation.enabled() || !m_texture) {
        return;
    }

    switch (event.type) {
    case SDL_MOUSEMOTION:
        m_pointer = agg::point_d(event.motion.x, m_height - event.motion.y);
        m_navigation.motion(m_pointer->x, m_pointer->y);
        break;

    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP: {
        if (event.button.button != SDL_BUTTON_LEFT) {
            return;
        }
        const int x = event.button.x, y = event.button.y;
        const int button = hit_button(x, y, m_width, m_toolbar_height);
        m_pointer = agg::point_d(x, m_height - y);
        if (event.type == SDL_MOUSEBUTTONDOWN) {
            m_focused_button = button;
            if (button >= 0) {
                m_pressed_button = button;
            } else {
                if (m_navigation_frame) {
                    // Begin the drag on the frame the user can see.
                    flush_navigation_frame();
                }
                if (m_navigation.press(m_pointer->x, m_pointer->y)) {
                    SDL_CaptureMouse(SDL_TRUE);
                }
            }
        } else {
            if (m_navigation.dragging()) {
                m_navigation.release(m_pointer->x, m_pointer->y);
                SDL_CaptureMouse(SDL_FALSE);
            } else if (button >= 0 && button == m_pressed_button) {
                m_navigation.execute(buttons[button].command);
            }
            m_pressed_button = -1;
            request_navigation_frame(true);
            return;
        }
        break;
    }

    case SDL_MOUSEWHEEL: {
        int x, y;
        double steps = event.wheel.y;
#if SDL_VERSION_ATLEAST(2, 0, 18)
        if (event.wheel.preciseY != 0) {
            steps = event.wheel.preciseY;
        }
#endif
#if SDL_VERSION_ATLEAST(2, 26, 0)
        x = event.wheel.mouseX;
        y = event.wheel.mouseY;
#else
        SDL_GetMouseState(&x, &y);
#endif
        m_pointer = agg::point_d(x, m_height - y);
        if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
            steps = -steps;
        }
        m_navigation.wheel(m_pointer->x, m_pointer->y, steps);
        break;
    }

    case SDL_KEYDOWN: {
        const auto key = event.key.keysym.sym;
        const auto mods = event.key.keysym.mod;
        if (event.key.repeat || (mods & (KMOD_CTRL | KMOD_ALT | KMOD_GUI))) {
            return;
        }
        std::optional<navigation_command> command;
        switch (key) {
        case SDLK_HOME: command = navigation_command::home; break;
        case SDLK_LEFT: command = navigation_command::back; break;
        case SDLK_RIGHT: command = navigation_command::forward; break;
        case SDLK_p: command = navigation_command::pan; break;
        case SDLK_o: command = navigation_command::box_zoom; break;
        case SDLK_ESCAPE:
            cancel_navigation();
            break;
        case SDLK_TAB: {
            const int count = buttons.size();
            const int step = (mods & KMOD_SHIFT) ? -1 : 1;
            m_focused_button = m_focused_button < 0 && step < 0
                ? count - 1 : (m_focused_button + step + count) % count;
            break;
        }
        case SDLK_RETURN:
        case SDLK_SPACE:
            if (m_focused_button >= 0) {
                command = buttons[m_focused_button].command;
            }
            break;
        default:
            return;
        }
        if (command && m_navigation.available(*command)) {
            cancel_navigation();
            m_navigation.execute(*command);
        }
        request_navigation_frame(true);
        return;
    }
    }
    request_navigation_frame();
}

void window_sdl::request_navigation_frame(bool immediate)
{
    if (!m_navigation.enabled() || !m_texture) {
        return;
    }
    if (immediate) {
        flush_navigation_frame();
    } else if (!m_navigation_frame) {
        constexpr auto interval = std::chrono::milliseconds(16);
        m_navigation_frame = m_last_present + interval;
    }
}

int window_sdl::flush_navigation_frames()
{
    std::optional<clock_type::time_point> deadline;
    // The registry is modified only on this event loop.
    for (unsigned i = 0; i < g_window_entries.size(); ++i) {
        auto* window = g_window_entries[i].window;
        if (!window || !window->m_navigation_frame) {
            continue;
        }
        const auto frame = *window->m_navigation_frame;
        if (frame <= clock_type::now()) {
            window->flush_navigation_frame();
        } else if (!deadline || frame < *deadline) {
            deadline = frame;
        }
    }
    if (!deadline) {
        return -1;
    }
    return std::max(0, int(std::chrono::ceil<std::chrono::milliseconds>(
                               *deadline - clock_type::now()).count()));
}

void window_sdl::flush_navigation_frame()
{
    m_navigation_frame.reset();
    m_defer_present = true;
    m_navigation.redraw();
    m_defer_present = false;
    present();
}

void window_sdl::draw_navigation_toolbar()
{
    if (!m_toolbar_texture ||
        !m_toolbar_image.ensure_size(m_pixel_width, m_toolbar_pixels)) {
        return;
    }
    const double sx = double(m_pixel_width) / m_width;
    const double sy = double(m_toolbar_pixels) / m_toolbar_height;
    const agg::rgba8 background(239, 241, 245);
    canvas canvas(m_toolbar_image, sx, sy, background);
    canvas.clear(background);
    auto button_color = [](bool enabled, bool selected, bool focused) {
        if (!enabled) return agg::rgba8(228, 230, 233);
        if (selected) return agg::rgba8(189, 215, 247);
        if (focused) return agg::rgba8(215, 229, 248);
        return agg::rgba8(251, 252, 254);
    };
    for (int i = 0; i < int(buttons.size()); ++i) {
        const auto& button = buttons[i];
        const bool enabled = m_navigation.available(button.command);
        const bool selected = m_navigation.active(button.command) || i == m_pressed_button;
        const bool focused = i == m_focused_button;
        const auto r = button_rect(i, m_width);
        const agg::rect_i box(r.x, m_toolbar_height - r.y - r.h,
                              r.x + r.w, m_toolbar_height - r.y);
        fill(canvas, box, focused ? agg::rgba8(47, 98, 167) : agg::rgba8(166, 175, 188));
        if (r.w > 2) {
            fill(canvas, {box.x1 + 1, box.y1 + 1, box.x2 - 1, box.y2 - 1},
                 button_color(enabled, selected, focused));
            canvas.clip_logical_area({std::min(box.x1 + 1, m_width), std::max(box.y1, 0),
                                      std::min(box.x2 - 1, m_width), std::min(box.y2, m_toolbar_height)});
            graphics::text label(button.label, 12, 0.5, 0.5);
            label.set_point((box.x1 + box.x2) / 2.0, (box.y1 + box.y2) / 2.0);
            canvas.draw(label, enabled ? agg::rgba8(29, 42, 59) : agg::rgba8(109, 115, 124));
            canvas.reset_clipping();
        }
    }
    if (m_pointer) {
        if (const auto point = m_navigation.coordinates(m_pointer->x, m_pointer->y)) {
            char coordinates[80];
            std::snprintf(coordinates, sizeof(coordinates), "x: %.6g   y: %.6g",
                          point->x, point->y);
            graphics::text label(coordinates, 12, 0.0, 0.5);
            const bool second_row = m_width < 555;
            label.set_point(second_row ? 8 : 356, m_toolbar_height - (second_row ? 43 : 17));
            canvas.draw(label, agg::rgba8(29, 42, 59));
        }
    }
    void* buffer;
    int pitch;
    if (SDL_LockTexture(m_toolbar_texture, nullptr, &buffer, &pitch) == 0) {
        agg::rendering_buffer target(static_cast<Uint8*>(buffer), m_pixel_width,
                                     m_toolbar_pixels, -pitch);
        target.copy_from(m_toolbar_image);
        SDL_UnlockTexture(m_toolbar_texture);
        const SDL_Rect toolbar{0, 0, m_pixel_width, m_toolbar_pixels};
        SDL_RenderCopy(m_renderer, m_toolbar_texture, nullptr, &toolbar);
    }
}

void window_sdl::present()
{
    if (!m_texture) {
        return;
    }
    const int plot_pixels = m_pixel_height - m_toolbar_pixels;
    const SDL_Rect plot_area{0, m_toolbar_pixels, m_pixel_width, plot_pixels};
    SDL_RenderCopy(m_renderer, m_texture, nullptr, &plot_area);
    if (m_navigation.enabled()) {
        draw_navigation_toolbar();
        if (const auto box = m_navigation.box()) {
            const double sx = double(m_pixel_width) / m_width;
            const double sy = double(plot_pixels) / (m_height - m_toolbar_height);
            const SDL_Rect outline{int(std::lround(box->x1 * sx)),
                                   m_pixel_height - int(std::lround(box->y2 * sy)),
                                   int(std::lround((box->x2 - box->x1) * sx)),
                                   int(std::lround((box->y2 - box->y1) * sy))};
            SDL_SetRenderDrawColor(m_renderer, 34, 96, 188, 255);
            SDL_RenderDrawRect(m_renderer, &outline);
        }
    }
    SDL_RenderPresent(m_renderer);
    m_last_present = clock_type::now();
}
