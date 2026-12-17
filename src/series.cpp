#include "elem_plot.h"
#include "canvas_dashed.h"
#include "canvas_markers.h"
#include "markers.h"
#include <string_view>

namespace graphics {
namespace {
agg::rgba8 rgba(elem_color c) {
    return agg::rgba8(c >> 24, (c >> 16) & 255, (c >> 8) & 255, c & 255);
}

bool parse(std::string_view fmt, series_record& s) {
    if (fmt.empty()) return false;
    if (fmt.substr(0, 2) == "--") {
        s.line = elem_line_dashed;
        fmt.remove_prefix(2);
    } else if (fmt.front() == '-' || fmt.front() == ':') {
        s.line = fmt.front() == '-' ? elem_line_solid : elem_line_dotted;
        fmt.remove_prefix(1);
    }
    if (fmt.empty()) return true;
    constexpr std::string_view symbols = "os^+x";
    auto index = symbols.find(fmt.front());
    if (fmt.size() != 1 || index == symbols.npos) return false;
    s.marker = elem_marker_circle + int(index);
    return true;
}

// The legend sample and the data path share the same screen-space styling.
std::unique_ptr<elem_path> line_path(int line) {
    if (line == elem_line_none) return {};
    if (line == elem_line_solid) return std::make_unique<elem_path>();
    auto path = std::make_unique<elem_dashed>();
    path->add_dash(line == elem_line_dashed ? 6 : 1, 3);
    return path;
}

std::unique_ptr<elem_markers> marker_path(const series_record& s) {
    if (s.marker == elem_marker_none) return {};
    static const char *names[] = {"circle", "square", "triangle", "plus", "cross"};
    std::unique_ptr<elem_object> symbol(new_marker_symbol(names[s.marker - elem_marker_circle]));
    auto path = std::make_unique<elem_markers>(s.size, symbol.get());
    symbol.release();
    return path;
}

void rectangle(elem_path& path, double left, double bottom, double right, double top) {
    path.move_to(left, bottom);
    path.line_to(right, bottom);
    path.line_to(right, top);
    path.line_to(left, top);
    path.close_polygon();
}

void caption(sg_group& group, const char *label, double x, double y, elem_color ink) {
    auto text = std::make_unique<graphics::text>(label, 12);
    text->set_point(x, y);
    group.add(text.release(), rgba(0), 0, rgba(ink), property::fill);
}
}

legend series_book::make_legend(elem_color ink) const {
    legend result;
    for (const auto& s : records) {
        if (s.label.empty()) continue;
        sg_group key;
        if (s.kind == series_kind::histogram) {
            auto swatch = std::make_unique<elem_path>();
            rectangle(*swatch, 3, -5, 25, 5);
            key.add(swatch.release(), rgba(0), 0, rgba(s.color), property::fill);
        }
        if (auto line = line_path(s.line)) {
            line->move_to(0, 0);
            line->line_to(28, 0);
            key.add(line.release(), rgba(s.color), s.width, rgba(0), property::stroke);
        }
        if (auto symbol = marker_path(s)) {
            symbol->move_to(14, 0);
            key.add(symbol.release(), rgba(0), 0, rgba(s.color), property::fill);
        }
        caption(key, s.label.c_str(), std::max(35.f, 21 + s.size / 2), -4, ink);
        result.add(std::move(key));
    }
    return result;
}

void plot::refresh_legend() {
    if (m_series.location < 0) return;
    auto value = make_legend();
    m_legend[m_series.location] = value.empty() ? nullptr : std::make_unique<legend>(std::move(value));
    invalidate_layout();
}

bool plot::auto_legend(int location) {
    if (location < 0 || location >= plot_legend_location_count) return false;
    if (m_series.location >= 0) m_legend[m_series.location].reset();
    m_series.location = location;
    refresh_legend();
    return true;
}

void plot::clear_series(bool pop) {
    const bool categorical = m_series.categorical();
    if (!m_series.clear(pop)) return;
    if (categorical && !m_series.categorical()) reset_axis_ticks(x_axis);
    refresh_legend();
}

elem_series_status plot::add_series(const double *x, const char *const *labels, const double *y,
                                    size_t n, const char *format, elem_series_options o) {
    if (!n || !y) return elem_series_invalid_data;
    if ((o.callouts && o.callout_count != n) || (!o.callouts && o.callout_count))
        return elem_series_length_mismatch;
    series_record s{o.label ? o.label : "", o.has_color ? o.color : m_series.next_color(m_theme),
                    o.width ? o.width : 1.5f, o.marker_size ? o.marker_size : 6.f, elem_line_none, elem_marker_none};
    if (!parse(format ? format : "-", s)) return elem_series_invalid_format;
    if (o.line) s.line = o.line;
    if (o.marker) s.marker = o.marker;
    if (s.line < elem_line_none || s.line > elem_line_dotted || s.marker < elem_marker_none ||
        s.marker > elem_marker_cross || (s.line == elem_line_none && s.marker == elem_marker_none) ||
        !std::isfinite(s.size) || !std::isfinite(s.width) || s.size <= 0 || s.width <= 0 ||
        (o.has_offset && (!std::isfinite(o.dx) || !std::isfinite(o.dy)))) return elem_series_invalid_options;

    category_map slots;
    const bool install_ticks = labels && !m_series.categorical();
    if (labels) {
        if (m_series.requires_linear_axes()) return elem_series_axis_conflict;
        if (m_x_axis.logarithmic || (m_x_axis.use_categories && install_ticks) ||
            (!install_ticks && m_x_axis.categories.size() != n))
            return elem_series_axis_conflict;
        for (size_t i = 0; i < n; ++i) {
            if (!labels[i]) return elem_series_invalid_data;
            if (install_ticks) slots.add_item(double(i), labels[i]);
            else if (m_x_axis.categories[i].text != labels[i]) return elem_series_axis_conflict;
        }
    }

    auto line = line_path(s.line);
    auto marks = marker_path(s);
    sg_drawable_list drawing, notes;
    bool start = true, any = false, first_marker = true;
    for (size_t i = 0; i < n; ++i) {
        if (o.callouts && !o.callouts[i]) return elem_series_invalid_data;
        const double a = x ? x[i] : double(i), b = y[i];
        if (!std::isfinite(a) || !std::isfinite(b)) {
            start = true;
            continue;
        }
        if (line) {
            if (start) line->move_to(a, b);
            else line->line_to(a, b);
        }
        // SVG uses an invisible path with a marker at every vertex.
        if (marks) {
            if (first_marker) marks->move_to(a, b);
            else marks->line_to(a, b);
            first_marker = false;
        }
        start = false;
        if ((!m_x_axis.logarithmic || a > 0) && (!m_y_axis.logarithmic || b > 0)) any = true;
        if (o.callouts && *o.callouts[i]) {
            const double dx = o.has_offset ? o.dx : 12, dy = o.has_offset ? o.dy : 12;
            sg_group note;
            auto leader = std::make_unique<elem_path>();
            leader->move_to(0, 0);
            leader->line_to(dx, dy);
            note.add(leader.release(), rgba(s.color), 1, rgba(0), property::stroke);
            caption(note, o.callouts[i], dx + 2, dy, m_theme.labels);
            notes.add(std::make_unique<sg_annotation>(std::move(note), a, b));
        }
    }
    if (!any) return elem_series_invalid_data;
    if (line) drawing.add(std::make_unique<sg_element>(line.release(), rgba(s.color), s.width, rgba(0), property::stroke));
    if (marks) drawing.add(std::make_unique<sg_element>(marks.release(), rgba(0), 0, rgba(s.color), property::fill));
    drawing.append(std::move(notes));
    append_series(std::move(s), std::move(drawing), labels != nullptr);
    if (install_ticks) {
        m_x_axis.categories.swap(slots);
        m_x_axis.use_categories = true;
        invalidate_layout();
    }
    return elem_series_ok;
}

elem_series_status plot::add_normal_qq(const elem::statistics::NormalQQ& qq, const elem_normal_qq_options& o) {
    if (m_x_axis.logarithmic || m_y_axis.logarithmic || m_series.categorical())
        return elem_series_axis_conflict;
    const int marker = o.marker ? o.marker : elem_marker_circle;
    if (marker < elem_marker_circle || marker > elem_marker_cross ||
        !std::isfinite(o.marker_size) || o.marker_size < 0) return elem_series_invalid_options;
    const auto color = o.has_color ? o.color : m_series.next_color(m_theme);
    series_record s{o.label ? o.label : "", color, 1.f, o.marker_size ? o.marker_size : 5.f,
                    o.hide_reference ? elem_line_none : elem_line_dashed, marker, series_kind::normal_qq};
    sg_drawable_list drawing;
    if (auto reference = line_path(s.line)) {
        const double left = qq.theoretical.front(), right = qq.theoretical.back();
        const double low = std::fma(qq.slope, left, qq.intercept);
        const double high = std::fma(qq.slope, right, qq.intercept);
        if (!std::isfinite(low) || !std::isfinite(high)) return elem_series_invalid_data;
        reference->move_to(left, low);
        reference->line_to(right, high);
        drawing.add(std::make_unique<sg_element>(reference.release(), rgba(color), s.width, rgba(0), property::stroke));
    }
    auto points = marker_path(s);
    points->move_to(qq.theoretical.front(), qq.observed.front());
    for (size_t i = 1; i < qq.observed.size(); ++i)
        points->line_to(qq.theoretical[i], qq.observed[i]);
    drawing.add(std::make_unique<sg_element>(points.release(), rgba(0), 0, rgba(color), property::fill));
    append_series(std::move(s), std::move(drawing));
    return elem_series_ok;
}

elem_series_status plot::add_histogram(const elem::statistics::Histogram& h, const elem_histogram_options& o) {
    if (m_x_axis.logarithmic || m_y_axis.logarithmic || m_series.categorical())
        return elem_series_axis_conflict;
    const auto color = o.has_color ? o.color : m_series.next_color(m_theme);
    series_record s{o.label ? o.label : "", color, 0, 0, elem_line_none, elem_marker_none, series_kind::histogram};
    auto bars = std::make_unique<elem_path>();
    for (size_t i = 0; i < h.counts.size(); ++i) {
        const double left = h.edges[i], right = h.edges[i + 1];
        double height = double(h.counts[i]);
        if (o.density && height) {
            height = h.Density(i);
            if (!std::isfinite(height) || height <= 0) return elem_series_invalid_options;
        }
        // Empty end bins still contribute their edges to automatic limits.
        rectangle(*bars, left, 0, right, height);
    }
    sg_drawable_list drawing;
    drawing.add(std::make_unique<sg_element>(bars.release(), rgba(m_theme.background), 1,
                                             rgba(color), property::fill | property::stroke));
    append_series(std::move(s), std::move(drawing));
    return elem_series_ok;
}

void plot::append_series(series_record s, sg_drawable_list drawing, bool categorical) {
    const bool update_key = m_series.location >= 0 && !s.label.empty();
    std::unique_ptr<legend> key;
    m_series.add(std::move(s), categorical);
    try {
        if (update_key) key = std::make_unique<legend>(make_legend());
        append_drawables(std::move(drawing));
    } catch (...) {
        m_series.undo_add();
        throw;
    }
    if (update_key) {
        m_legend[m_series.location] = std::move(key);
        invalidate_layout();
    }
}
}
