#pragma once

#include <cmath>
#include <limits>

#include "agg_trans_affine.h"
#include "rect.h"

struct axis_scales {
    bool log_x = false;
    bool log_y = false;

    bool logarithmic() const { return log_x || log_y; }

    bool accepts(double x, double y) const {
        return std::isfinite(x) && std::isfinite(y) &&
               (!log_x || x > 0) && (!log_y || y > 0);
    }

    agg::point_d forward(agg::point_d p) const {
        return {log_x ? std::log10(p.x) : p.x, log_y ? std::log10(p.y) : p.y};
    }

    agg::point_d inverse(agg::point_d p) const {
        return {log_x ? from_log(p.x) : p.x, log_y ? from_log(p.y) : p.y};
    }

    agg::rect_d forward_bounds(const agg::rect_d& r) const {
        const auto lo = forward({r.x1, r.y1}), hi = forward({r.x2, r.y2});
        return {lo.x, lo.y, hi.x, hi.y};
    }

    agg::rect_d inverse_bounds(const agg::rect_d& r) const {
        const auto lo = inverse({r.x1, r.y1}), hi = inverse({r.x2, r.y2});
        return {lo.x, lo.y, hi.x, hi.y};
    }

    static double from_log(double value) {
        constexpr double maximum = std::numeric_limits<double>::max();
        static const double last = std::log10(maximum);
        return value == last ? maximum : std::pow(10.0, value);
    }
};

// Local placement precedes the axis mapping; the remaining affine maps axis
// coordinates to logical output coordinates. For linear plots these compose.
struct plot_projection {
    agg::trans_affine to_data;
    axis_scales scales;
    agg::trans_affine to_screen;

    plot_projection(const agg::trans_affine& m = {}, axis_scales s = {}) :
        scales(s), to_screen(m) {}

    plot_projection placed(const agg::trans_affine& placement) const {
        auto result = *this;
        if (scales.logarithmic()) {
            result.to_data = placement;
            result.to_data.multiply(to_data);
        } else {
            result.to_screen = placement;
            result.to_screen.multiply(to_screen);
        }
        return result;
    }

    bool transform(double* x, double* y) const {
        if (scales.logarithmic()) {
            if (!to_valid_data(x, y)) {
                return false;
            }
            return data_to_screen(x, y);
        }
        to_screen.transform(x, y);
        return std::isfinite(*x) && std::isfinite(*y);
    }

    bool to_valid_data(double* x, double* y) const {
        to_data.transform(x, y);
        return scales.accepts(*x, *y);
    }

    // The caller has already validated and placed the point in data units.
    bool data_to_screen(double* x, double* y) const {
        const auto p = scales.forward({*x, *y});
        *x = p.x;
        *y = p.y;
        to_screen.transform(x, y);
        return std::isfinite(*x) && std::isfinite(*y);
    }

    bool include_sample(opt_rect<double>& bounds, double x, double y) const {
        if (!to_valid_data(&x, &y)) {
            return false;
        }
        bounds.add<rect_union>(agg::rect_d(x, y, x, y));
        return true;
    }
};

template <class Source>
class projected_path {
public:
    explicit projected_path(Source& source) : m_source(source) {}

    const plot_projection& projection() const { return m_projection; }
    void set_projection(const plot_projection& projection) { m_projection = projection; }

    void rewind(unsigned id) {
        m_source.rewind(id);
        m_gap = false;
        m_broken = false;
        m_started = false;
    }

    unsigned vertex(double* x, double* y) {
        for (;;) {
            const unsigned cmd = m_source.vertex(x, y);
            if (!m_projection.scales.logarithmic()) {
                if (agg::is_vertex(cmd)) {
                    m_projection.to_screen.transform(x, y);
                }
                return cmd;
            }
            if (agg::is_end_poly(cmd)) {
                if (!m_started) {
                    continue;
                }
                return m_broken ? unsigned(agg::path_cmd_end_poly) : cmd;
            }
            if (!agg::is_vertex(cmd)) {
                return cmd;
            }
            if (agg::is_move_to(cmd)) {
                m_broken = false;
                m_started = false;
            }
            if (!m_projection.transform(x, y)) {
                m_gap = m_broken = true;
                continue;
            }
            const bool start = !m_started || m_gap;
            m_started = true;
            m_gap = false;
            return start ? unsigned(agg::path_cmd_move_to) : cmd;
        }
    }

private:
    Source& m_source;
    plot_projection m_projection;
    bool m_gap = false, m_broken = false, m_started = false;
};
