#include "canvas_path.h"
#include "canvas_svg.h"
#include "colors.h"
#include "rendering_buffer_utils.h"
#include "window_navigation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using graphics::navigation_command;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

bool near(double actual, double expected)
{
    return std::abs(actual - expected) < 1e-8;
}

struct recording_window : graphics::display_window {
    std::vector<agg::rect_i> updated;
    const graphics::image* image = nullptr;
    bool send_request(graphics::window_request, int) override { return false; }
    void update_region(const graphics::image& source, const agg::rect_i& r) override {
        image = &source;
        updated.push_back(r);
    }
};

void add_line(elem_plot& plot, double limit)
{
    auto line = std::make_unique<elem_path>();
    line->move_to(0, 0);
    line->line_to(limit, limit);
    graphics::plot::drawing_context lock(plot);
    plot.add(line.release(), colors::black(), 1, colors::zero(), graphics::property::stroke);
}

void commit(elem_plot& plot)
{
    graphics::plot::drawing_context lock(plot);
    plot.commit_pending_draw();
}

void add_square(elem_plot& plot, double x, double y)
{
    constexpr double radius = 0.08;
    auto square = std::make_unique<elem_path>();
    square->move_to(x - radius, y - radius);
    square->line_to(x + radius, y - radius);
    square->line_to(x + radius, y + radius);
    square->line_to(x - radius, y + radius);
    square->close_polygon();
    graphics::plot::drawing_context lock(plot);
    plot.add(square.release(), colors::zero(), 0, agg::rgba8(0, 0, 0, 128),
             graphics::property::fill);
}

void check_queue_progress()
{
    elem_plot plot(0);
    plot.set_limits({0, 0, 1, 1});
    recording_window window;
    graphics::window_surface surface("h..");
    graphics::window_navigation navigation(surface);
    surface.attach_window(&window);
    surface.attach(&plot, "1");
    surface.attach(&plot, "2");
    navigation.enable(true);
    require(surface.resize(640, 240, 640, 240), "could not create queue test buffer");
    surface.render();
    surface.update_window_area();

    const auto pixel = [&](int slot_center, double x, double y) {
        const auto slot = surface.navigation_hit(slot_center, 120);
        require(slot && window.image, "missing rendered slot or image");
        slot->rendered.data_to_screen.transform(&x, &y);
        return window.image->row_ptr(int(y))[int(x) * graphics::image::pixel_size];
    };
    const auto check_against_full_render = [&] {
        const auto* image = window.image;
        const auto* first = image->buf();
        const auto bytes = image->height() * image->stride_abs();
        const std::vector<unsigned char> previous(first, first + bytes);
        surface.render();
        require(std::equal(previous.begin(), previous.end(), image->buf()),
                "slot refresh differed from a clean full render");
    };

    add_square(plot, 0.5, 0.5);
    auto updates = window.updated.size();
    navigation.execute(navigation_command::box_zoom);
    require(navigation.press(34, 26), "box zoom did not start in the first slot");
    navigation.motion(286, 214);
    require(navigation.box() && !navigation.redraw() && window.updated.size() == updates &&
            pixel(160, 0.5, 0.5) == 255, "dragging the box painted pending geometry");
    navigation.release(286, 214);
    require(!navigation.box() && navigation.redraw() && window.updated.size() == updates + 1,
            "releasing the box did not rebuild exactly one slot");
    const auto first = pixel(160, 0.5, 0.5);
    require(first < 255 && pixel(480, 0.5, 0.5) == 255,
            "navigation did not isolate painting to the zoomed slot");
    updates = window.updated.size();
    surface.slot_refresh(0);
    require(window.updated.size() == updates, "unchanged queue triggered an upload");

    add_square(plot, 0.25, 0.25);
    surface.slot_refresh(0);
    require(pixel(160, 0.5, 0.5) == first && pixel(160, 0.25, 0.25) < 255 &&
            pixel(480, 0.25, 0.25) == 255, "appending replayed pixels or changed another slot");
    surface.slot_refresh(1);
    require(pixel(480, 0.5, 0.5) < 255 && pixel(480, 0.25, 0.25) < 255,
            "the second slot did not paint its own pending queue");
    check_against_full_render();

    commit(plot);
    updates = window.updated.size();
    surface.slot_refresh(0);
    surface.slot_refresh(1);
    require(window.updated.size() == updates, "committing painted content triggered an upload");

    add_square(plot, 0.75, 0.75);
    surface.slot_refresh(0);
    require(window.updated.size() == updates + 1 &&
            window.updated.back().x2 - window.updated.back().x1 < 320 &&
            pixel(160, 0.75, 0.75) < 255, "a new batch did not use incremental painting");
    commit(plot);
    surface.slot_refresh(1);
    require(pixel(480, 0.75, 0.75) < 255, "the second slot missed a committed batch");
    check_against_full_render();

    add_square(plot, 0.75, 0.25);
    navigation.wheel(160, 120, 1);
    require(navigation.redraw() && pixel(160, 0.75, 0.25) < 255,
            "navigation did not paint the square to be discarded");
    const auto view_before_discard = surface.navigation_hit(160, 120)->view;
    require(view_before_discard.has_value(), "navigation did not leave a zoomed view");
    {
        graphics::plot::drawing_context lock(plot);
        plot.clear_drawing_queue();
    }
    surface.slot_refresh(0);
    const auto view_after_discard = surface.navigation_hit(160, 120)->view;
    require(pixel(160, 0.75, 0.25) == 255 && view_after_discard &&
            near(view_after_discard->x1, view_before_discard->x1) &&
            near(view_after_discard->y1, view_before_discard->y1) &&
            near(view_after_discard->x2, view_before_discard->x2) &&
            near(view_after_discard->y2, view_before_discard->y2),
            "discarding the queue left stale pixels or reset the view");
    check_against_full_render();
}

std::string export_plot(elem_plot& plot)
{
    std::FILE* file = std::tmpfile();
    require(file != nullptr, "could not open a temporary file");
    canvas_svg svg(file, 400);
    svg.write_header(640, 400);
    {
        graphics::plot::drawing_context lock(plot);
        plot.draw(lock, svg, agg::trans_affine_scaling(640, 400), nullptr);
    }
    svg.write_end();
    std::rewind(file);
    std::string result;
    char buffer[1024];
    while (const auto count = std::fread(buffer, 1, sizeof(buffer), file)) {
        result.append(buffer, count);
    }
    std::fclose(file);
    return result;
}

void check_deep_zoom()
{
    graphics::plot plot(0);
    auto line = std::make_unique<elem_path>();
    line->move_to(0, 0);
    line->line_to(10, 10);
    plot.add(line.release(), colors::black(), 1, colors::zero(), graphics::property::outline);
    plot.commit_pending_draw();
    graphics::image image(200, 200);
    canvas target(image, colors::white());
    target.clear(colors::white());
    const agg::rect_d bounds{1e-8, 1e-8, 2e-8, 2e-8};
    plot_render_info info;
    graphics::plot::drawing_context lock(plot);
    plot.draw(lock, target, agg::rect_i(0, 0, 200, 200), &info, {&bounds});

    double x = 1.5e-8, y = 1.5e-8;
    info.data_to_screen.transform(&x, &y);
    bool line_visible = false;
    for (int row = int(y) - 2; row <= int(y) + 2; ++row) {
        line_visible |= image.row_ptr(row)[int(x) * graphics::pixel_size] < 128;
    }
    require(line_visible && image.row_ptr(0)[0] == 255,
            "deep zoom did not clip the outline before rasterizing it");
}

void check_log_navigation()
{
    elem_plot plot(0);
    require(plot.set_axis_logarithmic(graphics::x_axis, true) && plot.set_limits({1, 0, 100, 10}),
            "could not configure a semilog view");
    recording_window window;
    graphics::window_surface surface(".");
    graphics::window_navigation navigation(surface);
    surface.attach_window(&window);
    surface.attach(&plot, "");
    navigation.enable(true);
    require(surface.resize(600, 400, 600, 400), "could not create log navigation buffer");
    surface.render();
    const auto slot = surface.navigation_hit(300, 200);
    require(bool(slot), "could not hit the log plot");
    const auto& area = slot->rendered.active_area;
    const double x = area.tx + area.sx / 2, y = area.ty + area.sy / 2;
    const auto initial = navigation.coordinates(x, y);
    require(initial && near(initial->x, 10) && near(initial->y, 5),
            "log cursor coordinates were not reported in data units");

    navigation.wheel(x, y, 1);
    require(navigation.redraw(), "wheel did not zoom the log view");
    const auto zoom = surface.navigation_hit(x, y)->rendered.visible_bounds;
    require(zoom.x1 > 1 && zoom.x2 < 100 && near(zoom.x1 * zoom.x2, 100),
            "log zoom did not preserve the geometric midpoint");

    navigation.execute(navigation_command::pan);
    require(navigation.press(x, y), "could not start a pan in the log view");
    navigation.release(x + area.sx / 4, y);
    require(navigation.redraw(), "pan did not move the log view");
    const auto moved = surface.navigation_hit(x, y)->rendered.visible_bounds;
    require(moved.x1 < zoom.x1 && near(moved.x1 / zoom.x1, moved.x2 / zoom.x2),
            "log pan did not multiply both limits by the same factor");
}

void check_partial_region_copy()
{
    constexpr int width = 8, height = 4;
    const int pixel_size = graphics::image::pixel_size;
    graphics::image source(width, height);
    for (int y = 0; y < height; ++y) {
        auto* row = source.row_ptr(y);
        for (int x = 0; x < width * pixel_size; ++x) {
            row[x] = static_cast<unsigned char>(y * width * pixel_size + x);
        }
    }

    const agg::rect_i source_region(4, 1, 8, 3);
    rendering_buffer_ro source_view;
    rendering_buffer_get_const_view(source_view, source, source_region, pixel_size);

    const int region_width = source_region.x2 - source_region.x1;
    const int region_height = source_region.y2 - source_region.y1;
    const int pitch = width * pixel_size;
    std::vector<unsigned char> target(pitch * region_height, 0xA5);
    rendering_buffer target_view(target.data(), region_width, region_height, -pitch);
    agg::rect_i target_region(0, 0, region_width, region_height);
    rendering_buffer_put_region(target_view, source_view, target_region, pixel_size);

    for (int y = 0; y < region_height; ++y) {
        const auto* expected = source_view.row_ptr(y);
        const auto* actual = target_view.row_ptr(y);
        for (int x = 0; x < region_width * pixel_size; ++x) {
            require(actual[x] == expected[x], "partial texture copy changed pixel data");
        }
        for (int x = region_width * pixel_size; x < pitch; ++x) {
            require(actual[x] == 0xA5, "partial texture copy overwrote row padding");
        }
    }
}

} // namespace

int main()
{
    elem_plot plot(graphics::plot::show_units | graphics::plot::auto_limits);
    plot.set_axis_labels_angle(graphics::y_axis, 0.4);
    add_line(plot, 10);
    recording_window window, other_window;
    graphics::window_surface surface("h.."), other_surface(".");
    surface.attach_window(&window);
    other_surface.attach_window(&other_window);
    require(surface.attach(&plot, "1") == 0 && surface.attach(&plot, "2") == 1,
            "could not attach the same plot to both slots");
    other_surface.attach(&plot, "");
    graphics::window_navigation navigation(surface);
    navigation.enable(true);
    require(surface.resize(640, 400, 800, 500) && other_surface.resize(320, 400, 320, 400),
            "could not create window buffers");
    surface.render();
    other_surface.render();
    commit(plot);

    const auto original_svg = export_plot(plot);
    const auto left = surface.navigation_hit(180, 200);
    const auto right = surface.navigation_hit(500, 200);
    const auto other = other_surface.navigation_hit(180, 200);
    require(left && right && other && near(left->rendered.visible_bounds.x2, 10),
            "initial render did not resolve queued autoscale bounds for every attachment");
    const auto area = left->rendered.active_area;
    const double x = area.tx + area.sx * 0.3;
    const double y = area.ty + area.sy * 0.7;
    const auto anchor = navigation.coordinates(x, y);
    require(anchor && near(anchor->x, 3) && near(anchor->y, 7),
            "pointer position did not map to the data coordinates");
    require(!navigation.coordinates(0, 0), "margin was mistaken for a data area");

    navigation.wheel(x, y, 0.5);
    navigation.wheel(x, y, 0.5);
    require(navigation.redraw() && window.updated.size() == 1 &&
            window.updated.back().x2 == 400 && window.updated.back().y2 == 500,
            "wheel zoom did not redraw exactly the HiDPI target slot");
    const auto zoomed = surface.navigation_hit(x, y);
    const auto zoom_anchor = navigation.coordinates(x, y);
    require(zoomed && zoomed->view && near(zoomed->view->x2 - zoomed->view->x1, 10 / 1.2) &&
            zoom_anchor && near(zoom_anchor->x, anchor->x) && near(zoom_anchor->y, anchor->y),
            "wheel zoom failed to keep the data under the pointer stationary");
    require(!surface.navigation_hit(500, 200)->view && !other_surface.navigation_hit(180, 200)->view &&
            original_svg == export_plot(plot), "navigation changed another attachment or SVG export");

    navigation.execute(navigation_command::back);
    navigation.redraw();
    require(!surface.navigation_hit(x, y)->view && !navigation.available(navigation_command::back) &&
            navigation.available(navigation_command::forward), "wheel burst was not one history step");
    navigation.execute(navigation_command::forward);
    navigation.redraw();

    navigation.execute(navigation_command::pan);
    require(navigation.press(x, y), "pan did not start inside the data area");
    navigation.motion(490, y + 22);
    navigation.redraw();
    const auto panned = surface.navigation_hit(x, y);
    require(panned && panned->view && panned->view->x1 < zoomed->view->x1 &&
            !surface.navigation_hit(500, 200)->view, "pan lost its original target across slots");
    navigation.cancel();
    navigation.redraw();
    require(near(surface.navigation_hit(x, y)->view->x1, zoomed->view->x1),
            "cancel did not restore the panned view");

    navigation.execute(navigation_command::home);
    navigation.redraw();
    navigation.execute(navigation_command::box_zoom);
    const double rx = right->rendered.active_area.tx + 80;
    require(navigation.press(rx, 250), "box zoom did not start");
    navigation.release(rx - 1, 249);
    require(!navigation.available(navigation_command::back), "small box created an entry");
    require(navigation.press(rx, 250), "second box zoom did not start");
    navigation.motion(200, 125);
    const auto box = navigation.box();
    require(box && near(box->x1, right->rendered.active_area.tx), "box was not clamped to its slot");
    navigation.release(200, 125);
    navigation.redraw();
    require(!navigation.available(navigation_command::forward) &&
            surface.navigation_hit(rx, 220)->view && !surface.navigation_hit(x, y)->view,
            "box zoom did not branch history or isolate the second slot");

    // Simulate an application updating two slots before committing its queue.
    add_line(plot, 20);
    surface.slot_refresh(0);
    surface.slot_refresh(1);
    other_surface.slot_refresh(0);
    commit(plot);
    require(surface.navigation_hit(rx, 220)->view &&
            near(surface.navigation_hit(x, y)->rendered.visible_bounds.x2, 20) &&
            near(other_surface.navigation_hit(180, 200)->rendered.visible_bounds.x2, 20),
            "data refresh changed an active view or left an unzoomed attachment stale");
    navigation.execute(navigation_command::home);
    navigation.redraw();
    require(near(surface.navigation_hit(rx, 220)->rendered.visible_bounds.x2, 20),
            "Home did not restore live autoscaling");
    navigation.execute(navigation_command::forward);
    navigation.redraw();
    const auto before_resize = surface.navigation_hit(rx, 220)->view;
    require(surface.resize(650, 400, 1300, 800), "resize failed");
    surface.render();
    const auto after_resize = surface.navigation_hit(rx, 220);
    require(after_resize && after_resize->view &&
            near(after_resize->view->y1, before_resize->y1), "resize lost the view");

    add_line(plot, 12);
    navigation.wheel(x, y, 1);
    require(navigation.redraw(), "queued element was not included in navigation redraw");
    const auto updates_before_refresh = window.updated.size();
    surface.slot_refresh(0);
    require(window.updated.size() == updates_before_refresh,
            "application refresh composited the same pending queue a second time");
    surface.slot_refresh(1);
    other_surface.slot_refresh(0);
    commit(plot);
    navigation.execute(navigation_command::back);
    navigation.redraw();

    elem_plot replacement(0);
    surface.attach(&replacement, "2");
    surface.slot_refresh(1);
    require(!navigation.available(navigation_command::back) &&
            !surface.navigation_hit(rx, 220)->view, "replacement inherited stale navigation");

    require(!graphics::plot::valid_view({0, 0, 0, 1}) &&
            !graphics::plot::valid_view({1e15, 0, 1e15 + 1, 1}) &&
            !graphics::plot::valid_view({0, 0, INFINITY, 1}),
            "unsafe ranges were accepted for rendering");
    check_deep_zoom();
    check_log_navigation();
    check_partial_region_copy();
    check_queue_progress();
}
