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

#ifndef ELEM_PLOT_CPP_H_
#define ELEM_PLOT_CPP_H_

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>
#include <cstdint>

// Following: https://google.github.io/styleguide/cppguide.html

// Forward declaration of C API objects.
#include "elem/elem_c_forward.h"
#include "elem/elem_c.h"

namespace elem {

typedef uint32_t Color;
using PlotTheme = elem_plot_theme;
enum class ThemePreset { Default, Dark, Slate, Cream };
inline PlotTheme Theme(ThemePreset preset) {
    PlotTheme result{};
    elem_plot_theme_preset(static_cast<int>(preset), &result);
    return result;
}

constexpr std::size_t ThemeColorCount = elem_theme_color_count;
// Stateless, zero-based palette selection; indices wrap at ThemeColorCount.
inline Color ThemeColor(const PlotTheme& theme, std::size_t index) {
    return elem_plot_theme_color(&theme, index);
}

namespace color {
enum : uint32_t { Red = 0xB40000FF, Green = 0x00CC00ff, Blue = 0x0000B4FF, Yellow = 0xF5FE00FF, Black = 0x000000FF, Gray = 0xBBBBBBFF, White = 0xFFFFFFFF, None = 0 };

inline Color RGBA(unsigned int r, unsigned int g, unsigned int b, unsigned int a) {
    return ((r & 0xff) << 24) | ((g & 0xff) << 16) | ((b & 0xff) << 8) | (a & 0xff);
}

inline Color RGB(unsigned int r, unsigned int g, unsigned int b) {
    return RGBA(r, g, b, 0xff);
}
}

enum {
    WindowResize          = 1,
    WindowHwBuffer        = 2,
    WindowKeepAspectRatio = 4,
    WindowProcessAllKeys  = 8,
    WindowNavigation      = 16,
};

enum Axis {
    xAxis = 0,
    yAxis = 1,
};

namespace property {
enum {
    Fill    = 1 << 0,
    Stroke  = 1 << 1,
    Outline = 1 << 2,
    Crisp   = 1 << 3,
};
}

class Group;
class Legend;
class Plot;
class Window;

enum class LegendLocation {
    Right,
    Left,
    Bottom,
    Top,
    InsideTopLeft,
    InsideTopRight,
    InsideBottomLeft,
    InsideBottomRight,
    InsideTop,
    InsideBottom,
    InsideLeft,
    InsideRight,
};

struct Point {
    double x, y;
};

struct Bounds {
    double x1, y1, x2, y2;

    double Width() const { return x2 - x1; }
    double Height() const { return y2 - y1; }
};

// An affine transform, with x' = a*x + c*y + tx and y' = b*x + d*y + ty.
// Rotation angles are in radians.
class Affine {
public:
    Affine() : a(1), b(0), c(0), d(1), tx(0), ty(0) { }
    Affine(double a, double b, double c, double d, double tx, double ty) :
        a(a), b(b), c(c), d(d), tx(tx), ty(ty) { }

    static Affine Identity() { return Affine{}; }

    static Affine Translation(double tx, double ty) {
        return Affine{1, 0, 0, 1, tx, ty};
    }

    static Affine Rotation(double angle) {
        const double cos_a = std::cos(angle), sin_a = std::sin(angle);
        return Affine{cos_a, sin_a, -sin_a, cos_a, 0, 0};
    }

    static Affine Scale(double sx, double sy) {
        return Affine{sx, 0, 0, sy, 0, 0};
    }

    static Affine Scale(double s) { return Scale(s, s); }

    // Apply this transform before next.
    Affine Then(const Affine& next) const {
        return Affine{
            next.a * a  + next.c * b,
            next.b * a  + next.d * b,
            next.a * c  + next.c * d,
            next.b * c  + next.d * d,
            next.a * tx + next.c * ty + next.tx,
            next.b * tx + next.d * ty + next.ty,
        };
    }

    double a, b, c, d, tx, ty;
};

class Object {
public:
    Object() : object_impl_(nullptr) { }
    Object(const Object& obj);
    Object(Object&& obj);
    ~Object();

    Object& operator=(const Object& that);
    Object& operator=(Object&& that);
protected:
    Object(elem_object *object_impl);
    elem_object *object_impl_;

    // Friend declaration needed because the Plot::Add and Group::Add methods
    // need to have access to inner elem_object pointer, the object_impl_ field.
    friend class Plot;
    friend class Group;
    friend class Markers;

    // Needs to create an object using protected constructor.
    friend Object MarkerSymbol(int n);
};

Object MarkerSymbol(int index);

class Path : public Object {
public:
    Path();
    Path(const Path& path): Object(path) { }
    Path(Path&& path): Object(path) { }
    Path(std::initializer_list<std::pair<double, double>> lst);

    void MoveTo(double x, double y);
    void LineTo(double x, double y);
    void ClosePolygon();

protected:
    Path(elem_object *object_impl) : Object(object_impl) { }
    elem_path *PathImpl() { return (elem_path *) object_impl_; }
};

// FIXME to be changed or improved: it would be better if CurvePath was
// directly inheriting from Path.
class CurvePath : public Object {
public:
    CurvePath();
    CurvePath(const CurvePath& path): Object(path) { }
    CurvePath(CurvePath&& path): Object(path) { }

    void MoveTo(double x, double y);
    void LineTo(double x, double y);
    void Curve3(double x_ctrl, double y_ctrl, double x_to, double y_to);
    void Curve4(double x_ctrl1, double y_ctrl1, double x_ctrl2, double y_ctrl2, double x_to, double y_to);
    void ArcTo(double rx, double ry, double angle, bool large_arc_flag, bool sweep_flag, double x, double y);
    void ClosePolygon();

protected:
    CurvePath(elem_object *object) : Object(object) { }
    elem_curve *CurveImpl() { return (elem_curve *) object_impl_; }
};

class DashPath : public Path {
public:
    DashPath();
    DashPath(std::initializer_list<double> lst);
    DashPath(const DashPath& path): Path(path) { }
    DashPath(DashPath&& path): Path(path) { }

    void AddDash(double a, double b);

protected:
    DashPath(elem_object *object_impl) : Path(object_impl) { }
    elem_dashed *DashedImpl() { return (elem_dashed *) object_impl_; }
};

class Polygon : public Path {
public:
    Polygon(): Path() {}
    Polygon(const Polygon& path): Path(path) { }
    Polygon(Polygon&& path): Path(path) { }
    Polygon(std::initializer_list<std::pair<double, double>> lst): Path(lst) {
        ClosePolygon();
    }
};

class Markers : public Path {
public:
    Markers(double size, Object marker_symbol);
    Markers(const Markers& obj): Path(obj) { }
    Markers(Markers&& obj): Path(obj) { }
};

class Text : public Object {
public:
    // With vjustif = 0 the position is on the typographic baseline.
    Text(const char* text, double size = 10.0, double hjustif = 0.0, double vjustif = 0.0);
    Text(const Text& source) : Object(source) { }
    Text(const Text&& source) : Object(source) { }

    void SetAngle(double angle);
    void SetPosition(double x, double y);
};

// A reusable collection of independently styled drawing operations, positioned
// in the group's own local coordinate system. Placing a group into a plot
// transforms child positions and path geometry, while stroke widths, dash
// lengths, glyph sizes, and marker symbols stay screen-sized.
//
// Insertion takes a snapshot: passing an lvalue copies and passing a moved
// value transfers ownership, so editing a builder afterwards does not change
// what the plot draws.
class Group {
public:
    Group();
    Group(const Group& group);
    Group(Group&& group);
    ~Group();

    Group& operator=(const Group& that);
    Group& operator=(Group&& that);

    void Add(Object object, Color stroke_color, float stroke_width, Color fill_color, unsigned flags = property::Fill|property::Stroke);
    void AddStroke(Object object, Color color, float line_width, unsigned flags = property::Stroke);
    // The placement applies once, to the inserted subgroup root.
    void AddGroup(Group group, Affine placement = Affine{});

    // Return the painted bounds in logical screen coordinates. The nominal
    // transform maps group-parent coordinates to screen coordinates and is
    // composed after the group's own transform. Returns false for an empty or
    // completely non-painted group.
    bool GetScreenBounds(Bounds& bounds, Affine nominal = Affine{}) const;

private:
    elem_group *group_impl_;

    // Plot::AddGroup and Plot::AddAnnotation need the inner elem_group pointer.
    friend class Plot;
    friend class Legend;
    friend class Window;
};

// Compose rows in logical screen units. Strings share a row baseline;
// ordinary groups are vertically centered.
class Table {
public:
    enum class Align { Left, Center, Right };

    class Cell {
    public:
        Cell(Group group) : group_(std::move(group)) {}
        Cell(const char* label, double size = 10, Color color = color::Black);
    private:
        friend class Table;
        Group group_;
        bool aligned_ = false;
        double baseline_ = 0;
    };

    // Mark a custom group's baseline in its local coordinates.
    static Cell Baseline(Group group, double y = 0);
    void AddRow(std::vector<Cell> cells) { rows_.push_back(std::move(cells)); }
    void SetColumnAlignment(unsigned column, Align alignment);
    void SetColumnGap(double gap) { column_gap_ = gap; }
    void SetRowGap(double gap) { row_gap_ = gap; }
    Group Build() const;

private:
    std::vector<std::vector<Cell>> rows_;
    std::vector<Align> alignments_;
    double column_gap_ = 8, row_gap_ = 4;
};

class Legend {
public:
    Legend();
    Legend(const Legend& legend);
    Legend(Legend&& legend);
    ~Legend();

    Legend& operator=(const Legend& legend);
    Legend& operator=(Legend&& legend);

    // Passing an lvalue copies the entry; passing a moved value transfers it.
    void Add(Group entry);

private:
    elem_legend *legend_impl_;

    friend class Plot;
};

struct SeriesResult {
    elem_series_status code;
    explicit operator bool() const { return code == elem_series_ok; }
};

struct DataView {
    const double *data;
    size_t size;
    DataView(const double *p, size_t n) : data(p), size(n) {}
    template<size_t N> DataView(const double (&a)[N]) : DataView(a, N) {}
    DataView(const std::vector<double>& v) : DataView(v.data(), v.size()) {}
};

enum class LineStyle { None = elem_line_none, Solid, Dashed, Dotted };
enum class MarkerStyle { None = elem_marker_none, Circle, Square, Triangle, Plus, Cross };

class NormalQQOptions {
public:
    NormalQQOptions& Label(std::string s) { label = std::move(s); return *this; }
    NormalQQOptions& Color(elem::Color c) { value.has_color = true; value.color = c; return *this; }
    NormalQQOptions& Marker(MarkerStyle s) { value.marker = int(s); return *this; }
    NormalQQOptions& MarkerSize(float s) { value.marker_size = s; return *this; }
    NormalQQOptions& Reference(bool enabled) { value.hide_reference = !enabled; return *this; }
private:
    friend class Plot;
    elem_normal_qq_options value{};
    std::string label;
};

class HistogramOptions {
public:
    HistogramOptions& Label(std::string s) { label = std::move(s); return *this; }
    HistogramOptions& Color(elem::Color c) { value.has_color = true; value.color = c; return *this; }
    HistogramOptions& Bins(size_t n) { value.bins = n; has_bins = true; return *this; }
    HistogramOptions& Edges(std::vector<double> v) { edges = std::move(v); has_edges = true; return *this; }
    HistogramOptions& Density(bool enabled = true) { value.density = enabled; return *this; }
private:
    friend class Plot;
    elem_histogram_options value{};
    std::string label;
    std::vector<double> edges;
    bool has_bins = false, has_edges = false;
};

class SeriesOptions {
public:
    SeriesOptions& Label(std::string s) { label = std::move(s); return *this; }
    SeriesOptions& Color(elem::Color c) { value.has_color = true; value.color = c; return *this; }
    SeriesOptions& Width(float w) { value.width = w; return *this; }
    SeriesOptions& MarkerSize(float s) { value.marker_size = s; return *this; }
    SeriesOptions& Line(LineStyle s) { value.line = int(s); return *this; }
    SeriesOptions& Marker(MarkerStyle s) { value.marker = int(s); return *this; }
    SeriesOptions& Callouts(std::vector<std::string> names) {
        callouts = std::move(names); has_callouts = true; return *this;
    }
    SeriesOptions& CalloutOffset(double x, double y) {
        value.has_offset = true; value.dx = x; value.dy = y; return *this;
    }
private:
    friend class Plot;
    elem_series_options value{};
    std::string label;
    std::vector<std::string> callouts;
    bool has_callouts = false;
};

class Plot {
public:
    enum { ShowUnits = 1 << 0, AutoLimits = 1 << 1, ClipRegion = 1 << 2 };

    struct Options {
        Options() : value(ShowUnits | AutoLimits) { }
        Options(unsigned flags) : value(flags) { }
        unsigned value;
    };

    Plot(Options flags = Options{});
    Plot(const Plot& other);
    Plot(Plot&& other);
    ~Plot();

    Plot& operator=(Plot&& other);
    Plot& operator=(const Plot& other);

    void SetTitle(const char *title);
    void SetXAxisTitle(const char *axis_title);
    void SetYAxisTitle(const char *axis_title);
    void SetClipMode(bool flag);
    // Draw grid lines at axis ticks, including lighter minor log ticks. Off by default.
    void SetGrid(bool enabled = true);
    bool SetTheme(const PlotTheme& theme);
    PlotTheme GetTheme() const;
    void SetLimits(float x1, float y1, float x2, float y2);
    // Base-10 log scaling. Returns false if explicit limits or custom ticks are incompatible.
    bool SetAxisLogarithmic(Axis axis, bool logarithmic = true);
    // Copies labels and positions; a zero count selects no ticks. Invalid counts,
    // labels or positions leave the axis unchanged (see elem_plot_set_axis_ticks).
    bool SetAxisTicks(Axis axis, const std::vector<double>& positions,
                      const std::vector<std::string>& labels);
    bool ResetAxisTicks(Axis axis);
    void SetAxisLabelsAngle(const Axis& axis, float angle);
    void EnableLabelFormat(const Axis& axis, const char *fmt);
    void CommitPendingDraw();
    void Add(Object object, Color stroke_color, float stroke_width, Color fill_color, unsigned flags = property::Fill|property::Stroke);
    void AddStroke(Object object, Color color, float line_width, unsigned flags = property::Stroke);
    // Local geometry becomes data geometry: it follows the plot's coordinate
    // scaling and contributes to automatic limits.
    void AddGroup(Group group, Affine placement = Affine{});
    // The anchor is in data coordinates; the local layout and the placement
    // offset are in logical screen units. Annotations never change the limits.
    void AddAnnotation(Group group, Point anchor, Affine placement = Affine{});
    void SetLegend(Legend legend, LegendLocation location);
    SeriesResult AddXY(DataView x, DataView y, const char *format = "-", const SeriesOptions& options = {});
    SeriesResult AddY(DataView y, const char *format = "-", const SeriesOptions& options = {});
    SeriesResult AddHistogram(DataView samples, const HistogramOptions& options = {});
    SeriesResult AddNormalQQ(DataView samples, const NormalQQOptions& options = {});
    SeriesResult AddCategories(const std::vector<std::string>& labels, DataView y,
                               const char *format = "-", const SeriesOptions& options = {});
    bool AutoLegend(LegendLocation location = LegendLocation::Right);
    Legend MakeLegend() const;
    void ClearLegend(LegendLocation location);
    bool PushLayer();
    bool PopLayer();
    void Show(unsigned width, unsigned height, unsigned flags);
    void ClearLayer();
    bool WriteSvg(const char *filename, double width, double height);
    // Export dimensions are logical; output pixels are rounded after scaling by pixel_ratio.
    bool WritePng(const char *filename, unsigned width, unsigned height, double pixel_ratio = 1.0);
    // JPEG quality is in the range [1, 100].
    bool WriteJpeg(const char *filename, unsigned width, unsigned height,
                   double pixel_ratio = 1.0, int quality = 90);
    bool WriteBmp(const char *filename, unsigned width, unsigned height, double pixel_ratio = 1.0);
    void Wait();
private:
    Plot(elem_plot *impl);
    void UpdateWindowsAndCommitChanges();

    elem_plot *plot_impl_;
    SeriesResult AddSeries(const double *x, const std::vector<std::string> *labels, DataView y,
                           const char *format, const SeriesOptions& options);

    friend class Window;
};

enum class FrameAction { Present, Skip, Stop };

struct AnimationFrame {
    std::uint64_t index;
    std::chrono::duration<double> time;
    // Timeline frames bypassed before this callback; excludes GUI coalescing.
    std::uint64_t skipped;
};

struct AnimationOptions {
    double fps = 60.0;
    // Optional flag owned by the caller; keep it alive until the runner returns.
    const std::atomic<bool>* cancel = nullptr;
};

class Window {
public:
    Window();
    Window(const char *layout);
    Window(elem_window *window_impl);
    ~Window();

    int Attach(Plot& plot, const char* slot_str);
    // Export dimensions are logical; output pixels are rounded after scaling by pixel_ratio.
    bool WritePng(const char *filename, unsigned width, unsigned height, double pixel_ratio = 1.0);
    // JPEG quality is in the range [1, 100].
    bool WriteJpeg(const char *filename, unsigned width, unsigned height,
                   double pixel_ratio = 1.0, int quality = 90);
    bool WriteBmp(const char *filename, unsigned width, unsigned height, double pixel_ratio = 1.0);
    void SetLayout(const char *fmt);
    void SlotRefresh(unsigned index);
    void Start(unsigned width, unsigned height, unsigned flags);
    void Wait();
    void Close();

private:
    friend void RunAnimation(Window&, unsigned, AnimationOptions,
                             std::function<FrameAction(const AnimationFrame&, Group&)>);

    static elem_group* TakeAnimationGroup(Group& group);
    elem_window *window_impl_;
};

// Run on a worker or in ELEM_USER_MAIN, after starting an SDL window. Each
// callback builds a detached group. Present replaces the plot's current layer
// asynchronously; lower layers stay intact. Skip and Stop discard the group.
// Use one producer per plot and keep its attachment and layer stack fixed.
// Closing the window or setting cancel ends the run after any active callback.
void RunAnimation(Window& window, unsigned slot, AnimationOptions options,
                  std::function<FrameAction(const AnimationFrame&, Group&)> update);

void InitializeFonts();

int InitializeAndRun(int (*user_main)());
}

#endif
