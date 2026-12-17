Elementary Plot Library — *A C/C++ library for high-quality plots and animations*

Looking for an open-source library that gives you a simple API to easily
create high-quality plots on major desktop platforms? Do you need to pop
up a window to display a plot with a small, portable dependency?
*Here it is.* And it's free to use, even for commercial purposes.

[![MIT License](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)

**Beauty of simplicity**

Simple C and C++ API to easily create and display plots with a few lines of code. Create animations with simple layer-based functions by adding elements.

**With batteries included**

Display plots and animations in a portable window powered by SDL2, with AGG
and FreeType doing the rendering.

**High quality plots**

the Elementary Plot library use the Anti-Grain library with subpixel resolution to create high-quality plots. The fonts are rendered using state of the art algorithm for font rendering but only basic text layout is supported.

**Documentation available**

The [Elementary Plotlib reference manual](http://franko.github.io/elementary-plotlib/manual/) for the new API is available.

Examples
========

### Plotting data

```cpp
using namespace elem;
InitializeFonts();
Plot plot;
const double x[] = {0, 1, 3, 5};
const double measured[] = {1, 4, 6, 8};
const double model[] = {2, 3, 5, 9};
plot.AddXY(x, measured, "-o", SeriesOptions{}.Label("Measured"));
plot.AddXY(x, model, "--", SeriesOptions{}.Label("Model"));
plot.AutoLegend();
plot.WriteSvg("response.svg", 800, 450);
```

`AddXY` accepts double arrays, `std::vector<double>` or `{pointer, count}`.
`AddY(values)` uses zero-based indices. `AddCategories(labels, values, "-o")`
uses the same positions with named ticks. All categorical additions must use
the same labels. They own the X ticks until their layers are removed or cleared.
Use `SetAxisTicks` with `AddXY` instead for irregularly spaced positions.

The format is an optional line (`-`, `--`, `:`) followed by an optional
marker (`o`, `s`, `^`, `+`, `x`). Use at least one; the default is `-`.
For labelled scatter points, use `plot.AddXY(x, measured, "o",
SeriesOptions{}.Callouts({"start", "", "peak", "end"}))`. An empty string
skips a callout. Nonfinite pairs break lines and omit markers and callouts.
Data and labels are copied during the call. Check the result in an `if` or
inspect its `.code` for errors such as unequal array lengths.

`SeriesOptions` supports `Color`, `Width`, `MarkerSize`, `Line(LineStyle::Dashed)`,
`Marker(MarkerStyle::Square)` and `CalloutOffset(dx, dy)` in logical pixels.
Explicit styles override the format. Each addition takes one palette position,
including when a color is supplied. Low-level drawing calls take none.

`AutoLegend()` tracks named additions on live layers. Pass a `LegendLocation`
to move it. `ClearLegend` or `SetLegend` at its location stops automatic updates.
`MakeLegend()` returns an independent snapshot for manual customization.
See [the complete example](samples/plot-series.cpp).

In C, pass arrays of the same length and a zero-initialized options structure
or `NULL`. The return value is `elem_series_ok` on success:

```c
elem_series_options options = {0};
options.label = "Measured";
if (elem_plot_add_xy(plot, x, measured, 4, "-o", &options) == elem_series_ok)
    elem_plot_auto_legend(plot, elem_plot_right);
```

In Lua, use sequences and an optional table after the format:

```lua
assert(plot:AddY({1, 4, 6, 8}, "-o", {label = "Measured", marker_size = 7}))
plot:AutoLegend()
```

### Histograms

`plot.AddHistogram(samples)` plots counts with automatic equal-width bins.
Use `Bins(n)` for a positive bin count or `Edges({...})` to specify the
boundaries yourself. For example, to compare measured noise with a model:

```cpp
Plot plot;
plot.AddHistogram(samples, HistogramOptions{}.Bins(32).Density().Label("Samples"));
plot.AddXY(x, pdf, "-", SeriesOptions{}.Label("Normal model"));
plot.AutoLegend();
```

`Density()` divides each count by the number of included samples and the bin
width, so the total bar area is one, even for unequal widths. `Color` sets the
fill. See [the sensor noise example](samples/plot-histogram.cpp).

- Automatic bin count is `1 + ceil(log2(n))` for `n` finite samples (Sturges'
  rule). Constant data uses a unit interval centered on the value, with one
  bin by default. At most 1,000,000 bins are accepted.
- Edges must be finite and strictly increasing. A value on an interior edge
  goes into the bin to its right. The final bin includes its right endpoint.
  Nonfinite and out-of-range samples are ignored. No included samples or
  invalid bins return an error without adding a series.
- Histograms require linear axes and cannot share an X axis with `AddCategories`.
  The plot includes zero and the full bin range in automatic limits.

In C, use `elem_plot_add_histogram(plot, samples, count, NULL)` for defaults
or pass a zero-initialized `elem_histogram_options` with selected fields set.
In Lua, use `plot:AddHistogram(samples, {bins = 32, density = true})`.

For numerical work alone, include `<elem/histogram.h>`. The same calculation
is available without creating a plot or initializing fonts:

```cpp
using namespace elem::statistics;
Histogram h;
const double edges[] = {0, 1, 3, 10};
auto status = ComputeHistogram(samples.data(), samples.size(), h, {0, edges, 4});
if (status == HistogramStatus::Ok) {
    // h.edges, h.counts, h.included and h.Density(i) are available here.
}
```

### Normal Q–Q plots

Use `plot.AddNormalQQ(samples)` to compare measurements with a normal
distribution. The horizontal axis shows standard normal quantiles; the
vertical axis keeps the original measurement units. Approximately normal
data follows a straight line. Points well above the line at the right end
indicate unusually large measurements relative to the central spread.

```cpp
Plot plot;
plot.SetXAxisTitle("Standard normal quantile");
plot.SetYAxisTitle("Offset (mV)");
plot.AddNormalQQ(samples, NormalQQOptions{}.Label("Sensor A").MarkerSize(5));
plot.AutoLegend();
```

`Reference(false)` hides the dashed line. `Color` and `Marker` customize
the series. Points and line share one legend entry and layer. The plot
requires linear numeric axes and at least two finite observations. See
[the sensor noise example](samples/plot-normal-qq.cpp).

The calculation sorts a copy of the finite samples, retains ties and pairs
observation `i` with the standard normal quantile at `(i + 0.5) / n`, starting
at zero. The reference passes through the first and third quartiles, with
sample quartiles interpolated at ranks `(n - 1) * p`. It describes the
central spread; it is not a statistical test of normality.

For calculations alone, include `<elem/normal_qq.h>` and call
`elem::statistics::ComputeNormalQQ(data, count, result)` with an
`elem::statistics::NormalQQ` result. It provides `theoretical`, `observed`,
`intercept` and `slope`. The plotting calls in C and Lua are
`elem_plot_add_normal_qq(plot, data, count, NULL)` and
`plot:AddNormalQQ(samples, {label = "Sensor A", reference = true})`.

### Functions and markers

Here an example of a plot with a function and some markers.

![Plot of function with markers](https://github.com/franko/elementary-plotlib/blob/master/sphinx-doc/manual/source/plot-function-example.png)

The corresponding source code is available [here](https://github.com/franko/elementary-plotlib/blob/master/tests/test-window-function.cpp).

Features and Usage
---

The utilization of the library revolves around the plot and the window classes. The plot can be used to add graphical elements like lines or more complex objects and the window will just show on the screen the content of the plot.

The plot will take automatically cares of choosing the more appropriate limits, will draw the axis with the labels and in general all the elements needed for a plot. Plots presentation and their behavior can be changed by setting plot options, for example you can choose to don't show the plot's axis.

To make faster animations the graphical elements inside a plot can be organized in *layers*. New layers can be added to group all the newly added objects. A layer can be removed removing all the objects that belongs to the layer.

The window is used to show the plot on the screen. It can accomodate one plots or more by choosing a special layout. When a plot is updated by adding or removing some elements the window on the screen can be updated by calling a specific function.

Pass `elem::WindowNavigation` to `Plot::Show` or `Window::Start` (in C,
`elem_window_navigation` to `elem_plot_show` or `elem_window_start`).
For example:

```cpp
plot.Show(800, 600, elem::WindowResize | elem::WindowNavigation);
plot.Wait();
```

The toolbar provides Home, Back, Forward, Pan, and Box zoom. Select Pan or
Box zoom and drag inside a plot, or scroll over it to zoom around the pointer.
The toolbar shows the data coordinates under the pointer. Use `p` and `o` to
toggle modes, `Esc` to cancel a drag, and `Home` or the left/right arrows to
navigate history. `Tab` and `Shift`+`Tab` move between buttons; `Enter` or
`Space` activates the focused button.

Each displayed plot has an independent view. Home restores current automatic
or programmatic limits for all plots in the window. Navigation doesn't change
the plot's SVG output. The requested window size includes the toolbar.

Try the [navigation demo](samples/plot-navigation.cpp), which shows the same
plot in two independently navigable slots:

```sh
meson compile -C build plot-navigation
./build/samples/plot-navigation
```

Internal batch-append manual check
---

[`plot-batch-append`](samples/plot-batch-append.cpp) compares a prepared batch
with separate additions in two panels. In the terminal, enter `a` to add a
pending purple line, a blue data path, and a screen-sized yellow annotation;
enter `c` to clear the top layer, or `q` to quit. Both panels should match,
including their printed automatic data bounds. Resize or zoom to check that the
annotation stays the same size, then use Home before checking layer clearing.
If the window is closed directly, press Enter in the terminal to exit.

This developer sample uses private headers; batch append is not a public API.

```sh
meson compile -C build plot-batch-append
./build/samples/plot-batch-append
```

Log-scale example
---

[`plot-log-scales`](samples/plot-log-scales.cpp) sweeps a series RLC low-pass
filter from 100 Hz to 1 MHz. It compares a resonant 10 ohm circuit with a more
heavily damped 47 ohm circuit, showing voltage gain on log-log axes and phase
on a semilog axis. The dashed vertical line marks the 5.03 kHz LC natural
frequency. Both panels support pan and zoom.

```sh
meson compile -C build plot-log-scales
./build/samples/plot-log-scales
```

Custom ticks
---

`Plot::SetAxisTicks` replaces ticks on either axis with copied labels at numeric
data positions; `Plot::ResetAxisTicks` restores automatic ticks. The C equivalents
are `elem_plot_set_axis_ticks` and `elem_plot_reset_axis_ticks`. Positions must
be finite and, on logarithmic axes, positive. Labels can be thinned when they
overlap; ticks outside the visible range are not drawn.

[`plot-custom-ticks`](samples/plot-custom-ticks.cpp) shows the original labels,
replacements, and restored automatic ticks in three panels. Check that the gap
from 2 to 10 is eight times the gap from 1 to 2 on the linear x axis.

```sh
meson compile -C build plot-custom-ticks
./build/samples/plot-custom-ticks
```

Theme-compatible drawing colors
---

Use `elem::ThemeColor(theme, index)` in C++, or
`elem_plot_theme_color(&theme, index)` in C, to choose an opaque drawing
color that contrasts with the theme background. The zero-based index wraps at
`elem::ThemeColorCount` (C: `elem_theme_color_count`); the caller owns the
index and the helper keeps no state. Custom opaque backgrounds are supported.
Changing a plot's theme does not recolor existing drawings.

[`plot-theme-colors`](samples/plot-theme-colors.cpp) shows a row of colors on
each built-in theme. The last two strokes repeat the first two after wrapping.

```sh
meson compile -C build plot-theme-colors
./build/samples/plot-theme-colors
```

PNG, JPEG, and BMP export
---

[`plot-png-export`](samples/plot-png-export.cpp) opens a sine-and-cosine plot
and saves `plot-png-output.png`, `plot-jpeg-output.jpg`, and
`plot-bmp-output.bmp` at 2x resolution before showing the window. Run it from
the repository root to leave the images there; close the window to exit the
program. JPEG quality is set to 90.

```sh
meson compile -C build plot-png-export
./build/samples/plot-png-export
```

Legends and groups
---

[`plot-analemma`](samples/plot-analemma.cpp) draws the Sun's noontime position
through the year. The figure-eight is the solar analemma: its horizontal axis is
the equation of time and its vertical axis is the solar declination. A custom
legend mixes line samples, markers, and a dashed reference sample. Reusable
groups place the monthly dots and solstice/equinox markers in data space, while
annotation groups keep the callout labels in screen units.

```sh
meson compile -C build plot-analemma
./build/samples/plot-analemma
```

The same demo is available as a Lua script:

```sh
meson compile -C build lua-run
./build/tests/lua-run samples/plot-analemma.lua
```

Animation
---

[`plot-animation`](samples/plot-animation.cpp) traces a Lissajous curve at a
target of 60 FPS. To see the skipped-frame counter rise, enable the demo's
simulated workload, which stalls the frame callback every two seconds:

```sh
meson compile -C build plot-animation
ELEM_ANIMATION_SLOW=1 ./build/samples/plot-animation
```

Call `elem::RunAnimation` from `ELEM_USER_MAIN` or a worker after starting
the window. The callback receives the nominal frame time and the number of
timeline frames skipped since the previous callback. Build the frame in the
supplied `elem::Group` and return `FrameAction::Present` to replace the plot's
top layer. Use `Plot::PushLayer()` before starting the animation to keep a
static background underneath. `Skip` leaves the display alone, and `Stop`
ends the runner. Closing the window also ends the runner.

[`plot-wave-packet`](samples/plot-wave-packet.cpp), inspired by GSL Shell's
wave-particle demo, shows a quantum wave packet reflecting from and transmitting
through a potential step. The gray curve is the initial density; the green curve
evolves for 22 seconds and then stays on the final frame. The sample uses the
standard C++ library for the numerical calculation.
A second window shows the spacing between adjacent energy levels and the
initial probability carried by each mode. The orange line marks the step
energy in both plots.

```sh
meson compile -C build plot-wave-packet
./build/samples/plot-wave-packet
```

Installing the library
---

The library can be built using the Meson build system. It requires the AGG,
FreeType2, and SDL2 development libraries. SDL2 is the only window and event
backend.

To build the library and the examples use the following command:

```
> meson setup build
> meson compile -C build
```

Rendering of graphical elements
----

All the graphical elements are represented in vector form. The rendering is
done using the AGG library with subpixel resolution or with ordinary
anti-alias, and the resulting RGB image is presented through SDL2.

The text drawing is done using the FreeType library. The font system is extremely simple and thought to display only simple ascii-based text.


Current status
---

The Elementary Plot library is quite solid in its core since it was used previously in two other projects.
Its current status is 1.0 pre-release.

A clean and simple C and C++ API is now available to make the utilisation of the library super-simple and to isolate from the implementation details.

The library uses SDL2 as its only window and event backend on Windows,
GNU/Linux, and macOS. Rendering is done off-screen by AGG and FreeType, and
SDL2 presents the finished image in the window.

The documentation for the library is available in the form of a [reference manual](http://franko.github.io/elementary-plotlib/).

If you use the library expect to find bugs because the library was recently over-hauled and it is not largely tested.

Limitations
---

Be aware that the library does not offer as many features as that other more advanced libraries.

Among the more important limitations of the current implementation:

  - mouse and keyboard input are used for plot navigation; there is no public event callback API
  - no advanced text-layout capabilities
  - only a single type of font is available
  - no hardware-accelerated vector rendering (all plots are rasterized on the CPU)
  - plot has only a few options and are generally not very customizable

More Screenshots
---

***The examples below are obsolete with the new API but still somewhat relevant in developer mode***.

Below an example that show a customized pipeline to render a path:

![Plot custom pipeline](https://github.com/franko/elementary-plotlib/blob/master/doc/libcanvas-custom-pipeline.png)

Another example to show different rendering options:

![Plot custom pipeline](https://github.com/franko/elementary-plotlib/blob/master/doc/libcanvas-rendering-options.png).
# Plot color themes

Each plot has its own theme. The default retains the original white background,
black text and axes, and gray grids. Four presets are provided: `Default`,
`Dark`, `Slate`, and `Cream`. Customize individual colors after selecting one:

```cpp
auto theme = elem::Theme(elem::ThemePreset::Dark);
theme.major_grid = elem::color::RGB(80, 90, 100);
plot.SetTheme(theme);
```

The C API provides `elem_plot_theme_preset`, `elem_plot_set_theme`, and
`elem_plot_get_theme`. Colors are packed as `0xRRGGBBAA`; the background must
be opaque. Theme changes apply to the plot slot, titles, axis lines, tick
labels, and grid lines. Explicit colors in data, annotations, and legend
entries are not changed. White backgrounds retain the existing transparent
SVG behavior; non-white backgrounds are included in SVG and raster exports.

For an interactive example, change `selected_theme` in `samples/plot-theme.cpp`,
then rebuild and run the `plot-theme` sample.

