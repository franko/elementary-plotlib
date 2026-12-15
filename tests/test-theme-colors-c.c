#include "elem/elem_c.h"

/* Compiled as C, to exercise the exported C API. */
int exercise_c_theme_colors(void) {
    elem_plot_theme theme;
    if (!elem_plot_theme_preset(elem_theme_dark, &theme)) return 0;
    if (elem_plot_theme_color(NULL, 0) != elem_color_none) return 0;
    for (size_t i = 0; i < elem_theme_color_count; ++i) {
        elem_color color = elem_plot_theme_color(&theme, i);
        if ((color & 255) != 255 || color != elem_plot_theme_color(&theme, i) ||
            color != elem_plot_theme_color(&theme, i + elem_theme_color_count)) return 0;
    }
    return 1;
}
