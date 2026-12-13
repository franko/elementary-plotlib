#include "elem/elem.h"
#include <png.h>
#include <cstdio>
#include <vector>

int main() {
    using namespace elem;
    InitializeFonts();
    Plot plot;
    plot.SetLimits(0, 0, 1, 1);
    Polygon triangle{{0.1, 0.6}, {0.9, 0.6}, {0.5, 0.95}};
    plot.Add(triangle, color::Red, 1, color::Red);
    Window window;
    window.Attach(plot, "");
    const char* path = "test-export.png";
    if (plot.WritePng(path, 0, 200) || window.WritePng(path, 300, 200, -1)) return 1;
    for (bool standalone : {true, false}) {
        if (!(standalone ? plot.WritePng(path, 300, 200, 2)
                         : window.WritePng(path, 300, 200))) return 2;
        png_image image{};
        image.version = PNG_IMAGE_VERSION;
        if (!png_image_begin_read_from_file(&image, path)) return 3;
        if (image.width != (standalone ? 600 : 300) ||
            image.height != (standalone ? 400 : 200)) return 4;
        image.format = PNG_FORMAT_RGB;
        std::vector<unsigned char> rgb(PNG_IMAGE_SIZE(image));
        if (!png_image_finish_read(&image, nullptr, rgb.data(), 0, nullptr)) return 5;
        std::remove(path);
        unsigned red = 0;
        for (size_t i = 0; i < rgb.size(); i += 3) {
            if (rgb[i] == 180 && rgb[i+1] == 0 && rgb[i+2] == 0) {
                if (i >= rgb.size() / 2) return 6;
                ++red;
            }
        }
        if (!red) return 7;
    }
}
