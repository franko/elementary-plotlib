#pragma once

#include "agg_conv_curve.h"
#include "agg_conv_transform.h"

#include "canvas_path.h"

class elem_curve : public elem_path_base {
public:
    elem_curve() : m_path_curve(m_path), m_path_scaling(m_path_curve, m_matrix) { }

    void apply_transform(const agg::trans_affine& m, double as) override {
        m_matrix = m;
        select_path(false);
        m_path_curve.approximation_scale(as * m.scale());
        m_complete = true;
    }

    bool apply_projection(const plot_projection& projection) override {
        if (!projection.scales.logarithmic()) {
            apply_transform(projection.to_screen, 1.0);
            return true;
        }
        // Projected controls are already in screen coordinates.
        m_projected_path.remove_all();
        m_complete = project_segments(projection, &m_projected_path).complete;
        m_matrix.reset();
        select_path(true);
        m_path_curve.approximation_scale(1.0);
        return true;
    }

    opt_rect<double> model_bounds(const plot_projection& projection) override {
        return project_segments(projection).bounds;
    }

    bool can_fill_projected() override {
        return m_complete;
    }

    void rewind(unsigned path_id) override {
        m_path_scaling.rewind(path_id);
    }

    unsigned vertex(double* x, double* y) override {
        return m_path_scaling.vertex(x, y);
    }

    elem_object *copy() const override {
        auto new_object = std::make_unique<elem_curve>();
        vertex_source_copy(new_object->m_path, m_path);
        new_object->m_matrix = m_matrix;
        new_object->m_complete = m_complete;
        if (m_projected) {
            vertex_source_copy(new_object->m_projected_path, m_projected_path);
            new_object->select_path(true);
        }
        new_object->m_path_curve.approximation_method(m_path_curve.approximation_method());
        new_object->m_path_curve.approximation_scale(m_path_curve.approximation_scale());
        new_object->m_path_curve.angle_tolerance(m_path_curve.angle_tolerance());
        new_object->m_path_curve.cusp_limit(m_path_curve.cusp_limit());
        return new_object.release();
    }

private:
    void select_path(bool projected) {
        m_projected = projected;
        m_path_curve.attach(projected ? m_projected_path : m_path);
    }

    struct segment_result {
        opt_rect<double> bounds;
        bool complete = true;
    };

    struct projected_point {
        double x, y;
        bool valid;
    };

    segment_result project_segments(const plot_projection& projection,
                                    agg::path_storage* output = nullptr) const {
        segment_result result;
        bool have_start = false, started = false, broken = false;
        const auto point = [&](double x, double y) {
            const bool valid = output ? projection.transform(&x, &y)
                                      : projection.to_valid_data(&x, &y);
            return projected_point{x, y, valid};
        };
        const auto emit = [&](const projected_point& p, unsigned cmd) {
            if (output) output->vertices().add_vertex(p.x, p.y, cmd);
            else result.bounds.add<rect_union>(agg::rect_d(p.x, p.y, p.x, p.y));
        };
        const auto gap = [&] { result.complete = false; broken = true; };

        // Do not send partial curve commands to AGG: the controls and endpoint
        // form one segment, and only accepted controls contribute to bounds.
        for (unsigned i = 0; i < m_path.total_vertices();) {
            double x, y;
            const unsigned cmd = m_path.vertex(i++, &x, &y);
            if (agg::is_stop(cmd)) break;
            if (agg::is_end_poly(cmd)) {
                if (output && started) output->end_poly(broken ? agg::path_flags_none : cmd & agg::path_flags_mask);
                have_start = started = false;
                continue;
            }
            if (agg::is_curve(cmd)) {
                const unsigned count = agg::is_curve3(cmd) ? 2 : 3;
                projected_point vertices[3];
                vertices[0] = point(x, y);
                unsigned n = 1;
                for (; n < count && i < m_path.total_vertices(); ++n) {
                    double vx, vy;
                    if (m_path.vertex(i, &vx, &vy) != cmd) break;
                    ++i;
                    vertices[n] = point(vx, vy);
                }
                if (n != count) {
                    gap(); have_start = false;
                    continue;
                }
                const auto& end = vertices[count - 1];
                bool accepted = have_start;
                for (unsigned j = 0; j < count; ++j) accepted &= vertices[j].valid;
                if (accepted) {
                    for (unsigned j = 0; j < count; ++j) emit(vertices[j], cmd);
                } else {
                    gap();
                    if (end.valid) { emit(end, agg::path_cmd_move_to); started = true; }
                }
                have_start = end.valid;
                continue;
            }
            if (!agg::is_vertex(cmd)) continue;
            const auto p = point(x, y);
            if (agg::is_move_to(cmd)) {
                have_start = started = broken = false;
            }
            if (!p.valid) {
                gap(); have_start = false;
                continue;
            }
            emit(p, have_start && !agg::is_move_to(cmd) ? cmd : unsigned(agg::path_cmd_move_to));
            have_start = started = true;
        }
        return result;
    }

    agg::path_storage m_projected_path;
    agg::trans_affine m_matrix;
    agg::conv_curve<agg::path_storage> m_path_curve;
    agg::conv_transform<agg::conv_curve<agg::path_storage>> m_path_scaling;
    bool m_projected = false;
    bool m_complete = true;
};
