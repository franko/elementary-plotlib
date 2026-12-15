// This developer sample uses private headers to exercise the internal batch API.
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

#include "elem/elem.h"
#include "canvas_path.h"
#include "colors.h"
#include "elem_plot.h"
#include "elem_window.h"
#include "sg_group.h"
#include "text.h"
#include "window_platform_sdl.h"

// SDL's Windows headers redefine main; ELEM_GUI_LOOP supplies our entry point.
#undef main

namespace {

const agg::rgba8 blue(35, 100, 190), purple(175, 45, 145);
const agg::rgba8 ink(60, 45, 20), paper(255, 242, 180);

elem_path* line(double x1, double y1, double x2, double y2)
{
    auto path = std::make_unique<elem_path>();
    path->move_to(x1, y1);
    path->line_to(x2, y2);
    return path.release();
}

sg_drawable_list make_batch()
{
    sg_drawable_list drawing;
    auto wave = std::make_unique<elem_path>();
    for (int i = 0; i <= 140; ++i) {
        const double x = -4.0 + i * 0.1;
        const double y = std::sin(x);
        if (i == 0) wave->move_to(x, y);
        else wave->line_to(x, y);
    }
    drawing.add(std::make_unique<sg_element>(wave.release(), blue, 3.0f,
                                              colors::zero(), graphics::property::stroke));

    // Both the box and its text are in logical screen units. The anchor is in
    // data coordinates, and the annotation must not enlarge the data limits.
    sg_group label;
    auto box = std::make_unique<elem_path>();
    box->move_to(-12, -10); box->line_to(112, -10);
    box->line_to(112, 16); box->line_to(-12, 16); box->close_polygon();
    label.add(box.release(), ink, 1.0f, paper,
              graphics::property::fill | graphics::property::stroke);
    auto text = std::make_unique<graphics::text>("screen-sized label", 12);
    text->set_point(-6, -2);
    label.add(text.release(), colors::zero(), 0, ink, graphics::property::fill);
    drawing.add(std::make_unique<sg_annotation>(std::move(label), 3.0, std::sin(3.0)));
    return drawing;
}

void queue_pending(elem_plot& plot)
{
    // Intentionally leave a purple path pending before the batch is appended.
    graphics::plot::drawing_context lock(plot);
    plot.add(line(1, 0.5, 5, 0.5), purple, 3.0f, colors::zero(), graphics::property::stroke);
}

void add_separately(elem_plot& plot, sg_drawable_list drawing)
{
    for (auto& item : drawing) {
        {
            graphics::plot::drawing_context lock(plot);
            plot.add(std::move(item));
        }
        // This is the ordinary single-add update/commit sequence.
        plot.update_windows();
        elem_plot_commit_pending_draw(&plot);
    }
}

void print_bounds(const char* name, elem_plot& plot)
{
    agg::rect_d bounds;
    {
        graphics::plot::drawing_context lock(plot);
        plot.get_bounding_rect(bounds);
    }
    std::cout << name << " data bounds: [" << bounds.x1 << ", " << bounds.y1
              << "] to [" << bounds.x2 << ", " << bounds.y2 << "]\n";
}

void setup_plot(elem_plot* plot, const char* title)
{
    elem_plot_set_title(plot, title);
    elem_plot_set_grid(plot, true);
    elem_plot_add(plot, line(0, -1, 6, 1), 0x828282ff, 2.0f, elem_color_none, elem_stroke);
    elem_plot_push_layer(plot); // The gray baseline remains when the top layer is cleared.
}

} // namespace

ELEM_USER_MAIN() {
    elem::InitializeFonts();
    const unsigned flags = elem_plot_show_units | elem_plot_auto_limits;
    elem_plot* batch = elem_plot_new(flags);
    elem_plot* separate = elem_plot_new(flags);
    setup_plot(batch, "Batch append");
    setup_plot(separate, "Separate additions");

    elem_window* window = elem_window_new_with_layout("h..");
    elem_window_attach(window, batch, "1");
    elem_window_attach(window, separate, "2");
    elem_window_start(window, 1100, 550, elem_window_resize | elem_window_navigation);
    auto* native_window = static_cast<elem_window_sdl*>(window);

    std::cout << "Batch append manual check (commands are entered in this terminal):\n"
              << "  a: append a pending purple line, then a blue wave and yellow annotation\n"
              << "  c: clear the top layer on both plots\n"
              << "  q: close and quit\n"
              << "Compare the left and right plots after each command. Resize or zoom to\n"
              << "check that the annotation stays screen-sized; use Home before clearing\n"
              << "to compare automatic limits. If you close the window, press Enter here.\n";

    bool added = false;
    std::string command;
    while (native_window->is_running() && std::cout << "> " &&
           std::getline(std::cin, command) && native_window->is_running()) {
        if (command == "q") break;
        if (command == "a" && !added) {
            queue_pending(*batch);
            queue_pending(*separate);
            graphics::plot::draw_range before;
            {
                graphics::plot::drawing_context lock(*batch);
                before = batch->pending_draws();
            }
            batch->append_drawables_and_update({}); // Must not commit the pending purple line.
            bool preserved;
            {
                graphics::plot::drawing_context lock(*batch);
                const auto after = batch->pending_draws();
                preserved = before.begin == after.begin && before.end == after.end;
            }
            std::cout << (preserved ? "Empty batch preserved the pending queue.\n" :
                                      "ERROR: empty batch changed the queue.\n");
            batch->append_drawables_and_update(make_batch());
            add_separately(*separate, make_batch());
            added = true;
            std::cout << "Both plots should show gray, purple, blue, then the yellow label on top.\n";
            print_bounds("Batch", *batch);
            print_bounds("Separate", *separate);
        } else if (command == "c") {
            elem_plot_clear_layer(batch);
            elem_plot_clear_layer(separate);
            added = false;
            std::cout << "Only the gray baseline should remain; automatic limits should shrink.\n";
            print_bounds("Batch", *batch);
            print_bounds("Separate", *separate);
        } else {
            std::cout << (added ? "Use c to clear before adding again.\n" : "Use a, c, or q.\n");
        }
    }
    if (native_window->is_running()) window->close();
    elem_window_wait(window);
    elem_plot_free(batch);
    elem_plot_free(separate);
    elem_window_free(window);
    return 0;
}

ELEM_GUI_LOOP()
