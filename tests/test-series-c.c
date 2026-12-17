#include "elem/elem_c.h"

int exercise_series(elem_plot *p) {
    const double x[] = {0, 1}, y[] = {1, 4};
    const char *names[] = {"A", "B"};
    elem_series_options options = {0};
    options.label = "points";
    options.callouts = names;
    options.callout_count = 2;
    if (!elem_plot_auto_legend(p, elem_plot_right) ||
        elem_plot_add_xy(p, x, y, 2, "o", &options) != elem_series_ok ||
        elem_plot_add_categories(p, names, y, 2, NULL, NULL) != elem_series_ok ||
        elem_plot_add_y(p, y, 2, "--", NULL) != elem_series_ok) return 0;
    elem_legend *snapshot = elem_plot_make_legend(p);
    if (!snapshot) return 0;
    elem_legend_free(snapshot);
    elem_plot_clear_layer(p);
    elem_histogram_options hist = {0};
    hist.bins = 2;
    hist.label = "observations";
    if (elem_plot_add_histogram(p, y, 2, &hist) != elem_series_ok) return 0;
    elem_plot_clear_layer(p);
    if (elem_plot_add_normal_qq(p, y, 2, NULL) != elem_series_ok) return 0;
    elem_normal_qq_options qq = {0};
    qq.hide_reference = true;
    qq.marker = elem_marker_square;
    if (elem_plot_add_normal_qq(p, x, 2, &qq) != elem_series_ok) return 0;
    return 1;
}
