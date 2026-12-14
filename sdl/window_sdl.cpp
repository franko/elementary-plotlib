#ifdef WIN32
  #include <windows.h>
#endif
#include <stdint.h>

#include "render_config.h"
#include "sdl/window_sdl.h"

#include "complete_notify.h"
#include "fatal.h"

struct window_create_message {
    enum { success = 0, window_error };

    const char *caption;
    unsigned width;
    unsigned height;
    unsigned flags;
    int return_code;

    window_sdl *this_window;
    window_close_callback *callback;
};

bool window_sdl::g_sdl_initialized = false;
Uint32 window_sdl::g_user_event_type = -1;
int window_sdl::g_sdl_init_status = -1;
bool window_sdl::g_event_loop_entered = false;
SDL_threadID window_sdl::g_event_thread_id = 0;
std::mutex window_sdl::g_register_mutex;
agg::pod_bvector<window_entry> window_sdl::g_window_entries;

window_sdl::window_sdl(graphics::window_surface& window_surface):
    m_window(nullptr), m_renderer(nullptr), m_texture(nullptr),
    m_window_surface(window_surface), m_navigation(window_surface)
{
}

static Uint32 config_sdl_pixel_format() {
    switch (graphics::pixel_format) {
        case agg::pix_format_bgr24:
            return SDL_PIXELFORMAT_BGR24;
        case agg::pix_format_rgb24:
            return SDL_PIXELFORMAT_RGB24;
        case agg::pix_format_bgra32:
            return SDL_PIXELFORMAT_BGRA32;
        case agg::pix_format_rgba32:
            return SDL_PIXELFORMAT_RGBA32;
        default:
            /* */;
    }
    return SDL_PIXELFORMAT_UNKNOWN;
}

void window_sdl::process_window_event(SDL_Event *event) {
    switch (event->window.event) {
    case SDL_WINDOWEVENT_SHOWN:
        resize_window();
        set_status(graphics::window_running);
        break;
    case SDL_WINDOWEVENT_RESIZED:
    case SDL_WINDOWEVENT_SIZE_CHANGED:
#if SDL_VERSION_ATLEAST(2, 0, 18)
    case SDL_WINDOWEVENT_DISPLAY_CHANGED:
#endif
        resize_window();
        break;
    case SDL_WINDOWEVENT_EXPOSED:
        m_window_surface.update_window_area();
        break;
    case SDL_WINDOWEVENT_LEAVE:
        if (!m_navigation.dragging()) {
            m_pointer.reset();
            request_navigation_frame();
        }
        break;
    case SDL_WINDOWEVENT_FOCUS_LOST:
        cancel_navigation();
        m_pointer.reset();
        request_navigation_frame(true);
        break;
    case SDL_WINDOWEVENT_CLOSE:
        cancel_navigation();
        destroy_textures();
        SDL_DestroyRenderer(m_renderer);
        SDL_DestroyWindow(m_window);
        set_status(graphics::window_closed);
        // The unregister function below does delete the window but
        // we are in a window's method so the function must be called
        // only before returning.
        unregister_window();
        break;
    default:
        break;
    }
}

int SDLCALL window_sdl::live_resize_event_watch(void *, SDL_Event *event) {
#if defined(__APPLE__) || defined(_WIN32) || defined(WIN32)
    // AppKit and Win32 run live resizing in nested/modal event loops. SDL
    // emits expose events from those loops, so handle them here rather than
    // waiting for the outer SDL_WaitEvent loop to resume.
    if (SDL_ThreadID() != g_event_thread_id || event->type != SDL_WINDOWEVENT) {
        return 1;
    }
    if (event->window.event == SDL_WINDOWEVENT_EXPOSED) {
        if (auto *window = select_on_window_id(event->window.windowID)) {
            window->resize_window();
        }
    }
#else
    (void) event;
#endif
    return 1;
}

void window_sdl::destroy_textures() {
    if (m_texture) {
        SDL_DestroyTexture(m_texture);
        m_texture = nullptr;
    }
    if (m_toolbar_texture) {
        SDL_DestroyTexture(m_toolbar_texture);
        m_toolbar_texture = nullptr;
    }
}

void window_sdl::resize_window() {
    int w, h, pw, ph;
    SDL_GetWindowSize(m_window, &w, &h);
    if (SDL_GetRendererOutputSize(m_renderer, &pw, &ph) != 0 ||
        w <= 0 || h <= 0 || pw <= 0 || ph <= 0 ||
        (m_texture && w == m_width && h == m_height &&
         pw == m_pixel_width && ph == m_pixel_height)) {
        return;
    }
    cancel_navigation();
    destroy_textures();
    m_width = w;
    m_height = h;
    m_pixel_width = pw;
    m_pixel_height = ph;
    m_toolbar_height = m_navigation.enabled() ? std::min(h - 1, w < 555 ? 54 : 34) : 0;
    m_toolbar_pixels = std::min(ph - 1, int(std::lround(double(ph) * m_toolbar_height / h)));
    const int plot_pixels = ph - m_toolbar_pixels;
    m_texture = SDL_CreateTexture(m_renderer, config_sdl_pixel_format(),
                                  SDL_TEXTUREACCESS_STREAMING, pw, plot_pixels);
    if (m_toolbar_pixels) {
        m_toolbar_texture = SDL_CreateTexture(m_renderer, config_sdl_pixel_format(),
                                              SDL_TEXTUREACCESS_STREAMING, pw, m_toolbar_pixels);
    }
    if (m_texture && m_window_surface.resize(w, h - m_toolbar_height, pw, plot_pixels)) {
        m_window_surface.render();
        m_window_surface.update_window_area();
    } else {
        destroy_textures();
    }
}

void window_sdl::process_update_event() {
    if (!m_update_notify.completed()) {
        m_window_surface.slot_refresh(m_update_notify.message());
        m_update_notify.notify();
    }
}

window_sdl *window_sdl::select_on_window_id(Uint32 window_id) {
    g_register_mutex.lock();
    for (unsigned i = 0; i < g_window_entries.size(); i++) {
        window_entry& we = g_window_entries[i];
        if (we.window && we.window_id == window_id) {
            g_register_mutex.unlock();
            return we.window;
        }
    }
    g_register_mutex.unlock();
    return nullptr;
}

int window_sdl::initialize_sdl() {
#ifdef WIN32
    HINSTANCE lib = LoadLibrary("user32.dll");
    int (*SetProcessDPIAware)() = (int (*)()) GetProcAddress(lib, "SetProcessDPIAware");
    SetProcessDPIAware();
#endif
    g_sdl_init_status = SDL_Init(SDL_INIT_VIDEO);
    if (g_sdl_init_status) {
        fprintf(stderr, "error starting graphical system: %s\n", SDL_GetError());
        return g_sdl_init_status;
    }
    g_user_event_type = SDL_RegisterEvents(1);
    if (g_user_event_type == ((Uint32)-1)) {
        return (-1);
    }
    g_event_thread_id = SDL_ThreadID();
#if defined(__APPLE__) || defined(_WIN32) || defined(WIN32)
    SDL_AddEventWatch(live_resize_event_watch, nullptr);
#endif
    g_sdl_initialized = true;
    return 0;
}

void window_sdl::event_loop(status_notifier<task_status> *initialization) {
    g_event_loop_entered = true;
    if (initialize_sdl()) {
        initialization->set(kTaskComplete);
        return;
    }
    initialization->set(kTaskComplete);
    SDL_Event event;
    // The event loop terminates when the user's function is done, just like a
    // plain main() function returning ends a program. A quit request is not a
    // termination condition by itself, it is treated below by closing the
    // windows so that the user's function can reach its end.
    bool user_thread_done = false;
    while (!user_thread_done) {
        const int timeout = flush_navigation_frames();
        int event_status = timeout < 0 ? SDL_WaitEvent(&event) : SDL_WaitEventTimeout(&event, timeout);
        if (event_status == 0) {
            if (timeout < 0) {
                break;
            }
            continue;
        }
        switch (event.type) {
        case SDL_QUIT:
            close_all_windows();
            break;
        case SDL_WINDOWEVENT:
            {
                window_sdl *window = select_on_window_id(event.window.windowID);
                if (window) {
                    window->process_window_event(&event);
                }
                break;
            }
        case SDL_MOUSEMOTION:
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
        case SDL_MOUSEWHEEL:
        case SDL_KEYDOWN: {
            Uint32 window_id;
            if (event.type == SDL_MOUSEMOTION) {
                window_id = event.motion.windowID;
            } else if (event.type == SDL_MOUSEWHEEL) {
                window_id = event.wheel.windowID;
            } else if (event.type == SDL_KEYDOWN) {
                window_id = event.key.windowID;
            } else {
                window_id = event.button.windowID;
            }
            if (auto* window = select_on_window_id(window_id)) {
                window->process_navigation_event(event);
            }
            break;
        }
        default:
            if (event.type == window_sdl::g_user_event_type) {
                if (event.user.code == kUpdateRegion) {
                    window_sdl *window = select_on_window_id((intptr_t) event.user.data1);
                    if (window) {
                        window->process_update_event();
                    }
                } else if (event.user.code == kAnimationRefresh) {
                    if (auto* window = select_on_window_id(event.user.windowID)) {
                        window->m_window_surface.refresh_animation_frames();
                    }
                } else if (event.user.code == kCreateWindow) {
                    complete_notify<window_create_message> *create = (complete_notify<window_create_message> *) event.user.data1;
                    window_create_message& message = create->message();
                    // Keep the native window hidden until its first complete frame
                    // has been rendered. Otherwise the desktop can show the empty
                    // window before the SHOWN event drives the initial resize/render.
                    Uint32 window_flags = SDL_WINDOW_HIDDEN | SDL_WINDOW_ALLOW_HIGHDPI |
                                          (message.flags & graphics::window_resize ? SDL_WINDOW_RESIZABLE : 0);
#if __APPLE__
                    window_flags |= SDL_WINDOW_METAL;
#else
                    window_flags |= SDL_WINDOW_OPENGL;
#endif
                    // Note hor HiDPI on macOS we are requesting here for a window of a given size,
                    // in points. Later when we will treat the window's shown and resize event
                    // we will retrieve a larger buffer by a HiDPI multiple.
                    SDL_Window *window = SDL_CreateWindow(message.caption, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, message.width, message.height, window_flags);
                    if (!window) {
                        message.return_code = window_create_message::window_error;
                        create->notify();
                        break;
                    }
                    message.this_window->m_navigation.enable(message.flags & graphics::window_navigation_flag);
                    message.this_window->setup_sdl_window(window);
                    message.this_window->register_window(window, message.callback);
                    message.return_code = window_create_message::success;
                    message.this_window->resize_window();
                    SDL_ShowWindow(window);
                    // On macOS the plotting window will not be raised if we don't
                    // explicitly call the SDL_RaiseWindow function.
                    SDL_RaiseWindow(window);
                    create->notify();
                } else if (event.user.code == kQuitEventLoop) {
                    user_thread_done = true;
                }
            }
        }
    }
}

void window_sdl::setup_sdl_window(SDL_Window *window) {
    m_window = window;
    m_window_id = SDL_GetWindowID(window);
    m_renderer = SDL_CreateRenderer(m_window, -1, 0);
    if (!m_renderer) {
        fatal_exception("could not create SDL renderer");
    }
}

void window_sdl::register_window(SDL_Window *window, window_close_callback *close_callback) {
    g_register_mutex.lock();
    g_window_entries.add(window_entry{this, SDL_GetWindowID(window), close_callback});
    g_register_mutex.unlock();
}

void window_sdl::compact_window_register() {
    const unsigned we_size = g_window_entries.size();
    unsigned iw = 0;
    for (unsigned ir = 0; ir < we_size; ir++) {
        if (g_window_entries[ir].window) {
            if (iw < ir) {
                g_window_entries[iw] = g_window_entries[ir];
            }
            iw++;
        }
    }
    g_window_entries.free_tail(iw);
}

void window_sdl::unregister_window() {
    int empty_windows_number = 0;
    g_register_mutex.lock();
    for (unsigned i = 0; i < g_window_entries.size(); i++) {
        window_entry& we = g_window_entries[i];
        if (we.window == this) {
            we.window = nullptr;
            we.window_id = -1;
            we.close_callback->execute();
            delete we.close_callback;
            we.close_callback = nullptr;
            break;
        }
        if (!we.window) {
            empty_windows_number++;
        }
    }
    if (empty_windows_number >= 8) {
        compact_window_register();
    }
    g_register_mutex.unlock();
}

/* Request the closing of every window currently registered. Used to treat a
   quit request: closing the windows releases the user's thread if it is waiting
   on one of them so that the user's function can run to its end.
   Must be called from the event loop's thread. Windows are destroyed only in
   that same thread so an entry with a non-null window always has a live SDL
   window, and holding the register's mutex here is safe because
   send_close_window_event only looks at the window's own status. */
void window_sdl::close_all_windows() {
    g_register_mutex.lock();
    for (unsigned i = 0; i < g_window_entries.size(); i++) {
        window_entry& we = g_window_entries[i];
        if (we.window) {
            we.window->send_close_window_event();
        }
    }
    g_register_mutex.unlock();
}

void window_sdl::start(unsigned width, unsigned height, unsigned flags, window_close_callback *callback) {
    if (!g_sdl_initialized) {
#if __APPLE__
        // On macOS the Cocoa event loop belongs to the process's main thread.
        // SDL_Init(SDL_INIT_VIDEO) sets up the NSApplication instance and AppKit
        // raises an exception when that happens on any other thread. It follows
        // that the event loop can only have been started from main() by
        // InitializeAndRun and, if it wasn't, we cannot start it here: the main
        // thread is already busy running the user's code. Report the mistake
        // instead of crashing later inside Cocoa with an obscure message.
        if (!g_event_loop_entered) {
            fatal_exception(
                "error: the graphical event loop is not running.\n"
                "On macOS the main function is reserved for the GUI event loop: declare the\n"
                "program's entry point with ELEM_USER_MAIN() instead of main() and add the\n"
                "ELEM_GUI_LOOP() macro at the end of the file.");
        }
        fprintf(stderr, "error: unable to open window, cannot initialize SDL2.\n");
        fflush(stderr);
        return;
#else
        status_notifier<task_status> initialization;
        std::thread events_thread(window_sdl::event_loop, &initialization);
        events_thread.detach();
        initialization.wait_for_status(kTaskComplete);
        if (!g_sdl_initialized) {
            fprintf(stderr, "error: unable to open window, cannot initialize SDL2.\n");
            fflush(stderr);
            return;
        }
#endif
    }
    set_status(graphics::window_starting);
    if (sdl_thread_create_window("Graphics Window", width, height, flags, callback)) {
        wait_for_status(graphics::window_running);
    }
}

void window_sdl::update_region(const graphics::image& src_img, const agg::rect_i& r) {
    if (!m_texture || r.x2 <= r.x1 || r.y2 <= r.y1) {
        return;
    }
    SDL_Rect rect;
    rect.x = r.x1;
    rect.y = src_img.height() - r.y2;
    rect.w = r.x2 - r.x1;
    rect.h = r.y2 - r.y1;
    rendering_buffer_ro src_view;
    rendering_buffer_get_const_view(src_view, src_img, r, graphics::image::pixel_size);

    Uint8 *pixels;
    int pitch;
    if (SDL_LockTexture(m_texture, &rect, (void **) &pixels, &pitch) != 0) {
        return;
    }
    rendering_buffer dst(pixels, r.x2 - r.x1, r.y2 - r.y1, -pitch);
    // The SDL pitch can span the whole texture row, beyond this locked region.
    agg::rect_i region(0, 0, rect.w, rect.h);
    rendering_buffer_put_region(dst, src_view, region, graphics::image::pixel_size);
    SDL_UnlockTexture(m_texture);
    if (!m_defer_present) {
        present();
    }
}

/* When querying about the status of the window in the method below and
   in send_close_window_event we should use a mutex to ensure that the state of
   the window doesn't change between the query and the SDL_PushEvent.
   If this case the mutex should be appropriately locked/unlocked in the event loop.
   We do not use the mutex for staty simple and because SDL_PushEvent is
   thread safe and we consider pushing an event for a window not yet started or
   closed as a benign error. */
bool window_sdl::send_update_region_event() {
    SDL_Event event;
    SDL_zero(event);
    event.type = window_sdl::g_user_event_type;
    event.user.code = kUpdateRegion;
    event.user.data1 = (void *) (intptr_t) SDL_GetWindowID(m_window);
    if (status() == graphics::window_running) {
        return (SDL_PushEvent(&event) >= 0);
    }
    return false;
}

bool window_sdl::post_animation_refresh() {
    if (status() != graphics::window_running) {
        return false;
    }
    SDL_Event event{};
    event.type = g_user_event_type;
    event.user.code = kAnimationRefresh;
    event.user.windowID = m_window_id;
    return SDL_PushEvent(&event) == 1;
}

bool window_sdl::sdl_thread_create_window(const char *caption,
    unsigned width, unsigned height, unsigned flags, window_close_callback *callback)
{
    // This function post an event to the main SDL thread requesting
    // a window creation. We attach some data to the event
    // with the instance address (this), the "create" object to notify about
    // the window's creation and the "close callback".
    complete_notify<window_create_message> create;
    create.start(window_create_message{caption, width, height, flags, window_create_message::success, this, callback});

    SDL_Event event;
    SDL_zero(event);
    event.type = window_sdl::g_user_event_type;
    event.user.code = kCreateWindow;
    event.user.data1 = (void *) &create;

    if (SDL_PushEvent(&event) >= 0) {
        create.wait();
    }
    if (create.message().return_code == window_create_message::window_error) {
        fprintf(stderr, "fatal error: cannot create SDL window\n");
        return false;
    }
    return true;
}

bool window_sdl::send_close_window_event() {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_CLOSE;
    event.window.windowID = SDL_GetWindowID(m_window);
    auto current_status = status();
    if (current_status == graphics::window_running || current_status == graphics::window_starting) {
        return (SDL_PushEvent(&event) >= 0);
    }
    return false;
}

void window_sdl::send_quit_event() {
    SDL_Event event;
    SDL_zero(event);
    event.type = window_sdl::g_user_event_type;
    event.user.code = kQuitEventLoop;
    SDL_PushEvent(&event);
}

bool window_sdl::initialization_success() {
    return (g_sdl_init_status == 0);
}

bool window_sdl::send_request(graphics::window_request request_type, int index) {
    switch (request_type) {
    case graphics::window_request::update:
        m_update_notify.start(index);
        if (send_update_region_event()) {
            // Wait for the notification but only if the message was actually sent.
            m_update_notify.wait();
            return true;
        }
        break;
    case graphics::window_request::close:
        if (send_close_window_event()) {
            wait_for_status(graphics::window_closed);
            return true;
        }
    }
    return false;
}
