#pragma once

#include "elem_plot.h"
#include "elem_window.h"
#include "status_notifier.h"
#include "window_close_callback.h"
#include "window_flags.h"
#include "window_surface.h"
#include "debug_priv.h"

class elem_window_close_callback : public window_close_callback {
public:
    elem_window_close_callback(elem_window& window): m_window(window) { }
    void execute() override {
        m_window.release();
    }
private:
    elem_window& m_window;
};

template <typename Window>
class window_gen : public elem_window {
public:
    template <typename... Args>
    window_gen(Args&&... args): m_surface(nullptr), m_window(m_surface, std::forward<Args>(args)...) {
        m_surface.attach_window(&m_window);
    }

    template <typename... Args>
    window_gen(const char *fmt, Args&&... args): m_surface(fmt), m_window(m_surface, std::forward<Args>(args)...) {
        m_surface.attach_window(&m_window);
    }

    void set_layout(const char *fmt) override {
        if (m_window.status() == graphics::window_not_started) {
            m_surface.split(fmt);
        }
    }

    int attach(elem_plot* p, const char* slot_str) override {
        return m_surface.attach(p, slot_str);
    }

    void slot_refresh(unsigned index) override {
        m_surface.slot_refresh_request(index);
    }

    // TODO: currently there is no point returning an int.
    static int run_event_loop(status_notifier<task_status> *initialization) {
        Window::event_loop(initialization);
        return 0;
    }

    static void send_quit_event() {
        Window::send_quit_event();
    }

    static bool initialization_success() {
        return Window::initialization_success();
    }

    void start(unsigned width, unsigned height, unsigned flags) override {
        if (!graphics::fonts_initialized) {
            debug_log(1, "fonts not initialized, performing initialization");
            graphics::initialize_fonts();
        }
        retain();
        auto callback = new elem_window_close_callback{*this};
        m_window.start(width, height, flags, callback);
    }

    void wait() override {
        if (m_window.status() == graphics::window_running) {
            m_window.wait_for_status(graphics::window_closed);
        }
    }

    void close() override {
        m_window.send_request(graphics::window_request::close, 0);
    }

    bool is_running() { return m_window.status() == graphics::window_running; }

    bool wait_until_closed(std::chrono::steady_clock::time_point deadline) {
        return m_window.wait_until_closed(deadline);
    }

    graphics::window_surface *get_window_surface() override {
        return &m_surface;
    }
private:
    graphics::window_surface m_surface;
    Window m_window;
};
