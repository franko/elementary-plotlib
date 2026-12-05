#include <cmath>

#include "elem/elem.h"

using namespace elem;

ELEM_USER_MAIN() {
    Plot plot;
    plot.SetTitle("Damped sine wave");
    plot.SetXAxisTitle("Time");
    plot.SetYAxisTitle("Amplitude");
    plot.AddStroke(FxLine(0.0, 20.0, [](double t) {
        return std::exp(-t / 8.0) * std::sin(2.0 * t);
    }), color::Blue, 1.5);

    // Both slots show the same plot. Pan or zoom one to compare it with the other.
    Window window("h..");
    window.Attach(plot, "1");
    window.Attach(plot, "2");
    window.Start(900, 460, WindowResize | WindowNavigation);
    window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
