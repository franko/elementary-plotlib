#pragma once

#include "agg_conv_curve.h"

#include "canvas_path.h"

class elem_curve : public elem_path_base {
public:
    elem_curve() : m_path_curve(m_path), m_path_scaling(m_path_curve) { }

    void apply_transform(const agg::trans_affine& m, double as) override {
        m_projection = plot_projection(m);
        m_path_scaling.set_projection(m_projection);
        m_path_curve.approximation_scale(as * m.scale());
        m_visible = true;
    }

    bool apply_projection(const plot_projection& projection) override {
        m_projection = projection;
        m_path_scaling.set_projection(projection);
        // Sample the source Bézier first, then connect projected samples.
        m_path_curve.approximation_scale(log_curve_scale);
        m_visible = can_sample();
        return true;
    }

    opt_rect<double> model_bounds(const plot_projection& projection) override {
        if (!can_sample()) {
            return {};
        }
        agg::conv_curve<agg::path_storage> curve(m_path);
        curve.approximation_scale(log_curve_scale);
        return sample_bounds(curve, projection);
    }

    bool can_fill_projected(const plot_projection& projection) override {
        if (!m_visible) {
            return false;
        }
        bool complete = true;
        sample_bounds(m_path_curve, projection, &complete);
        return complete;
    }

    void rewind(unsigned path_id) override {
        m_path_scaling.rewind(path_id);
    }

    unsigned vertex(double* x, double* y) override {
        return m_visible ? m_path_scaling.vertex(x, y) : unsigned(agg::path_cmd_stop);
    }

    elem_object *copy() const override {
        auto new_object = std::make_unique<elem_curve>();
        vertex_source_copy(new_object->m_path, m_path);
        new_object->m_projection = m_projection;
        new_object->m_path_scaling.set_projection(m_projection);
        new_object->m_visible = m_visible;
        new_object->m_path_curve.approximation_method(m_path_curve.approximation_method());
        new_object->m_path_curve.approximation_scale(m_path_curve.approximation_scale());
        new_object->m_path_curve.angle_tolerance(m_path_curve.angle_tolerance());
        new_object->m_path_curve.cusp_limit(m_path_curve.cusp_limit());
        return new_object.release();
    }

private:
    bool can_sample() const {
        // AGG's recursive curve flattener requires finite control and end
        // points. Plain lines can still use nonfinite samples as gaps.
        bool has_curve = false, finite = true;
        for (unsigned i = 0; i < m_path.total_vertices(); ++i) {
            double x, y;
            const unsigned cmd = m_path.vertex(i, &x, &y);
            has_curve |= agg::is_curve(cmd);
            finite &= !agg::is_vertex(cmd) || (std::isfinite(x) && std::isfinite(y));
            if (has_curve && !finite) {
                return false;
            }
        }
        return true;
    }

    static constexpr double log_curve_scale = 4.0;
    agg::conv_curve<agg::path_storage> m_path_curve;
    plot_projection m_projection;
    projected_path<agg::conv_curve<agg::path_storage>> m_path_scaling;
    bool m_visible = true;
};
