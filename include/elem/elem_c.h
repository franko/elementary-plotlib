/*
** Elementary Plot -- a plotting library for C++. https://github.com/franko/elementary-plotlib
**
** Copyright (C) 2018-2019 Francesco Abbate. All rights reserved.
**
** Permission is hereby granted, free of charge, to any person obtaining
** a copy of this software and associated documentation files (the
** "Software"), to deal in the Software without restriction, including
** without limitation the rights to use, copy, modify, merge, publish,
** distribute, sublicense, and/or sell copies of the Software, and to
** permit persons to whom the Software is furnished to do so, subject to
** the following conditions:
**
** The above copyright notice and this permission notice shall be
** included in all copies or substantial portions of the Software.
**
** THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
** EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
** MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
** IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
** CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
** TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
** SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
**
** [ MIT license: http://www.opensource.org/licenses/mit-license.php ]
*/

#ifndef ELEM_PLOT_C_H_
#define ELEM_PLOT_C_H_

#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    elem_window_resize            = 1,
    elem_window_hw_buffer         = 2,
    elem_window_keep_aspect_ratio = 4,
    elem_window_process_all_keys  = 8,
    elem_window_navigation        = 16,
};

enum { elem_color_red = 0xB40000FF, elem_color_green = 0x00CC00ff, elem_color_blue = 0x0000B4FF, elem_color_yellow = 0xF5FE00FF, elem_color_black = 0x000000FF, elem_color_gray = 0xBBBBBBFF, elem_color_white = 0xFFFFFFFF, elem_color_none = 0 };

enum {
    elem_fill    = 1 << 0,
    elem_stroke  = 1 << 1,
    elem_outline = 1 << 2,
    elem_crisp   = 1 << 3,
};

enum {
    elem_plot_show_units = 1 << 0,
    elem_plot_auto_limits = 1 << 1,
    elem_plot_clip_region = 1 << 2
};

enum {
    elem_plot_right  = 0,
    elem_plot_left   = 1, 
    elem_plot_bottom = 2,
    elem_plot_top    = 3,
    elem_plot_inside_top_left = 4,
    elem_plot_inside_top_right = 5,
    elem_plot_inside_bottom_left = 6,
    elem_plot_inside_bottom_right = 7,
    elem_plot_inside_top = 8,
    elem_plot_inside_bottom = 9,
    elem_plot_inside_left = 10,
    elem_plot_inside_right = 11,
};

enum {
    elem_x_axis = 0,
    elem_y_axis = 1,
};

typedef uint32_t elem_color;

/* Colors use 0xRRGGBBAA. Background must be opaque. */
typedef struct elem_plot_theme {
    elem_color background, title, axis, labels, major_grid, minor_grid;
} elem_plot_theme;

enum elem_theme_preset { elem_theme_default, elem_theme_dark, elem_theme_slate, elem_theme_cream };
/* Returns false for an unknown preset or a null output pointer. */
bool elem_plot_theme_preset(int preset, elem_plot_theme *theme);

enum { elem_theme_color_count = 8 };
/* Return an opaque 0xRRGGBBAA drawing color for a zero-based index. Indices
   wrap at elem_theme_color_count. The palette depends only on the opaque
   background, with at least 3:1 contrast against it. Returns elem_color_none
   if theme is NULL. Existing drawings are not recolored by a theme change. */
elem_color elem_plot_theme_color(const elem_plot_theme *theme, size_t index);

struct elem_rectangle {
    float x1, y1, x2, y2;
};

typedef struct elem_point {
    double x, y;
} elem_point;

typedef struct elem_bounds {
    double x1, y1, x2, y2;
} elem_bounds;

/* An affine transform, with x' = a*x + c*y + tx and y' = b*x + d*y + ty.
   Rotation angles are in radians. */
typedef struct elem_affine {
    double a, b, c, d, tx, ty;
} elem_affine;

#ifdef __cplusplus
class elem_object;
class elem_path;
class elem_curve;
class elem_dashed;
class elem_markers;
class elem_group;
class elem_legend;
class elem_plot;
class elem_window;
#else
struct elem_object;
struct elem_path;
struct elem_curve;
struct elem_dashed;
struct elem_markers;
struct elem_group;
struct elem_legend;
struct elem_plot;
struct elem_window;
typedef struct elem_object elem_object;
typedef struct elem_path elem_path;
typedef struct elem_curve elem_curve;
typedef struct elem_dashed elem_dashed;
typedef struct elem_markers elem_markers;
typedef struct elem_group elem_group;
typedef struct elem_legend elem_legend;
typedef struct elem_plot elem_plot;
typedef struct elem_window elem_window;
#endif

elem_object *elem_object_copy(const elem_object *obj);
void elem_object_free(elem_object *obj);

elem_path *elem_path_new();
elem_path *elem_path_copy(const elem_path *source);
void elem_path_free(elem_path *path);

void elem_path_move_to(elem_path *path, double x, double y);
void elem_path_line_to(elem_path *path, double x, double y);
void elem_path_close_polygon(elem_path *path);

elem_curve *elem_curve_new();
elem_curve *elem_curve_copy(const elem_curve *source);
void elem_curve_free(elem_curve *curve);
void elem_curve_move_to(elem_curve *curve, double x, double y);
void elem_curve_line_to(elem_curve *curve, double x, double y);
void elem_curve_curve3(elem_curve *curve, double x_ctrl, double y_ctrl, double x_to, double y_to);
void elem_curve_curve4(elem_curve *curve, double x_ctrl1, double y_ctrl1, double x_ctrl2, double y_ctrl2, double x_to, double y_to);
void elem_curve_arc_to(elem_curve *curve, double rx, double ry, double angle, bool large_arc_flag, bool sweep_flag, double x, double y);
void elem_curve_close_polygon(elem_curve *curve);

elem_dashed *elem_dashed_new(double dash_len, double gap_len);
void elem_dashed_add_dash(elem_dashed *path, double dash_len, double gap_len);
void elem_dashed_free(elem_dashed *path);
elem_dashed *elem_dashed_copy(const elem_dashed *path);

elem_object *elem_marker_symbol_by_index(int index);
elem_object *elem_marker_symbol_by_name(const char *name);
elem_markers *elem_markers_new(double size, elem_object *marker_symbol);
elem_markers *elem_markers_copy(const elem_markers *markers);
void elem_markers_free(elem_markers *markers);

/* Text is an elem_object so it can be inserted into a group or plot. */
elem_object *elem_text_new(const char *text, double size, double hjustif, double vjustif);
void elem_text_set_position(elem_object *text, double x, double y);
void elem_text_set_angle(elem_object *text, double angle);

/* A group is a reusable collection of independently styled drawing operations
   in its own local coordinate system. It is placed into a plot with an affine
   transform, either as data geometry or as a screen-sized annotation anchored
   at a data coordinate. Children are snapshots: editing a group after its
   insertion does not change what the plot draws. */
elem_group *elem_group_new(void);
elem_group *elem_group_copy(const elem_group *group);
void elem_group_free(elem_group *group);

/* The group takes ownership of the object, on failure as well as on success. */
void elem_group_add(elem_group *group, elem_object *obj, elem_color stroke_color, float stroke_width, elem_color fill_color, int flags);

/* The parent group takes ownership of the child, on failure as well as on
   success. The placement applies once, to the inserted child root. */
void elem_group_add_group(elem_group *group, elem_group *child, elem_affine placement);

/* Return painted bounds in logical screen coordinates after nominal is applied
   to the group. The group transform is composed before nominal. Returns false
   for an empty or completely non-painted group. */
bool elem_group_get_screen_bounds(const elem_group *group, elem_affine nominal, elem_bounds *bounds);

elem_plot *elem_plot_new(unsigned int flags);
// TODO: implement functions to copy a plot
void elem_plot_free(elem_plot *plot);
void elem_plot_set_title(elem_plot *plot, const char *title);
void elem_plot_set_x_axis_title(elem_plot *plot, const char *title);
void elem_plot_set_y_axis_title(elem_plot *plot, const char *title);
void elem_plot_set_label_angle(elem_plot *plot, int axis, float angle);
/* Enable a base-10 log scale for elem_x_axis or elem_y_axis, or restore
   linear scaling. Returns false for an invalid axis or incompatible explicit
   limits or custom ticks. Log limits and ticks use positive data units. */
bool elem_plot_set_axis_logarithmic(elem_plot *plot, int axis, bool logarithmic);
/* Replace all ticks on an axis. Positions and labels are copied; counts must
   match, positions must be finite (and positive on log axes), and labels must
   not be null. A zero count selects no ticks. Returns false without changing
   the axis on invalid input or allocation failure. Labels may be thinned to
   avoid overlap. Custom ticks do not change plot limits. X ticks cannot be
   changed or reset while categorical data owns them. */
bool elem_plot_set_axis_ticks(elem_plot *plot, int axis, const double *positions, size_t position_count,
                              const char *const *labels, size_t label_count);
/* Restore automatic ticks unless the axis is invalid or owned by categories. */
bool elem_plot_reset_axis_ticks(elem_plot *plot, int axis);
void elem_plot_set_limits(elem_plot *plot, float x0, float y0, float x1, float y1);
void elem_plot_set_clip_mode(elem_plot *plot, bool flag);
void elem_plot_set_grid(elem_plot *plot, bool enabled);
/* Themes are copied per plot; an invalid (non-opaque) background is rejected. */
bool elem_plot_set_theme(elem_plot *plot, const elem_plot_theme *theme);
bool elem_plot_get_theme(elem_plot *plot, elem_plot_theme *theme);
void elem_plot_enable_label_format(elem_plot *plot, int axis, const char *fmt);
void elem_plot_commit_pending_draw(elem_plot *plot_object);
bool elem_plot_push_layer(elem_plot *plot);
bool elem_plot_pop_layer(elem_plot *plot);
void elem_plot_clear_layer(elem_plot *plot);
void elem_plot_add(elem_plot *plot, elem_object *obj, elem_color stroke_color, float stroke_width, elem_color fill_color, int flags);
/* Both take ownership of the group, on failure as well as on success.
   elem_plot_add_group places local geometry as data geometry and contributes
   to automatic limits; elem_plot_add_annotation keeps the local layout in
   logical screen units and never changes the limits. */
void elem_plot_add_group(elem_plot *plot, elem_group *group, elem_affine placement);
void elem_plot_add_annotation(elem_plot *plot, elem_group *group, elem_point anchor, elem_affine placement);
elem_legend *elem_legend_new(void);
/* Zero initialize options. Zero sizes select defaults. Inputs are borrowed
   only for this call. NULL format means a solid line. */
typedef enum elem_series_status {
    elem_series_ok, elem_series_invalid_data, elem_series_length_mismatch,
    elem_series_invalid_format, elem_series_invalid_options, elem_series_axis_conflict,
    elem_series_allocation_failure
} elem_series_status;
enum elem_series_line { elem_line_default, elem_line_none, elem_line_solid, elem_line_dashed, elem_line_dotted };
enum elem_series_marker { elem_marker_default, elem_marker_none, elem_marker_circle, elem_marker_square,
                          elem_marker_triangle, elem_marker_plus, elem_marker_cross };
typedef struct elem_series_options {
    const char *label;
    const char *const *callouts;
    size_t callout_count;
    elem_color color;
    float width, marker_size;
    double dx, dy;
    bool has_color, has_offset;
    int line, marker;
} elem_series_options;
elem_series_status elem_plot_add_xy(elem_plot*, const double *x, const double *y, size_t count,
                                    const char *format, const elem_series_options *options);
elem_series_status elem_plot_add_y(elem_plot*, const double *y, size_t count,
                                   const char *format, const elem_series_options *options);
elem_series_status elem_plot_add_categories(elem_plot*, const char *const *labels, const double *y,
                                            size_t count, const char *format, const elem_series_options *options);
bool elem_plot_auto_legend(elem_plot*, int location);
/* Zero initialization selects circles and a dashed quartile reference.
   Requires at least two finite observations and linear numeric axes. */
typedef struct elem_normal_qq_options {
    const char *label;
    elem_color color;
    float marker_size;
    int marker;
    bool has_color, hide_reference;
} elem_normal_qq_options;
elem_series_status elem_plot_add_normal_qq(elem_plot*, const double *samples, size_t count,
                                           const elem_normal_qq_options *options);
/* Zero initialization selects automatic bins and counts. Supply either bins
   or edges, never both. Density normalizes the total bar area to one. */
typedef struct elem_histogram_options {
    const char *label;
    size_t bins;
    const double *edges;
    size_t edge_count;
    elem_color color;
    bool has_color, density;
} elem_histogram_options;
elem_series_status elem_plot_add_histogram(elem_plot*, const double *samples, size_t count,
                                           const elem_histogram_options *options);
elem_legend *elem_plot_make_legend(elem_plot*);
void elem_legend_free(elem_legend *legend);
/* The legend consumes the entry group on success and on failure. */
void elem_legend_add_group(elem_legend *legend, elem_group *entry);
/* The plot consumes the legend handle on success and on failure. */
void elem_plot_set_legend(elem_plot *plot, elem_legend *legend, int location);
void elem_plot_clear_legend(elem_plot *plot, int location);
void elem_plot_show(elem_plot *plot, unsigned width, unsigned height, unsigned flags);
void elem_plot_wait(elem_plot *plot);
int elem_plot_write_svg(elem_plot *plot, const char *filename, double width, double height);
/* Export dimensions are logical; output pixels are rounded after scaling by pixel_ratio. */
int elem_plot_write_png(elem_plot *plot, const char *filename, unsigned width, unsigned height, double pixel_ratio);
int elem_window_write_png(elem_window *win, const char *filename, unsigned width, unsigned height, double pixel_ratio);
// JPEG quality must be in the range [1, 100].
int elem_plot_write_jpeg(elem_plot *plot, const char *filename, unsigned width, unsigned height, double pixel_ratio, int quality);
int elem_window_write_jpeg(elem_window *win, const char *filename, unsigned width, unsigned height, double pixel_ratio, int quality);
int elem_plot_write_bmp(elem_plot *plot, const char *filename, unsigned width, unsigned height, double pixel_ratio);
int elem_window_write_bmp(elem_window *win, const char *filename, unsigned width, unsigned height, double pixel_ratio);

elem_window *elem_window_new();
elem_window *elem_window_new_with_layout(const char *fmt);
void elem_window_set_layout(elem_window *win, const char *fmt);
void elem_window_free(elem_window *w);
int elem_window_attach(elem_window *win, elem_plot *plot, const char* slot_str);
void elem_window_slot_refresh(elem_window *win, unsigned index);
void elem_window_start(elem_window *win, unsigned width, unsigned height, unsigned flags);
void elem_window_wait(elem_window *win);

// TODO: document initialize fonts function
void elem_initialize_fonts();
int elem_initialize_and_run(int (*user_main)());

static inline elem_affine elem_affine_identity(void) {
    elem_affine m = {1, 0, 0, 1, 0, 0};
    return m;
}

static inline elem_affine elem_affine_translation(double tx, double ty) {
    elem_affine m = {1, 0, 0, 1, tx, ty};
    return m;
}

static inline elem_affine elem_affine_scaling(double sx, double sy) {
    elem_affine m = {sx, 0, 0, sy, 0, 0};
    return m;
}

static inline elem_affine elem_affine_rotation(double angle) {
    elem_affine m;
    m.a = cos(angle);
    m.b = sin(angle);
    m.c = -m.b;
    m.d = m.a;
    m.tx = 0;
    m.ty = 0;
    return m;
}

/* Apply self before next. */
static inline elem_affine elem_affine_then(elem_affine self, elem_affine next) {
    elem_affine m;
    m.a  = next.a * self.a  + next.c * self.b;
    m.b  = next.b * self.a  + next.d * self.b;
    m.c  = next.a * self.c  + next.c * self.d;
    m.d  = next.b * self.c  + next.d * self.d;
    m.tx = next.a * self.tx + next.c * self.ty + next.tx;
    m.ty = next.b * self.tx + next.d * self.ty + next.ty;
    return m;
}

// TODO: document all the cast functions below
static inline elem_object *path_as_object(elem_path *p) {
    return (elem_object *) p;
}

static inline elem_object *curve_as_object(elem_curve *c) {
    return (elem_object *) c;
}

static inline elem_object *dashed_as_object(elem_dashed *c) {
    return (elem_object *) c;
}

static inline elem_path *dashed_as_path(elem_dashed *c) {
    return (elem_path *) c;
}

static inline elem_path *markers_as_path(elem_markers *c) {
    return (elem_path *) c;
}

static inline elem_object *markers_as_object(elem_markers *c) {
    return (elem_object *) c;
}

#ifdef __cplusplus
}
#endif
#endif
