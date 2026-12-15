#include "elem/elem_c.h"
#include <math.h>

/* Compiled as C, with caller-owned mutable labels. */
int exercise_c_ticks(elem_plot *plot)
{
    double positions[] = {2, 5, 8};
    char first[] = "low";
    const char *labels[] = {first, "middle", "high"};
    const char *bad_labels[] = {"bad", NULL, "bad"};
    double valid[] = {2, 5, 8};
    double bad[] = {2, NAN, 8};
    if (!elem_plot_set_axis_ticks(plot, elem_y_axis, positions, 3, labels, 3)) return 0;
    first[0] = 'X';
    positions[0] = 100;
    if (elem_plot_set_axis_ticks(plot, elem_y_axis, positions, 2, labels, 3) ||
        elem_plot_set_axis_ticks(plot, elem_y_axis, bad, 3, labels, 3) ||
        elem_plot_set_axis_ticks(plot, elem_y_axis, valid, 3, bad_labels, 3) ||
        elem_plot_set_axis_ticks(plot, elem_y_axis, NULL, 3, labels, 3) ||
        elem_plot_set_axis_ticks(plot, elem_y_axis, bad, 3, NULL, 3) ||
        elem_plot_set_axis_ticks(plot, 9, bad, 3, labels, 3) ||
        elem_plot_set_axis_ticks(NULL, elem_y_axis, bad, 3, labels, 3) ||
        elem_plot_reset_axis_ticks(plot, 9) || elem_plot_reset_axis_ticks(NULL, elem_x_axis)) return 0;
    return 1;
}
