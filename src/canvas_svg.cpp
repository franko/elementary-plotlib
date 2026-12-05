#include "canvas_svg.h"

#include <algorithm>

void canvas_svg::clip_logical_area(const agg::rect_i& clip)
{
    reset_clipping();
    const double y = svg_y_coord(clip.y2, m_height);
    const int width = std::max(0, clip.x2 - clip.x1);
    const int height = std::max(0, clip.y2 - clip.y1);
    // Clip with a nested viewport while keeping the parent coordinates.
    fprintf(m_output, "   <svg x=\"%i\" y=\"%g\" width=\"%i\" height=\"%i\" "
                      "viewBox=\"%i %g %i %i\" overflow=\"hidden\">\n",
            clip.x1, y, width, height, clip.x1, y, width, height);
    m_clipped = true;
}

void canvas_svg::reset_clipping()
{
    if (m_clipped) {
        fputs("   </svg>\n", m_output);
        m_clipped = false;
    }
}

template <>
void canvas_svg::draw<elem_object>(elem_object& vs, agg::rgba8 c)
{
    int id = m_current_id ++;
    str s = vs.write_svg(id, c, m_height);
    canvas_svg::writeln(m_output, s, "   ");
}

template <>
void canvas_svg::draw_outline<elem_object>(elem_object& vs, agg::rgba8 c)
{
    int id = m_current_id ++;
    str path;
    svg_property_list* ls = vs.svg_path(path, m_height);
    str s = svg_stroke_path(path, canvas_svg::default_stroke_width, id, c, ls);
    svg_property_list::free(ls);
    canvas_svg::writeln(m_output, s, "   ");
}
