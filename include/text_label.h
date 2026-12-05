#pragma once

#include "agg_trans_affine.h"
#include "agg_conv_transform.h"
#include "agg_conv_stroke.h"
#include "agg_conv_curve.h"
#include "agg_renderer_scanline.h"
#include "agg_font_freetype.h"

#include "canvas_object.h"

struct grid_fit_y_only {
    static void adjust(double& x, double& y) {
        y = round(y);
    }
};

typedef grid_fit_y_only grid_fit;

class text_label
{
    enum { scale_x = 100 };

    typedef agg::font_engine_freetype_int32::path_adaptor_type path_adaptor_type;

    str m_text_buf;

    double m_width;
    double m_font_height;
    double m_font_width;

    unsigned m_pos;
    double m_x, m_y;
    double m_advance_x, m_advance_y;

    const agg::trans_affine* m_model_mtx;
    agg::trans_affine m_text_mtx;
    path_adaptor_type m_path;
    agg::conv_curve<path_adaptor_type> m_text_curve;
    agg::conv_transform<agg::conv_curve<path_adaptor_type>> m_text_trans;
    bool m_glyph_ready = false;

public:
    text_label(const char* text, double size):
        m_text_buf(text), m_font_height(size), m_font_width(size),
        m_model_mtx(&identity_matrix),
        m_text_curve(m_path), m_text_trans(m_text_curve, m_text_mtx)
    {
        update_font_size();
        m_width = get_text_width();
    }

    void model_mtx(const agg::trans_affine& m) {
        m_model_mtx = &m;
    }

    void font_size(double height, double width)
    {
        m_font_height = height;
        m_font_width = width;
    }

    const str& text() const {
        return m_text_buf;
    }

    double size() const { return m_font_width; }

    bool load_glyph()
    {
        m_x += m_advance_x;
        m_y += m_advance_y;

        if (m_pos >= m_text_buf.len())
            return false;

        char c = m_text_buf[m_pos];
        auto& font = graphics::font_manager();
        const agg::glyph_cache *glyph = font.glyph(c);
        font.add_kerning(&m_x, &m_y);

        if(glyph && glyph->data_type == agg::glyph_data_outline)
        {
            m_path.init(glyph->data, glyph->data_size, 0, 0, 1.0);
            agg::trans_affine& m = m_text_mtx;

            m.tx = m_x / scale_x;
            m.ty = m_y;
            m_model_mtx->transform(&m.tx, &m.ty);

            if (fabs(m.sx * m.sy) > fabs(m.shx * m.shy))
                grid_fit::adjust(m.tx, m.ty);
            else
                grid_fit::adjust(m.ty, m.tx);

            m_advance_x = glyph->advance_x;
            m_advance_y = glyph->advance_y;

            return true;
        }

        return false;
    }

    static constexpr double baseline_offset = 0.86;

    void rewind(double hjustif, double vjustif)
    {
        m_x = scale_x * (- hjustif * m_width);
        m_y = -baseline_offset * vjustif * m_font_height;
        m_advance_x = 0;
        m_advance_y = 0;
        m_pos = 0;

        m_text_mtx = (*m_model_mtx);
        agg::trans_affine_scaling scale_mtx(1.0 / double(scale_x), 1.0);
        trans_affine_compose (m_text_mtx, scale_mtx);

        update_font_size();
        m_glyph_ready = load_glyph();
    }

    unsigned vertex(double* x, double* y)
    {
        if (!m_glyph_ready) {
            return agg::path_cmd_stop;
        }
        unsigned cmd = m_text_trans.vertex(x, y);
        if (agg::is_stop(cmd))
        {
            m_pos++;
            m_glyph_ready = load_glyph();
            if (m_glyph_ready) {
                return vertex(x, y);
            }
            return agg::path_cmd_stop;
        }
        return cmd;
    }

    void approximation_scale(double as) {
        m_text_curve.approximation_scale(as);
    }

    double get_text_height() const {
        return m_font_height;
    }

    double get_text_width()
    {
        unsigned text_length = m_text_buf.len();
        double x = 0, y = 0;

        const char* text = m_text_buf.cstr();
        auto& font = graphics::font_manager();
        for (const char* p = text; p < text + text_length; p++)
        {
            const agg::glyph_cache* glyph = font.glyph(*p);

            if (glyph)
            {
                font.add_kerning(&x, &y);
                x += glyph->advance_x;
            }
        }

        return x / double(scale_x);
    }

private:
    void update_font_size()
    {
        auto& font = graphics::font_engine();
        font.height(m_font_height);
        font.width(m_font_width * scale_x);
    }
};
