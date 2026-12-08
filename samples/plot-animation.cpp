#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#include <thread>

#include "elem/elem.h"

using namespace elem;
using namespace std::chrono_literals;

namespace {

constexpr double pi = 3.14159265358979323846;

Point orbit(double time) {
    return {1.35 * std::sin(2.0 * time), 0.87 * std::sin(3.0 * time + pi / 4.0)};
}

Path trace(double start, double end, int segments) {
    Path path;
    const auto first = orbit(start);
    path.MoveTo(first.x, first.y);
    for (int step = 1; step <= segments; ++step) {
        const auto point = orbit(start + (end - start) * step / segments);
        path.LineTo(point.x, point.y);
    }
    return path;
}

} // namespace

ELEM_USER_MAIN() {
    const bool simulate_load = std::getenv("ELEM_ANIMATION_SLOW") != nullptr;
    Plot plot(Plot::Options{Plot::ClipRegion});
    plot.SetTitle("Lissajous orbit | 3:2 frequency ratio");
    plot.SetLimits(-1.65f, -1.16f, 1.65f, 1.10f);

    Group background;
    const auto grid = color::RGB(231, 237, 244);
    for (int column = -6; column <= 6; ++column) {
        const double x = column * 0.25;
        background.AddStroke(Path{{x, -1.0}, {x, 1.0}}, grid, 1);
    }
    for (int row = -4; row <= 4; ++row) {
        const double y = row * 0.25;
        background.AddStroke(Path{{-1.5, y}, {1.5, y}}, grid, 1);
    }
    background.AddStroke(trace(0, 2 * pi, 360), color::RGB(193, 207, 225), 2);
    plot.AddGroup(std::move(background));
    plot.PushLayer();

    Window window;
    const int slot = window.Attach(plot, "");
    if (slot < 0) {
        return 1;
    }
    window.Start(880, 610, WindowResize);

    std::uint64_t total_skipped = 0;
    std::uint64_t last_stall = 0;
    RunAnimation(window, slot, {60.0}, [&](const AnimationFrame& frame, Group& drawing) {
        // Stall the producer once per two seconds to demonstrate missed deadlines.
        if (const auto interval = frame.index / 120; simulate_load && interval > last_stall) {
            last_stall = interval;
            std::this_thread::sleep_for(140ms);
        }

        constexpr int trail_sections = 12;
        constexpr double trail_duration = 0.64;
        const double time = frame.time.count();
        for (int section = 0; section < trail_sections; ++section) {
            const double start = time - trail_duration * (trail_sections - section) / trail_sections;
            drawing.AddStroke(trace(start, start + trail_duration / trail_sections, 12),
                              color::RGBA(3, 122, 172, 28 + section * 19), 2.0 + section * 0.3);
        }

        const auto head = orbit(time);
        Markers marker(11, MarkerSymbol(0));
        marker.MoveTo(head.x, head.y);
        drawing.Add(std::move(marker), color::White, 1.5, color::RGB(236, 92, 46));

        total_skipped += frame.skipped;
        const std::string label = std::string(simulate_load ? "Simulated load" : "60 FPS target")
            + "   |   Frame " + std::to_string(frame.index)
            + "   |   Skipped " + std::to_string(total_skipped);
        Text status(label.c_str(), 13);
        status.SetPosition(-1.5, -1.10);
        drawing.Add(std::move(status), color::None, 0, color::RGB(53, 69, 92), property::Fill);
        return FrameAction::Present;
    });
    return 0;
}

ELEM_GUI_LOOP()
