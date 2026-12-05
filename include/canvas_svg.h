#pragma once

#include <stdio.h>

#include <agg_trans_affine.h>
#include <agg_color_rgba.h>

#include "defs.h"
#include "strpp.h"
#include "canvas_object.h"
#include "draw_svg.h"

static const char *svg_header =                                                \
        "<?xml version=\"1.0\" standalone=\"no\"?>\n"                                \
        "<svg\n"                                                                \
        "   xmlns=\"http://www.w3.org/2000/svg\"\n"                                \
        "   version=\"1.1\"\n"                                                \
        "   width=\"%g\"\n"                                                        \
        "   height=\"%g\"\n"                                                        \
        "   font-family=\"Helvetica\">\n";

static const char *svg_end = "</svg>\n";

class canvas_svg {
public:
    canvas_svg(FILE *f, double height):
        m_output(f), m_height(height), m_current_id(0)  { }

    void clip_logical_area(const agg::rect_i& clip);
    void reset_clipping();

    template <class VertexSource>
    void draw(VertexSource& vs, agg::rgba8 c)
    {
        str path;
        svg_coords_from_vs(&vs, path, m_height);
        str s = svg_fill_path(path, m_current_id++, c);
        writeln(m_output, s, "   ");
    }

    template <class VertexSource>
    void draw_outline(VertexSource& vs, agg::rgba8 c)
    {
        str path;
        svg_coords_from_vs(&vs, path, m_height);
        str s = svg_stroke_path(path, default_stroke_width, m_current_id++, c);
        writeln(m_output, s, "   ");
    }

    template <class VertexSource>
    void draw_outline_noaa(VertexSource& vs, agg::rgba8 c)
    {
        this->draw_outline(vs, c);
    }

    template <class VertexSource>
    void draw_noaa(VertexSource& vs, agg::rgba8 c) {
        this->draw(vs, c);
    }

    void write_header(double w, double h) {
        fprintf(m_output, svg_header, w, h);
    }
    void write_end() {
        reset_clipping();
        fputs(svg_end, m_output);
    }

    void write_group_header(const char* id) {
        fprintf(m_output, "<g id=\"%s\">\n", id);
    }

    void write_group_end(const char* id) {
        fprintf(m_output, "</g>\n");
    }

    static void writeln(FILE* f, str& s, const char* indent = 0) {
        if (str_is_null(&s))
            return;
        if (indent)
            fputs(indent, f);
        fprintf(f, "%s\n", s.cstr());
    }

    enum { default_stroke_width = 1 };

private:
    FILE *m_output;
    double m_height;
    int m_current_id;
    bool m_clipped = false;
};

template <> void canvas_svg::draw<elem_object>(elem_object& vs, agg::rgba8 c);
template <> void canvas_svg::draw_outline<elem_object>(elem_object& vs, agg::rgba8 c);
