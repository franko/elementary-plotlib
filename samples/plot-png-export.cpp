#include <cmath>
#include <cstdio>

#include "elem/elem.h"

using namespace elem;

ELEM_USER_MAIN() {
    InitializeFonts();

    constexpr unsigned width = 900;
    constexpr unsigned height = 560;
    constexpr double pixel_ratio = 2.0;
    constexpr const char* output_file = "plot-png-output.png";
    constexpr const char* jpeg_file = "plot-jpeg-output.jpg";
    constexpr const char* bmp_file = "plot-bmp-output.bmp";

    Plot plot;
    plot.SetTitle("Image export preview");
    plot.SetXAxisTitle("Angle (radians)");
    plot.SetYAxisTitle("Amplitude");

    const double xmax = 2 * math::Tau();
    plot.SetLimits(0, -1.2, xmax, 1.2);
    plot.AddStroke(FxLine(0.01, xmax, [](double x) { return std::sin(x); }),
                   color::Blue, 2.5);
    plot.AddStroke(FxLine(0.01, xmax, [](double x) { return 0.6 * std::cos(x); }),
                   color::Red, 2.5);

    Window window;
    if (window.Attach(plot, "") < 0) {
        std::fprintf(stderr, "Could not attach the plot to the window.\n");
        return 1;
    }
    if (!window.WritePng(output_file, width, height, pixel_ratio)) {
        std::fprintf(stderr, "Could not write %s.\n", output_file);
        return 1;
    }
    if (!window.WriteJpeg(jpeg_file, width, height, pixel_ratio, 75)) {
        std::fprintf(stderr, "Could not write %s.\n", jpeg_file);
        return 1;
    }
    if (!window.WriteBmp(bmp_file, width, height, pixel_ratio)) {
        std::fprintf(stderr, "Could not write %s.\n", bmp_file);
        return 1;
    }

    std::printf("Saved %s, %s, and %s at 2x output resolution. Close the plot window to exit.\n",
                output_file, jpeg_file, bmp_file);
    window.Start(width, height, WindowResize);
    window.Wait();
    return 0;
}

ELEM_GUI_LOOP()
