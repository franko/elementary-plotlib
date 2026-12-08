// public declarations header.
#include "elem/elem_cpp.h"
#include "elem/elem_c.h"

#include <algorithm>
#include <stdexcept>

// the following are private headers.
#include "elem_plot.h"
#include "elem_group.h"
#include "elem_window.h"
#include "global_elem_window_factory.h"
#include "plot.h"
#include "plot_agent.h"
#include "status_notifier.h"
#include "window_platform_sdl.h"

namespace elem {

void Plot::Show(unsigned width, unsigned height, unsigned flags) {
    plot_impl_->show(width, height, flags);
}

void Plot::Wait() {
    plot_impl_->wait_show_window();
}

Window::Window() : window_impl_(global_elem_window_factory->create()) {
}

Window::Window(const char *layout) : window_impl_{global_elem_window_factory->create_with_layout(layout)} {
}

Window::Window(elem_window *window_impl_) : window_impl_(window_impl_) {
}

Window::~Window() {
    window_impl_->release();
}

void Window::SetLayout(const char *fmt) {
    window_impl_->set_layout(fmt);
}

int Window::Attach(Plot& plot, const char* slot_str) {
    return elem_window_attach(window_impl_, plot.plot_impl_, slot_str);
}

void Window::SlotRefresh(unsigned index) {
    window_impl_->slot_refresh(index);
}

void Window::Start(unsigned width, unsigned height, unsigned flags) {
    window_impl_->start(width, height, flags);
}

void Window::Wait() {
    window_impl_->wait();
}

void Window::Close() {
    window_impl_->close();
}

elem_group* Window::TakeAnimationGroup(Group& group) {
    return std::exchange(group.group_impl_, nullptr);
}

void RunAnimation(Window& window, unsigned slot, AnimationOptions options,
                  std::function<FrameAction(const AnimationFrame&, Group&)> update) {
    using Clock = std::chrono::steady_clock;
    using Seconds = std::chrono::duration<double>;

    if (!(options.fps > 0 && options.fps <= 1.0 / Seconds(Clock::duration{1}).count()) ||
        !std::isfinite(1.0 / options.fps) || !update) {
        throw std::invalid_argument("animation requires a supported positive fps and a callback");
    }

    auto* native_window = dynamic_cast<elem_window_sdl*>(window.window_impl_);
    if (!native_window) {
        throw std::invalid_argument("animation requires an SDL window");
    }
    auto& surface = *native_window->get_window_surface();
    const auto slot_id = surface.animation_slot_id(slot);
    if (!slot_id) {
        throw std::invalid_argument("animation requires an attached plot in the selected slot");
    }

    const auto cancelled = [&] { return options.cancel && options.cancel->load(); };
    const auto epoch = Clock::now();
    std::uint64_t index = 0;
    std::uint64_t skipped = 0;
    while (native_window->is_running() && !cancelled()) {
        Group group;
        const auto action = update({index, Seconds(index / options.fps), skipped}, group);
        if (action == FrameAction::Stop || cancelled() || !native_window->is_running()) {
            return;
        }
        if (action == FrameAction::Present) {
            sg_drawable_list drawing;
            if (std::unique_ptr<elem_group> root{Window::TakeAnimationGroup(group)}) {
                drawing.add(std::move(root));
            }
            surface.post_animation_frame(slot, *slot_id, std::move(drawing));
        }

        const auto next = index + 1;
        const Seconds next_time(next / options.fps);
        // Bound individual waits for very low rates. A cancel flag is polled;
        // window close wakes the wait directly regardless of the frame rate.
        const Seconds max_wait = options.cancel ? Seconds(std::chrono::milliseconds(20))
                                                : Seconds(std::chrono::hours(1));
        auto now = Clock::now();
        auto elapsed = Seconds(now - epoch);
        while (elapsed < next_time && !cancelled()) {
            const auto wait = std::chrono::ceil<Clock::duration>(std::min(next_time - elapsed, max_wait));
            if (native_window->wait_until_closed(now + wait)) {
                return;
            }
            now = Clock::now();
            elapsed = Seconds(now - epoch);
        }
        index = std::max(next, static_cast<std::uint64_t>(elapsed.count() * options.fps));
        skipped = index - next;
    }
}

static void run_user_main(int (*user_main)(), status_notifier<task_status> *initialization) {
    initialization->wait_for_status(kTaskComplete);
    // FIXME: verify if the initialization was successful.
    delete initialization;
    if (elem_window_sdl::initialization_success()) {
        user_main();
        elem_window_sdl::send_quit_event();
    }
    // main_task->set(kTaskComplete);
}

int InitializeAndRun(int (*user_main)()) {
    auto initialization = new status_notifier<task_status>();
    std::thread user_thread(run_user_main, user_main, initialization);
    int status = elem_window_sdl::run_event_loop(initialization);
    user_thread.join();
    return status;
}
}
