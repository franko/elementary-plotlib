#include "render_config.h"

#include <cstdint>
#include <thread>

int main()
{
    graphics::initialize_fonts();
    auto& engine = graphics::font_engine();
    const auto main_engine = reinterpret_cast<std::uintptr_t>(&engine);
    if (engine.num_faces() == 0 || graphics::initialize_fonts() != 0 ||
        main_engine != reinterpret_cast<std::uintptr_t>(&graphics::font_engine()))
        return 1;

    std::uintptr_t worker_engine = 0;
    bool worker_ok = false;
    std::thread worker([&] {
        try {
            graphics::initialize_fonts();
            auto& engine = graphics::font_engine();
            worker_engine = reinterpret_cast<std::uintptr_t>(&engine);
            worker_ok = engine.num_faces() > 0 && graphics::initialize_fonts() == 0 &&
                        worker_engine == reinterpret_cast<std::uintptr_t>(&graphics::font_engine());
        } catch (...) {
            worker_ok = false;
        }
    });
    worker.join();

    return worker_ok && worker_engine != main_engine ? 0 : 1;
}
