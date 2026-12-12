
/* elem_object.h
 *
 * Copyright (C) 2009, 2010 Francesco Abbate
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#pragma once

#include <cstring>
#include <memory>
#include <stdexcept>

#include "agg_trans_affine.h"
#include "agg_bounding_rect.h"
#include "agg_conv_transform.h"
#include "agg_rendering_buffer.h"
#include "agg_scanline_u.h"
#include "agg_rasterizer_scanline_aa.h"
#include "agg_ellipse.h"

#include "resource-manager.h"
#include "pixel_fmt.h"
#include "plot_projection.h"
#include "draw_svg.h"
#include "utils.h"
#include "strpp.h"

struct vertex_source {
    virtual void rewind(unsigned path_id) = 0;
    virtual unsigned vertex(double* x, double* y) = 0;
    virtual ~vertex_source() { }
};

/* Meant to copy a path_base<VertexStorage> instance as declared in
   agg_path_storage.h. */
template <typename PathStorage>
void path_base_copy(PathStorage& dest, const PathStorage& source) {
    const auto& source_vertices = source.vertices();
    auto& dest_vertices = dest.vertices();
    dest_vertices = source_vertices;
}

template <typename VertexSource>
void vertex_source_copy(VertexSource& dest, const VertexSource& source) {
    path_base_copy(dest, source);
}

/* As agg:ellipse is used as a VertexSource somewhere so we need to provide a
   function specialization. The agg::ellipse cannot be copied using public
   methods or constructors but since it is a POD object we can use memcpy. */
template <>
inline void vertex_source_copy<agg::ellipse>(agg::ellipse& dest, const agg::ellipse& source) {
    memcpy(&dest, &source, sizeof(agg::ellipse));
}

// Scalable Graphics Object
class elem_object : public vertex_source {
public:
    virtual void apply_projection(const plot_projection& projection, double approximation = 1.0) = 0;
    virtual void bounding_box(double *x1, double *y1, double *x2, double *y2) = 0;

    virtual opt_rect<double> model_bounds(const plot_projection& projection) {
        agg::rect_d r;
        bounding_box(&r.x1, &r.y1, &r.x2, &r.y2);
        opt_rect<double> result;
        if (r.is_valid()) {
            projection.include_sample(result, r.x1, r.y1);
            projection.include_sample(result, r.x1, r.y2);
            projection.include_sample(result, r.x2, r.y1);
            projection.include_sample(result, r.x2, r.y2);
        }
        return result;
    }

    virtual bool can_fill_projected() { return true; }

    virtual bool affine_compose(agg::trans_affine& m) {
        return false;
    }

    virtual str write_svg(int id, agg::rgba8 c, double h) {
        str path;
        svg_property_list* ls = this->svg_path(path, h);
        str s = svg_fill_path(path, id, c, ls);
        svg_property_list::free(ls);
        return s;
    }

    virtual svg_property_list* svg_path(str& s, double h) {
        svg_coords_from_vs(this, s, h);
        return 0;
    }

    // Return an independently owned object, or throw if cloning is unsupported.
    virtual elem_object *copy() const = 0;
    virtual ~elem_object() { }
};

struct approx_scale {
    template <class T> static void approximation_scale(T& obj, double as)
    {
        obj.approximation_scale(as);
    }
};

struct no_approx_scale {
    template <class T> static void approximation_scale(T& obj, double as) { }
};

template <class VertexSource, class ApproxManager=no_approx_scale>
class elem_object_gen : public elem_object {
protected:
    VertexSource m_base;
    projected_path<VertexSource> m_path{m_base};

public:
    elem_object_gen(): m_base() {}

    template <class InitType> elem_object_gen(InitType& i) : m_base(i) { }

    template <class InitType1, class InitType2>
    elem_object_gen(InitType1& i1, InitType2& i2) : m_base(i1, i2) { }

    void rewind(unsigned path_id) override {
        m_path.rewind(path_id);
    }
    unsigned vertex(double* x, double* y) override {
        return m_path.vertex(x, y);
    }

    void apply_projection(const plot_projection& projection, double as = 1.0) override {
        m_path.set_projection(projection);
        ApproxManager::approximation_scale(m_base, as);
    }

    void bounding_box(double *x1, double *y1, double *x2, double *y2) override {
        agg::bounding_rect_single(m_base, 0, x1, y1, x2, y2);
    }

    void copy_content(elem_object_gen& dest) const {
        vertex_source_copy(dest.m_base, this->m_base);
        dest.m_path.set_projection(m_path.projection());
    }

    elem_object *copy() const override {
        auto new_object = std::make_unique<elem_object_gen>();
        copy_content(*new_object);
        return new_object.release();
    }

    const VertexSource& self() const {
        return m_base;
    };
    VertexSource& self()       {
        return m_base;
    };
};

/* this class does create an elem_object obtained combining an an AGG
   transformation like conv_stroke, conv_dash or any other transform
   with a elem_object source. This adapter implements therefore the
   virtual methods from the elem_object abstract class */
template <class ConvType, class ApproxManager>
class sg_adapter : public elem_object {
protected:
    ConvType m_output;
    elem_object* m_source;

public:
    sg_adapter(elem_object* src): m_output(*src), m_source(src) { }

    template <class InitType>
    sg_adapter(elem_object* src, InitType& val): m_output(*src, val), m_source(src)
    { }

    virtual ~sg_adapter() { }

    void rewind(unsigned path_id) override {
        m_output.rewind(path_id);
    }
    unsigned vertex(double* x, double* y) override {
        return m_output.vertex(x, y);
    }

    void apply_projection(const plot_projection& projection, double as = 1.0) override {
        ApproxManager::approximation_scale(m_output, as);
        m_source->apply_projection(projection, as);
    }

    void bounding_box(double *x1, double *y1, double *x2, double *y2) override {
        this->m_source->bounding_box(x1, y1, x2, y2);
    }

    const ConvType& self() const {
        return m_output;
    };

    elem_object *copy() const override {
        throw std::logic_error("copy is not supported by this graphics adapter");
    }

    ConvType& self()       {
        return m_output;
    };
};

/* This class add a scaling transformation to an object. The scaling
   transfomation is an affine transform that adapt to the size of the
   canvas where the object is drawn. */
template <class ResourceManager = manage_owner>
class elem_object_scaling : public elem_object
{
    elem_object* m_source;
    projected_path<elem_object> m_trans;

public:
    elem_object_scaling(elem_object* src):
        m_source(src), m_trans(*m_source)
    {
        ResourceManager::acquire(m_source);
    }

    ~elem_object_scaling() override {
        ResourceManager::dispose(m_source);
    }

    void rewind(unsigned path_id) override {
        m_trans.rewind(path_id);
    }
    unsigned vertex(double* x, double* y) override {
        return m_trans.vertex(x, y);
    }

    void apply_projection(const plot_projection& projection, double as = 1.0) override {
        m_trans.set_projection(projection);
        // This adapter projects the finished geometry, not its individual stages.
        const double scale = projection.scales.logarithmic() ? 1.0 : projection.to_screen.scale();
        m_source->apply_projection({}, as * scale);
    }

    void bounding_box(double *x1, double *y1, double *x2, double *y2) override {
        agg::bounding_rect_single (*m_source, 0, x1, y1, x2, y2);
    }

    elem_object *copy() const override {
        std::unique_ptr<elem_object> new_source(m_source->copy());
        auto new_object = std::make_unique<elem_object_scaling>(new_source.get());
        new_source.release();
        new_object->m_trans.set_projection(m_trans.projection());
        return new_object.release();
    }
};

template <>
inline elem_object* elem_object_scaling<manage_not_owner>::copy() const {
    throw std::logic_error("copy is not supported by borrowed scaling adapters");
}
