#include "plot_axis.h"
#include "plot_style.h"
#include "sg_path.h"

#include <algorithm>

namespace graphics {
namespace {

constexpr double mark_length = 5.0;
constexpr double label_offset = mark_length + tick_label_gap;

bool on_axis(double position)
{
    constexpr double tolerance = 1.0e-3;
    return position >= -tolerance && position <= 1.0 + tolerance;
}

void add_tick(agg::path_storage& path, bool horizontal, double position,
              double start, double end)
{
    path.move_to(horizontal ? position : start, horizontal ? start : position);
    path.line_to(horizontal ? position : end, horizontal ? end : position);
}

} // namespace

axis_layout axis::prepare(const agg::trans_affine& m, double label_size,
                          const units* view_units) const
{
    axis_layout layout(dir);
    if (!active) {
        return layout;
    }

    auto path = std::make_unique<sg_path>();
    agg::path_storage& marks = path->self();
    const bool horizontal = dir == x_axis;
    marks.move_to(0.0, 0.0);
    marks.line_to(horizontal ? 1.0 : 0.0, horizontal ? 0.0 : 1.0);
    if (m_comp_labels) {
        prepare_factor_ticks(layout, marks, m, label_size);
    } else if (use_categories) {
        category_map::iterator labels(categories);
        prepare_ticks(layout, marks, labels, m, label_size);
    } else {
        units_iterator labels(view_units ? *view_units : u, format_tag, label_format());
        prepare_ticks(layout, marks, labels, m, label_size);
    }
    // Category labels can be supplied out of order.
    for (auto& row : layout.m_rows) {
        std::stable_sort(row.begin(), row.end(), [](const auto& a, const auto& b) {
            return a.position < b.position;
        });
    }
    auto scaled = std::make_unique<graphics::transform::scaling>(path.get());
    path.release();
    layout.m_marks.add_stroke(scaled.release(), colors::black(), 1.0, property::outline);
    return layout;
}

void axis::prepare_ticks(axis_layout& layout, agg::path_storage& marks,
                         label_iterator& labels, const agg::trans_affine& m,
                         double label_size) const
{
    const bool horizontal = dir == x_axis;
    auto& row = layout.m_rows.emplace_back();
    double tick;
    const char* content;
    while (labels.next(tick, content)) {
        double x = horizontal ? tick : 0.0;
        double y = horizontal ? 0.0 : tick;
        m.transform(&x, &y);
        const double position = horizontal ? x : y;
        if (!on_axis(position)) {
            continue;
        }
        add_tick(marks, horizontal, position, 0.0, -mark_length);
        layout.m_mark_depth = mark_length;

        auto value = std::make_unique<text>(content, label_size, labels_hjustif(),
                                            labels_vjustif());
        value->angle(labels_angle());
        value->set_point(horizontal ? 0.0 : -label_offset,
                         horizontal ? -label_offset : 0.0);
        agg::rect_d bounds;
        if (value->ink_bounds(bounds)) {
            row.push_back({position, -label_offset, bounds, std::move(value)});
        }
    }
}

void axis::prepare_factor_ticks(axis_layout& layout, agg::path_storage& marks,
                                const agg::trans_affine& m, double label_size) const
{
    const bool horizontal = dir == x_axis;
    const auto position_of = [&](double tick) {
        double x = horizontal ? tick : 0.0;
        double y = horizontal ? 0.0 : tick;
        m.transform(&x, &y);
        return horizontal ? x : y;
    };

    double edge = 0.0;
    for (int layer = int(m_comp_labels->size()) - 1; layer >= 0; --layer) {
        const factor_labels& factor = *m_comp_labels->at(layer);
        const int count = factor.labels_number();
        if (count == 0 || count > 256) {
            continue;
        }

        auto& row = layout.m_rows.emplace_back();
        double near = 0.0, far = 0.0;
        for (int k = 0; k < count; ++k) {
            const double position = position_of((factor.mark(k) + factor.mark(k + 1)) / 2.0);
            if (!on_axis(position)) {
                continue;
            }
            auto value = std::make_unique<text>(factor.label_text(k), label_size, 0.5, 0.5);
            value->angle(labels_angle());
            agg::rect_d bounds;
            if (value->ink_bounds(bounds)) {
                near = std::max(near, horizontal ? bounds.y2 : bounds.x2);
                far = std::min(far, horizontal ? bounds.y1 : bounds.x1);
                row.push_back({position, 0.0, bounds, std::move(value)});
            }
        }

        constexpr double row_padding = tick_label_gap / 2.0;
        const double offset = edge - row_padding - near;
        const double next_edge = offset + far - row_padding;
        for (auto& item : row) {
            item.offset = offset;
            if (horizontal) {
                item.bounds.y1 += offset;
                item.bounds.y2 += offset;
            } else {
                item.bounds.x1 += offset;
                item.bounds.x2 += offset;
            }
        }
        for (int k = 0; k <= count; ++k) {
            const double position = position_of(factor.mark(k));
            if (on_axis(position)) {
                add_tick(marks, horizontal, position, edge, next_edge);
            }
        }
        edge = next_edge;
    }
    layout.m_mark_depth = -edge;
}

void axis_layout::fit_labels(double length, double start_gutter, double end_gutter,
                             double depth)
{
    const bool horizontal = m_direction == x_axis;
    const auto interval = [&](const label& item) {
        const double anchor = length * item.position;
        return std::pair{anchor + (horizontal ? item.bounds.x1 : item.bounds.y1),
                         anchor + (horizontal ? item.bounds.x2 : item.bounds.y2)};
    };

    for (auto& row : m_rows) {
        row.erase(std::remove_if(row.begin(), row.end(), [&](const label& item) {
            const auto [start, end] = interval(item);
            const double ink_depth = -(horizontal ? item.bounds.y1 : item.bounds.x1);
            return start < -start_gutter || end > length + end_gutter || ink_depth > depth;
        }), row.end());

        // Take the smallest regular stride that fits, starting from the
        // first eligible tick in each row.
        size_t stride = 1;
        while (stride < row.size()) {
            double previous_end = interval(row.front()).second;
            size_t i = stride;
            for (; i < row.size(); i += stride) {
                const auto [start, end] = interval(row[i]);
                if (start < previous_end + tick_label_gap) {
                    break;
                }
                previous_end = end;
            }
            if (i >= row.size()) {
                break;
            }
            ++stride;
        }
        if (!row.empty() && stride > 1) {
            size_t retained = 1;
            for (size_t i = stride; i < row.size(); i += stride) {
                row[retained++] = std::move(row[i]);
            }
            row.resize(retained);
        }
    }
}

axis_layout::margins axis_layout::measure(double length, double max_label_length,
                                          double gutter_limit) const
{
    const bool horizontal = m_direction == x_axis;
    margins result;
    result.depth = m_mark_depth;
    for (const auto& row : m_rows) {
        for (const auto& item : row) {
            const auto& bounds = item.bounds;
            const double anchor = item.position * length;
            const double start = horizontal ? bounds.x1 : bounds.y1;
            const double end = horizontal ? bounds.x2 : bounds.y2;
            if (end - start > max_label_length) {
                continue;
            }
            result.depth = std::max(result.depth, -(horizontal ? bounds.y1 : bounds.x1));
            const double before = -anchor - start;
            const double after = anchor + end - length;
            if (before <= gutter_limit) {
                result.start = std::max(result.start, before);
            }
            if (after <= gutter_limit) {
                result.end = std::max(result.end, after);
            }
        }
    }
    return result;
}

void axis_layout::draw(virtual_canvas& canvas, const agg::trans_affine& area)
{
    const bool horizontal = m_direction == x_axis;
    const agg::trans_affine marks_transform(horizontal ? area.sx : 1.0, 0.0, 0.0,
                                            horizontal ? 1.0 : area.sy,
                                            area.tx, area.ty);
    m_marks.draw(canvas, marks_transform);
    for (auto& row : m_rows) {
        for (auto& item : row) {
            const double x = horizontal ? item.position * area.sx : item.offset;
            const double y = horizontal ? item.offset : item.position * area.sy;
            item.value->set_point(area.tx + x, area.ty + y);
            canvas.draw(*item.value, colors::black());
        }
    }
}

} // namespace graphics
