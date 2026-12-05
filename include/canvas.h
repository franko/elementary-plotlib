#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <cmath>

#include "pixel_fmt.h"
#include "canvas_object.h"

#include "agg_basics.h"
#include "agg_rendering_buffer.h"
#include "agg_renderer_primitives.h"
#include "agg_rasterizer_outline.h"
#include "agg_rasterizer_scanline_aa.h"
#include "agg_scanline_u.h"
#include "agg_renderer_scanline.h"
#include "agg_trans_viewport.h"
#include "agg_conv_stroke.h"
#include "agg_conv_clip_polyline.h"

template <class Pixel>
class renderer_gray_aa
{
public:
    static constexpr int raster_x_scale = 1;

    renderer_gray_aa(agg::rendering_buffer& ren_buf, agg::rgba8 bg_color):
        pixel_buffer(ren_buf), renderer_base(pixel_buffer), m_ren_solid(renderer_base),
        m_bgcol(bg_color)
    { }

    typedef Pixel pixfmt_type;

    double width()  const {
        return pixel_buffer.width();
    };
    double height() const {
        return pixel_buffer.height();
    };

    template <class Rasterizer, class VertexSource>
    static void add_path(Rasterizer& ras, VertexSource& vs)
    {
        ras.add_path(vs);
    }

    void color(agg::rgba8 c) {
        m_ren_solid.color(c);
    }

    void clear(agg::rgba8 c) {
        renderer_base.clear(c);
    }

    void clear_box(const agg::rect_base<int>& r)
    {
        for (int y = r.y1; y < r.y2; y++)
            renderer_base.copy_hline(r.x1, y, r.x2 - 1, m_bgcol);
    }

    void clip_box(const agg::rect_base<int>& clip)
    {
        renderer_base.clip_box_naked(clip.x1, clip.y1, clip.x2 - 1, clip.y2 - 1);
    }

    template <class Rasterizer, class Scanline>
    void render_scanlines(Rasterizer& ras, Scanline& sl)
    {
        agg::render_scanlines(ras, sl, m_ren_solid);
    }

    Pixel pixel_buffer;
    agg::renderer_base<Pixel> renderer_base;

private:
    agg::renderer_scanline_aa_solid<agg::renderer_base<Pixel> > m_ren_solid;
    agg::rgba8 m_bgcol;
};

template <class Pixel, class PixelNoSub>
class renderer_subpixel_aa
{
    enum { subpixel_scale = 3 };

    struct subpixel_scale_trans
    {
        void transform(double* x, double* y) const {
            *x = subpixel_scale * (*x);
        }
    };

public:
    static constexpr int raster_x_scale = subpixel_scale;

    renderer_subpixel_aa(agg::rendering_buffer& ren_buf, agg::rgba8 bg_color):
        pixel_buffer(ren_buf), renderer_base(pixel_buffer),
        m_pixbuf(ren_buf), m_ren_base(m_pixbuf), m_ren_solid(m_ren_base),
        m_bgcol(bg_color)
    { }

    typedef Pixel pixfmt_type;

    double width()  const {
        return m_pixbuf.width() / subpixel_scale;
    };
    double height() const {
        return m_pixbuf.height();
    };

    void clear(agg::rgba8 c) {
        m_ren_base.clear(c);
    }

    void clear_box(const agg::rect_base<int>& r)
    {
        int x1 = subpixel_scale * r.x1, x2 = subpixel_scale * r.x2;
        for (int y = r.y1; y < r.y2; y++)
            m_ren_base.copy_hline(x1, y, x2 - 1, m_bgcol);
    }

    void clip_box(const agg::rect_base<int>& clip)
    {
        int x1 = subpixel_scale * clip.x1, x2 = subpixel_scale * clip.x2;
        m_ren_base.clip_box_naked(x1, clip.y1, x2 - 1, clip.y2 - 1);
        renderer_base.clip_box_naked(clip.x1, clip.y1, clip.x2 - 1, clip.y2 - 1);
    }

    template <class Rasterizer, class VertexSource>
    static void add_path(Rasterizer& ras, VertexSource& vs)
    {
        subpixel_scale_trans tr;
        agg::conv_transform<VertexSource, subpixel_scale_trans> scaled_vs(vs, tr);
        ras.add_path(scaled_vs);
    }

    void color(agg::rgba8 c) {
        m_ren_solid.color(c);
    }

    template <class Rasterizer, class Scanline>
    void render_scanlines(Rasterizer& ras, Scanline& sl)
    {
        agg::render_scanlines(ras, sl, m_ren_solid);
    }

    PixelNoSub pixel_buffer;
    agg::renderer_base<PixelNoSub> renderer_base;

private:
    pixfmt_type m_pixbuf;
    agg::renderer_base<pixfmt_type> m_ren_base;
    agg::renderer_scanline_aa_solid<agg::renderer_base<pixfmt_type> > m_ren_solid;
    agg::rgba8 m_bgcol;
};

template <class Renderer, class PixelNoSub>
class canvas_gen : public Renderer {

    typedef typename Renderer::pixfmt_type pixfmt_type;

    enum { line_width = 120 };

    // Clip scaled geometry before quantizing it to AGG's fixed-point pixels.
    // Under deep zoom, even ordinary offscreen vertices can exceed that range.
    agg::rasterizer_scanline_aa<agg::rasterizer_sl_clip_dbl> ras, ras_bin;
    agg::scanline_u8 sl;

public:
    canvas_gen(agg::rendering_buffer& ren_buf, agg::rgba8 bgcol):
        canvas_gen(ren_buf, 1, 1, bgcol)
    { }

    canvas_gen(agg::rendering_buffer& ren_buf, double hidpi_x, double hidpi_y, agg::rgba8 bgcol):
        Renderer(ren_buf, bgcol), m_hidpi_scale_x(hidpi_x), m_hidpi_scale_y(hidpi_y)
    {
        reset_clipping();
    }

    template <typename Rect>
    Rect hidpi_scaled_rect(const Rect& r) {
        return {int(std::lround(r.x1 * m_hidpi_scale_x)), int(std::lround(r.y1 * m_hidpi_scale_y)),
                int(std::lround(r.x2 * m_hidpi_scale_x)), int(std::lround(r.y2 * m_hidpi_scale_y))};
    }

    void clear_logical_area(const agg::rect_i& r)
    {
        const auto pixels = hidpi_scaled_rect(r);
        if (pixels.x1 < pixels.x2 && pixels.y1 < pixels.y2) {
            this->clear_box(pixels);
        }
    }

    void draw(elem_object& vs, agg::rgba8 c)
    {
        if (has_hidpi_scaling()) {
            agg::trans_affine_scaling hidpi_scale_m(m_hidpi_scale_x, m_hidpi_scale_y);
            agg::conv_transform<elem_object> scaled_vs(vs, hidpi_scale_m);
            this->add_path(this->ras, scaled_vs);
        } else {
            this->add_path(this->ras, vs);
        }
        this->color(c);
        this->render_scanlines(this->ras, this->sl);
    }

    void draw_noaa(elem_object& vs, agg::rgba8 c)
    {
        agg::renderer_scanline_bin_solid<agg::renderer_base<PixelNoSub>>
            ren_bin(Renderer::renderer_base);
        agg::scanline_bin sl_bin;
        ren_bin.color(c);
        if (has_hidpi_scaling()) {
            agg::trans_affine_scaling hidpi_scale_m(m_hidpi_scale_x, m_hidpi_scale_y);
            agg::conv_transform<elem_object> scaled_vs(vs, hidpi_scale_m);
            ras_bin.add_path(scaled_vs);
        } else {
            ras_bin.add_path(vs);
        }
        agg::render_scanlines(ras_bin, sl_bin, ren_bin);
    }

    void draw_outline_noaa(elem_object& vs, agg::rgba8 c)
    {
        typedef agg::renderer_primitives<agg::renderer_base<PixelNoSub>> renderer_prim;
        renderer_prim ren_prim(Renderer::renderer_base);
        agg::rasterizer_outline<renderer_prim> ras_outline(ren_prim);
        ren_prim.line_color(c);
        agg::trans_affine_scaling hidpi_scale_m(m_hidpi_scale_x, m_hidpi_scale_y);
        agg::conv_transform<elem_object> scaled_vs(vs, hidpi_scale_m);
        agg::conv_clip_polyline<decltype(scaled_vs)> clipped(scaled_vs);
        clipped.clip_box(m_clip.x1, m_clip.y1, m_clip.x2, m_clip.y2);
        ras_outline.add_path(clipped);
    }

    bool has_hidpi_scaling() const {
        return (m_hidpi_scale_x != 1) || (m_hidpi_scale_y != 1);
    }

    void get_logical_size(int& width, int& height) const {
        width = std::lround(this->width() / m_hidpi_scale_x);
        height = std::lround(this->height() / m_hidpi_scale_y);
    }

    void clip_logical_area(const agg::rect_i& r) {
        auto clip = this->hidpi_scaled_rect(r);
        if (!clip.clip(buffer_bounds())) {
            clip = {0, 0, 0, 0};
        }
        set_pixel_clip(clip);
    }

    void reset_clipping() {
        set_pixel_clip(buffer_bounds());
    }

private:
    agg::rect_i buffer_bounds() const {
        return {0, 0, int(this->width()), int(this->height())};
    }

    void set_pixel_clip(const agg::rect_i& r) {
        m_clip = r;
        this->clip_box(r);
        const int xs = Renderer::raster_x_scale;
        ras.clip_box(double(xs) * r.x1, r.y1, double(xs) * r.x2, r.y2);
        ras_bin.clip_box(r.x1, r.y1, r.x2, r.y2);
    }

    agg::rect_i m_clip;
    const double m_hidpi_scale_x, m_hidpi_scale_y;
};

struct virtual_canvas {
    virtual void draw(elem_object& vs, agg::rgba8 c) = 0;
    virtual void draw_outline_noaa(elem_object& vs, agg::rgba8 c) = 0;
    virtual void draw_noaa(elem_object& vs, agg::rgba8 c) = 0;
    virtual void clip_logical_area(const agg::rect_base<int>& clip) = 0;
    virtual void reset_clipping() = 0;
    virtual ~virtual_canvas() { }
};

#ifdef DISABLE_SUBPIXEL_AA
typedef canvas_gen<renderer_gray_aa<pixel_type>, pixel_type> canvas;
#else
typedef canvas_gen<renderer_subpixel_aa<pixel_lcd_type, pixel_type>, pixel_type> canvas;
#endif
