#include <chrono>
#include <stdexcept>
#include <thread>
#include <utility>

#include <sol/sol.hpp>

#include "elem/elem.h"
#include "elem/elem_utils.h"
#include "elem/elem_lua_cpp.h"

namespace elem {

template<class T>
static std::vector<T> sequence(sol::table table) {
    std::vector<T> values;
    const auto count = table.size();
    values.reserve(count);
    for (size_t i = 1; i <= count; ++i) values.push_back(table.get<T>(i));
    return values;
}

static SeriesOptions series_options(sol::optional<sol::table> options) {
    SeriesOptions result;
    if (!options) return result;
    auto t = *options;
    if (auto label = t.get<sol::optional<std::string>>("label")) result.Label(*label);
    if (auto color = t.get<sol::optional<Color>>("color")) result.Color(*color);
    if (auto width = t.get<sol::optional<float>>("width")) result.Width(*width);
    if (auto size = t.get<sol::optional<float>>("marker_size")) result.MarkerSize(*size);
    if (auto notes = t.get<sol::optional<sol::table>>("callouts")) result.Callouts(sequence<std::string>(*notes));
    if (auto offset = t.get<sol::optional<sol::table>>("offset"))
        result.CalloutOffset(offset->get<double>(1), offset->get<double>(2));
    return result;
}

template<class T>
static bool WritePng(T& obj, const char* file, unsigned w, unsigned h, sol::optional<double> ratio) {
    return obj.WritePng(file, w, h, ratio.value_or(1.0));
}

template<class T>
static bool WriteJpeg(T& obj, const char* file, unsigned w, unsigned h,
                      sol::optional<double> ratio, sol::optional<int> quality) {
    return obj.WriteJpeg(file, w, h, ratio.value_or(1.0), quality.value_or(90));
}

template<class T>
static bool WriteBmp(T& obj, const char* file, unsigned w, unsigned h, sol::optional<double> ratio) {
    return obj.WriteBmp(file, w, h, ratio.value_or(1.0));
}

static unsigned BitOr(sol::variadic_args va) {
    unsigned r = 0;
    for (auto v : va) {
        r = r | v.as<int>();
    }
    return r;
}

void LuaOpenLibrary(lua_State *L) {
    sol::state_view lua(L);
    auto elem = lua.create_table();
    elem.new_usertype<Object>("Object", sol::constructors<Object()>());
    elem.new_usertype<Path>("Path", sol::constructors<Path()>(),
        "MoveTo", &Path::MoveTo, 
        "LineTo", &Path::LineTo,
        "ClosePolygon", &Path::ClosePolygon,
        sol::base_classes, sol::bases<Object>()
    );
    elem.new_usertype<CurvePath>("CurvePath", sol::constructors<CurvePath()>(),
        "MoveTo", &CurvePath::MoveTo,
        "LineTo", &CurvePath::LineTo,
        "Curve3", &CurvePath::Curve3,
        "Curve4", &CurvePath::Curve4,
        "ArcTo", &CurvePath::ArcTo,
        "ClosePolygon", &CurvePath::ClosePolygon,
        sol::base_classes, sol::bases<Object>()
    );
    elem.new_usertype<DashPath>("DashPath", sol::constructors<DashPath()>(),
        "AddDash", &DashPath::AddDash,
        sol::base_classes, sol::bases<Path, Object>()
    );
    elem.new_usertype<Markers>("Markers", sol::constructors<Markers(double, Object)>(),
        sol::base_classes, sol::bases<Path, Object>()
    );
    elem.new_usertype<Text>("Text", sol::constructors<Text(const char*, double, double, double)>(),
        "SetAngle", &Text::SetAngle,
        "SetPosition", &Text::SetPosition,
        sol::base_classes, sol::bases<Object>()
    );
    elem.new_usertype<Affine>("Affine",
        sol::constructors<Affine(), Affine(double, double, double, double, double, double)>(),
        "Then", &Affine::Then
    );
    elem["Affine"]["Identity"] = []() { return Affine::Identity(); };
    elem["Affine"]["Translation"] = [](double tx, double ty) {
        return Affine::Translation(tx, ty);
    };
    elem["Affine"]["Rotation"] = [](double angle) {
        return Affine::Rotation(angle);
    };
    elem["Affine"]["Scale"] = sol::overload(
        [](double scale) { return Affine::Scale(scale); },
        [](double sx, double sy) { return Affine::Scale(sx, sy); }
    );
    elem.new_usertype<Point>("Point",
        sol::factories([](double x, double y) { return Point{x, y}; }),
        "x", &Point::x,
        "y", &Point::y
    );
    elem.new_usertype<Group>("Group", sol::constructors<Group()>(),
        "Add", sol::overload(
            [](Group& group, Object object, Color stroke_color, float stroke_width, Color fill_color) {
                group.Add(std::move(object), stroke_color, stroke_width, fill_color);
            },
            [](Group& group, Object object, Color stroke_color, float stroke_width, Color fill_color, unsigned flags) {
                group.Add(std::move(object), stroke_color, stroke_width, fill_color, flags);
            }),
        "AddStroke", sol::overload(
            [](Group& group, Object object, Color color, float line_width) {
                group.AddStroke(std::move(object), color, line_width);
            },
            [](Group& group, Object object, Color color, float line_width, unsigned flags) {
                group.AddStroke(std::move(object), color, line_width, flags);
            }),
        "AddGroup", sol::overload(
            [](Group& group, Group child) {
                group.AddGroup(std::move(child));
            },
            [](Group& group, Group child, Affine placement) {
                group.AddGroup(std::move(child), placement);
            })
    );
    elem.new_usertype<Legend>("Legend", sol::constructors<Legend()>(),
        "Add", [](Legend& legend, Group entry) {
            legend.Add(std::move(entry));
        }
    );
    elem.new_usertype<Plot>("Plot", sol::constructors<Plot(), Plot(unsigned)>(),
        "AddXY", [](Plot& p, sol::table x, sol::table y, sol::optional<std::string> fmt, sol::optional<sol::table> opts) {
            return bool(p.AddXY(sequence<double>(x), sequence<double>(y), fmt.value_or("-").c_str(), series_options(opts)));
        },
        "AddY", [](Plot& p, sol::table y, sol::optional<std::string> fmt, sol::optional<sol::table> opts) {
            return bool(p.AddY(sequence<double>(y), fmt.value_or("-").c_str(), series_options(opts)));
        },
        "AddCategories", [](Plot& p, sol::table labels, sol::table y, sol::optional<std::string> fmt, sol::optional<sol::table> opts) {
            return bool(p.AddCategories(sequence<std::string>(labels), sequence<double>(y), fmt.value_or("-").c_str(), series_options(opts)));
        },
        "AutoLegend", [](Plot& p, sol::optional<int> location) {
            return p.AutoLegend(static_cast<LegendLocation>(location.value_or(elem_plot_right)));
        },
        "MakeLegend", &Plot::MakeLegend,
        "AddNormalQQ", [](Plot& p, sol::table samples, sol::optional<sol::table> opts) {
            NormalQQOptions options;
            if (opts) {
                auto t = *opts;
                if (auto label = t.get<sol::optional<std::string>>("label")) options.Label(*label);
                if (auto color = t.get<sol::optional<Color>>("color")) options.Color(*color);
                if (auto size = t.get<sol::optional<float>>("marker_size")) options.MarkerSize(*size);
                if (auto ref = t.get<sol::optional<bool>>("reference")) options.Reference(*ref);
            }
            return bool(p.AddNormalQQ(sequence<double>(samples), options));
        },
        "AddHistogram", [](Plot& p, sol::table samples, sol::optional<sol::table> opts) {
            HistogramOptions options;
            if (opts) {
                auto t = *opts;
                if (auto n = t.get<sol::optional<size_t>>("bins")) options.Bins(*n);
                if (auto v = t.get<sol::optional<sol::table>>("edges")) options.Edges(sequence<double>(*v));
                if (auto d = t.get<sol::optional<bool>>("density")) options.Density(*d);
                if (auto label = t.get<sol::optional<std::string>>("label")) options.Label(*label);
                if (auto color = t.get<sol::optional<Color>>("color")) options.Color(*color);
            }
            return bool(p.AddHistogram(sequence<double>(samples), options));
        },
        "SetTitle", &Plot::SetTitle,
        "SetXAxisTitle", &Plot::SetXAxisTitle,
        "SetYAxisTitle", &Plot::SetYAxisTitle,
        "SetClipMode", &Plot::SetClipMode,
        "SetLimits", &Plot::SetLimits,
        "SetGrid", sol::overload([](Plot& plot) { plot.SetGrid(); }, &Plot::SetGrid),
        "SetAxisLogarithmic", sol::overload(
            [](Plot& plot, Axis axis) { return plot.SetAxisLogarithmic(axis); },
            &Plot::SetAxisLogarithmic),
        "SetAxisLabelsAngle", &Plot::SetAxisLabelsAngle,
        "EnableLabelFormat", &Plot::EnableLabelFormat,
        "CommitPendingDraw", &Plot::CommitPendingDraw,
        "Add", sol::overload(
            [](Plot& plot, Object object, Color stroke_color, float stroke_width, Color fill_color) {
                plot.Add(std::move(object), stroke_color, stroke_width, fill_color);
            },
            &Plot::Add),
        "AddStroke", sol::overload(
            [](Plot& plot, Object object, Color color, float line_width) {
                plot.AddStroke(std::move(object), color, line_width);
            },
            &Plot::AddStroke),
        "AddGroup", sol::overload(
            [](Plot& plot, Group group) {
                plot.AddGroup(std::move(group));
            },
            [](Plot& plot, Group group, Affine placement) {
                plot.AddGroup(std::move(group), placement);
            }),
        "AddAnnotation", sol::overload(
            [](Plot& plot, Group group, Point anchor) {
                plot.AddAnnotation(std::move(group), anchor);
            },
            [](Plot& plot, Group group, Point anchor, Affine placement) {
                plot.AddAnnotation(std::move(group), anchor, placement);
            }),
        "SetLegend", [](Plot& plot, Legend legend, int location) {
            if (location < static_cast<int>(LegendLocation::Right) ||
                location > static_cast<int>(LegendLocation::InsideRight)) {
                throw std::invalid_argument("invalid legend location");
            }
            plot.SetLegend(std::move(legend), static_cast<LegendLocation>(location));
        },
        "ClearLegend", [](Plot& plot, int location) {
            if (location < static_cast<int>(LegendLocation::Right) ||
                location > static_cast<int>(LegendLocation::InsideRight)) {
                throw std::invalid_argument("invalid legend location");
            }
            plot.ClearLegend(static_cast<LegendLocation>(location));
        },
        "PushLayer", &Plot::PushLayer,
        "PopLayer", &Plot::PopLayer,
        "ClearLayer", &Plot::ClearLayer,
        "Show", &Plot::Show,
        "Wait", &Plot::Wait,
        "WriteSvg", &Plot::WriteSvg,
        "WritePng", &WritePng<Plot>,
        "WriteJpeg", &WriteJpeg<Plot>,
        "WriteBmp", &WriteBmp<Plot>
    );
    elem.new_usertype<Window>("Window", sol::constructors<Window()>(),
        "Attach", &Window::Attach,
        "WritePng", &WritePng<Window>,
        "WriteJpeg", &WriteJpeg<Window>,
        "WriteBmp", &WriteBmp<Window>,
        "SetLayout", &Window::SetLayout,
        "Start", &Window::Start,
        "Wait", &Window::Wait
    );

    elem["MarkerSymbol"] = MarkerSymbol;

    auto frame_action = lua.create_table();
    frame_action["Present"] = static_cast<int>(FrameAction::Present);
    frame_action["Skip"] = static_cast<int>(FrameAction::Skip);
    frame_action["Stop"] = static_cast<int>(FrameAction::Stop);
    elem["FrameAction"] = frame_action;

    elem["RunAnimation"] = [](sol::this_state ts, Window& window, unsigned slot,
                              sol::optional<sol::table> options,
                              sol::protected_function update) {
        AnimationOptions animation_options;
        if (options) {
            animation_options.fps = options->get_or("fps", animation_options.fps);
        }
        sol::state_view lua(ts);
        RunAnimation(window, slot, animation_options,
            [&](const AnimationFrame& frame, Group& drawing) {
                sol::table frame_table = lua.create_table();
                frame_table["index"] = frame.index;
                frame_table["time"] = frame.time.count();
                frame_table["skipped"] = frame.skipped;
                sol::protected_function_result result = update(frame_table, &drawing);
                if (!result.valid()) {
                    sol::error error = result;
                    throw std::runtime_error(error.what());
                }
                sol::object action = result.get<sol::object>(0);
                if (action.get_type() == sol::type::number) {
                    const int value = action.as<int>();
                    if (value >= static_cast<int>(FrameAction::Present) &&
                        value <= static_cast<int>(FrameAction::Stop)) {
                        return static_cast<FrameAction>(value);
                    }
                }
                return FrameAction::Present;
            });
    };

    elem["Plot"]["ShowUnits"]  = Plot::ShowUnits;
    elem["Plot"]["AutoLimits"] = Plot::AutoLimits;
    elem["Plot"]["ClipRegion"] = Plot::ClipRegion;

    elem["xAxis"] = xAxis;
    elem["yAxis"] = yAxis;
    elem["WindowResize"] = WindowResize;
    elem["WindowNavigation"] = WindowNavigation;

    auto legend_location = lua.create_table();
    legend_location["Right"] = static_cast<int>(LegendLocation::Right);
    legend_location["Left"] = static_cast<int>(LegendLocation::Left);
    legend_location["Bottom"] = static_cast<int>(LegendLocation::Bottom);
    legend_location["Top"] = static_cast<int>(LegendLocation::Top);
    legend_location["InsideTopLeft"] = static_cast<int>(LegendLocation::InsideTopLeft);
    legend_location["InsideTopRight"] = static_cast<int>(LegendLocation::InsideTopRight);
    legend_location["InsideBottomLeft"] = static_cast<int>(LegendLocation::InsideBottomLeft);
    legend_location["InsideBottomRight"] = static_cast<int>(LegendLocation::InsideBottomRight);
    legend_location["InsideTop"] = static_cast<int>(LegendLocation::InsideTop);
    legend_location["InsideBottom"] = static_cast<int>(LegendLocation::InsideBottom);
    legend_location["InsideLeft"] = static_cast<int>(LegendLocation::InsideLeft);
    legend_location["InsideRight"] = static_cast<int>(LegendLocation::InsideRight);
    elem["LegendLocation"] = legend_location;

    auto elem_property = lua.create_table();
    elem_property["Fill"]    = property::Fill;
    elem_property["Stroke"]  = property::Stroke;
    elem_property["Outline"] = property::Outline;
    elem_property["Crisp"]   = property::Crisp;

    auto elem_utils = lua.create_table();
    elem_utils["Sleep"] = utils::Sleep;
    elem_utils["SleepMs"] = [](int milliseconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    };
    elem["utils"] = elem_utils;

    elem["flags"] = BitOr;

    elem["property"] = elem_property;

    lua["elem"] = elem;

    auto fxresult = lua.script(R"(
        elem.color = {
            Red = 0xB40000FF, Green = 0x00CC00ff, Blue = 0x0000B4FF, Yellow = 0xF5FE00FF, Black = 0x000000FF, Gray = 0xBBBBBBFF, White = 0xFFFFFFFF, None = 0
        }

        function elem.color.RGBA(r, g, b, a)
            return (r % 256) * 16777216 + (g % 256) * 65536
                 + (b % 256) * 256 + (a % 256)
        end
        function elem.color.RGB(r, g, b)
            return elem.color.RGBA(r, g, b, 255)
        end

        function elem.FxLineDraw(line, x0, x1, f, N)
            N = N or 128
            local dx = (x1 - x0) / N
            line:MoveTo(x0, f(x0))
            for i = 1, N do
                local x = x0 + dx * i
                line:LineTo(x, f(x))
            end
        end
        function elem.FxLine(x0, x1, f, N)
            local line = elem.Path.new()
            elem.FxLineDraw(line, x0, x1, f, N)
            return line
        end
    )");
}
}
