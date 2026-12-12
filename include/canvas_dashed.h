#pragma once

#include "agg_array.h"
#include "agg_conv_transform.h"
#include "agg_conv_dash.h"

#include "canvas_path.h"

class elem_dashed : public elem_path {
public:
    elem_dashed() : elem_path(), m_path_dash(m_path_scaling), m_svg_dash_array(16) { }

    void rewind(unsigned path_id) override {
        m_path_dash.rewind(path_id);
    }

    unsigned vertex(double* x, double* y) override {
        return m_path_dash.vertex(x, y);
    }

    void add_dash(double a, double b) {
        m_path_dash.add_dash(a, b);
        m_dash_lengths.add(a);
        m_dash_lengths.add(b);
        m_svg_dash_array.append("", ',');
        m_svg_dash_array.printf_add("%g,%g", a, b);
    }

    svg_property_list* svg_path(str& s, double h) override {
        svg_coords_from_vs(&m_path_scaling, s, h);
        svg_property_item item(stroke_dasharray, m_svg_dash_array.cstr());
        return new svg_property_list(item, nullptr);
    }

    elem_object *copy() const override {
        auto new_object = std::make_unique<elem_dashed>();
        vertex_source_copy(new_object->m_path, m_path);
        new_object->apply_projection(m_path_scaling.projection());
        new_object->m_dash_lengths = m_dash_lengths;
        new_object->m_svg_dash_array = m_svg_dash_array;
        for (unsigned k = 0; k < m_dash_lengths.size(); k += 2) {
            double a = m_dash_lengths[k], b = m_dash_lengths[k + 1];
            new_object->m_path_dash.add_dash(a, b);
        }
        return new_object.release();
    }

protected:
    agg::conv_dash<projected_path<agg::path_storage>> m_path_dash;
    agg::pod_bvector<double> m_dash_lengths;
    str m_svg_dash_array;
};
