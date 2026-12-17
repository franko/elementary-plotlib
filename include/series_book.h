#pragma once

#include "elem/elem_c.h"
#include "legend.h"
#include <string>
#include <vector>

namespace graphics {
enum class series_kind { xy, histogram, normal_qq };
struct series_record {
    std::string label;
    elem_color color;
    float width, size;
    int line, marker;
    series_kind kind = series_kind::xy;
};

class series_book {
    std::vector<series_record> records;
    std::vector<size_t> starts{0};
    // One-based: removing this record removes every later category user too.
    size_t first_category = 0;
public:
    int location = -1;

    bool categorical() const { return first_category != 0; }
    bool requires_linear_axes() const {
        for (const auto& s : records) if (s.kind != series_kind::xy) return true;
        return false;
    }
    elem_color next_color(const elem_plot_theme& theme) const {
        return elem_plot_theme_color(&theme, records.size());
    }
    void add(series_record s, bool categories) {
        records.push_back(std::move(s));
        if (categories && !categorical()) first_category = records.size();
    }
    void undo_add() {
        if (first_category == records.size()) first_category = 0;
        records.pop_back();
    }
    void push() { starts.push_back(records.size()); }
    bool clear(bool pop) {
        const bool changed = records.size() != starts.back();
        records.resize(starts.back());
        if (pop) starts.pop_back();
        if (records.size() < first_category) first_category = 0;
        return changed;
    }
    legend make_legend(elem_color ink) const;
};
}
