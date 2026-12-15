#pragma once

#include "units.h"
#include "strpp.h"
#include "categories.h"
#include "factor_labels.h"
#include "sg_element.h"
#include "text.h"

#include <limits>
#include <vector>

namespace graphics {

enum axis_e { x_axis, y_axis };

class axis_layout {
public:
    struct margins {
        double depth = 0.0;
        double start = 0.0;
        double end = 0.0;
    };

    explicit axis_layout(axis_e direction): m_direction(direction) {}

    void fit_labels(double length, double start_gutter, double end_gutter,
                    double depth = std::numeric_limits<double>::infinity());
    void clear_labels() { m_rows.clear(); }
    margins measure(double length, double max_label_length,
                    double gutter_limit = std::numeric_limits<double>::infinity()) const;
    void draw_grid(virtual_canvas& canvas, const agg::trans_affine& area, agg::rgba8 major, agg::rgba8 minor);
    void draw(virtual_canvas& canvas, const agg::trans_affine& area, agg::rgba8 labels);

private:
    friend class axis;

    struct label {
        double position;
        double offset;
        agg::rect_d bounds;
        std::unique_ptr<text> value;
    };

    using label_row = std::vector<label>;

    axis_e m_direction;
    sg_composite m_marks;
    agg::path_storage m_major_grid, m_minor_grid;
    double m_mark_depth = 0.0;
    std::vector<label_row> m_rows;
};

class axis {
public:
    units u;
    str title;
    axis_e dir;
    bool active;
    bool use_categories;
    bool pad_units;
    bool logarithmic = false;
    bool grid = false;
    category_map categories;
    units::format_e format_tag;

    axis(axis_e _dir, bool enable, const char* _title = 0):
        title(_title ? _title : ""), dir(_dir),
        active(enable), use_categories(false), pad_units(false),
        format_tag(units::format_invalid),
        m_labels_angle(0.0),
        m_labels_hjustif(_dir == x_axis ? 0.5 : 1.0),
        m_labels_vjustif(_dir == x_axis ? 1.0 : 0.5),
        m_comp_labels(0)
    { }

    ~axis() {
        delete m_comp_labels;
    }

    const char* label_format() const
    {
        return (format_tag == units::format_invalid ? 0 : m_label_format);
    }

    void set_label_format(units::format_e tag, const char* fmt)
    {
        format_tag = tag;
        memcpy(m_label_format, fmt, strlen(fmt) + 1);
    }

    void clear_label_format() {
        format_tag = units::format_invalid;
    }

    void set_labels_angle(double angle)
    {
        double a = (dir == x_axis ? -angle + M_PI/2 : -angle);
        double c = cos(a), s = sin(a);
        m_labels_hjustif = round(c + 1.0) / 2.0;
        m_labels_vjustif = round(s + 1.0) / 2.0;
        m_labels_angle = angle;
    }

    void set_comp_labels(ptr_list<factor_labels>* labels) {
        delete m_comp_labels;
        m_comp_labels = labels;
    }

    double labels_angle()   const {
        return m_labels_angle;
    }
    double labels_hjustif() const {
        return m_labels_hjustif;
    }
    double labels_vjustif() const {
        return m_labels_vjustif;
    }

    void get_limits(double xin1, double xin2, double& x1, double& x2) const;

    axis_layout prepare(const agg::trans_affine& m, double label_size,
                        const units* view_units = nullptr, agg::rgba8 color = agg::rgba8(0, 0, 0)) const;

private:
    double tick_position(double value, const agg::trans_affine& m) const;
    void add_tick_label(axis_layout::label_row& row, double position, const char* label,
                        double label_size) const;
    void prepare_log_ticks(axis_layout& layout, agg::path_storage& marks,
                           const agg::trans_affine& m, double label_size) const;
    void prepare_ticks(axis_layout& layout, agg::path_storage& marks,
                       label_iterator& labels, const agg::trans_affine& m,
                       double label_size) const;
    void prepare_factor_ticks(axis_layout& layout, agg::path_storage& marks,
                              const agg::trans_affine& m, double label_size) const;

    double m_labels_angle;
    double m_labels_hjustif, m_labels_vjustif;
    char m_label_format[units::label_format_max_size];
    ptr_list<factor_labels>* m_comp_labels;
};

}
