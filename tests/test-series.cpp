#include "elem/elem.h"
#include "elem_plot.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>

extern "C" int exercise_series(elem_plot *);

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

static std::string svg(elem::Plot& p) {
    const char *file = "series-test.svg";
    CHECK(p.WriteSvg(file, 900, 500));
    std::ifstream in(file);
    std::string text(std::istreambuf_iterator<char>{in}, {});
    in.close();
    std::remove(file);
    return text;
}

int main() {
    using namespace elem;
    InitializeFonts();
    elem_plot raw(elem_plot_auto_limits | elem_plot_show_units);
    CHECK(exercise_series(&raw));
    Plot p;
    const double x[] = {0, 1, 2}, y[] = {3, 1, 4};
    // Exercise the internal queue before the window update commits it.
    graphics::plot pending(elem_plot_auto_limits);
    elem_series_options named{};
    named.label = "pending";
    const char *categories[] = {"a", "b", "c"};
    CHECK(pending.add_series(nullptr, categories, y, 3, "o", named) == elem_series_ok);
    CHECK(pending.has_drawing_queue() && !pending.make_legend().empty());
    graphics::plot snapshot(pending);
    pending.replace_current_layer({});
    CHECK(pending.make_legend().empty() && pending.reset_axis_ticks(graphics::x_axis));
    snapshot.commit_pending_draw();
    CHECK(!snapshot.make_legend().empty() && !snapshot.reset_axis_ticks(graphics::x_axis));
    Path ref;
    ref.MoveTo(0, 2);
    ref.LineTo(2, 2);
    p.AddStroke(std::move(ref), color::Black, 1);
    CHECK(p.AutoLegend());
    CHECK(p.AddXY(x, y, "--o", SeriesOptions{}.Label("base")));
    auto base = svg(p);
    CHECK(base.find("base</tspan>") != std::string::npos);
    CHECK(!p.AddXY(x, std::vector<double>{1}));
    CHECK(!p.AddY(y, "oo"));
    CHECK(!p.AddY(y, "o", SeriesOptions{}.Callouts({"a"})));
    CHECK(!p.AddY(y, "-", SeriesOptions{}.Width(-1)));
    CHECK(svg(p) == base);
    CHECK(p.PushLayer());
    auto options = SeriesOptions{}.Label("overlay").Callouts({"first", "", "last"});
    CHECK(p.AddCategories({"Jan", "Feb", "Mar"}, y, "^", options));
    CHECK(!p.AddCategories({"Jan", "Feb", "May"}, y));
    CHECK(!p.SetAxisLogarithmic(xAxis));
    CHECK(!p.ResetAxisTicks(xAxis));
    Plot copy(p);
    auto overlay = svg(copy);
    for (auto name : {"overlay", "first", "last", "Jan", "Mar"}) CHECK(overlay.find(name) != std::string::npos);
    p.ClearLayer();
    CHECK(svg(p) == base);
    CHECK(p.AddCategories({"Jan", "Feb", "Mar"}, y, "^", options));
    CHECK(svg(p) == overlay);
    CHECK(p.PopLayer());
    CHECK(svg(p) == base);
    CHECK(svg(copy) == overlay);
    CHECK(p.SetAxisTicks(xAxis, {0}, {"custom"}));
    CHECK(!p.AddCategories({"a", "b", "c"}, y));
    p.SetLegend(copy.MakeLegend(), LegendLocation::Right);
    CHECK(p.AddY(y, ":x", SeriesOptions{}.Label("new-key")));
    CHECK(svg(p).find("new-key") == std::string::npos);
    CHECK(p.AutoLegend());
    CHECK(svg(p).find("new-key") != std::string::npos);
    Plot moved(std::move(copy));
    CHECK(svg(moved) == overlay);
    CHECK(moved.PopLayer());
    CHECK(svg(moved) == base);
    const double gaps[] = {1, 2, NAN, 3, 4};
    Plot missing;
    CHECK(missing.AddY(gaps, "-s", SeriesOptions{}.Callouts({"", "", "skipped", "", ""})));
    CHECK(svg(missing).find("skipped") == std::string::npos);
    CHECK(missing.SetAxisLogarithmic(yAxis));
    CHECK(!missing.AddY(std::vector<double>{-1, 0, NAN}));
    Plot distribution;
    CHECK(distribution.AutoLegend());
    CHECK(distribution.PushLayer());
    CHECK(distribution.AddHistogram(y, HistogramOptions{}.Edges({0, 2, 5}).Density().Label("density")));
    auto histogram = svg(distribution);
    CHECK(histogram.find("density</tspan>") != std::string::npos);
    CHECK(!distribution.AddHistogram(y, HistogramOptions{}.Bins(0)));
    CHECK(!distribution.AddHistogram(y, HistogramOptions{}.Bins(2).Edges({0, 1, 4})));
    CHECK(!distribution.AddCategories({"a", "b", "c"}, y));
    CHECK(!distribution.SetAxisLogarithmic(yAxis));
    CHECK(svg(distribution) == histogram);
    CHECK(distribution.PopLayer());
    CHECK(distribution.SetAxisLogarithmic(yAxis));
    CHECK(!distribution.AddHistogram(y));
    CHECK(distribution.SetAxisLogarithmic(yAxis, false));
    CHECK(distribution.AddHistogram(y));
    CHECK(svg(distribution).find("density</tspan>") == std::string::npos);
    Plot qq;
    CHECK(qq.AutoLegend());
    CHECK(qq.PushLayer());
    CHECK(qq.AddNormalQQ(gaps, NormalQQOptions{}.Label("offsets")));
    const auto output = svg(qq);
    CHECK(output.find("offsets</tspan>") != std::string::npos);
    CHECK(output.find("stroke-dasharray") != std::string::npos);
    CHECK(!qq.AddNormalQQ(std::vector<double>{1, NAN}));
    CHECK(!qq.AddNormalQQ(y, NormalQQOptions{}.Marker(MarkerStyle::None)));
    CHECK(!qq.SetAxisLogarithmic(xAxis));
    CHECK(!qq.AddCategories({"a", "b", "c"}, y));
    CHECK(svg(qq) == output);
    CHECK(qq.PopLayer());
    CHECK(qq.SetAxisLogarithmic(yAxis));
    CHECK(!qq.AddNormalQQ(y));
    CHECK(qq.SetAxisLogarithmic(yAxis, false));
    CHECK(qq.AddNormalQQ(y, NormalQQOptions{}.Reference(false).Marker(MarkerStyle::Cross)));
    CHECK(svg(qq).find("stroke-dasharray") == std::string::npos);
}
