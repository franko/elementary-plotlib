#pragma once

#include "units.h"
#include <string>
#include <vector>

struct category_item {
    double value;
    std::string text;
    category_item(double v, const char*t) : value(v), text(t) {}
};

class category_map {

    typedef category_item item;

public:
    class iterator : public label_iterator {
    public:
        iterator(const category_map& cat) : m_index(0), m_cat(cat) { }

        virtual bool next(double& val, const char*& text)
        {
            if (m_index >= m_cat.size())
                return false;

            const item& it = m_cat.m_items[m_index];
            val = it.value;
            text = it.text.c_str();
            m_index++;
            return true;
        }

    private:
        size_t m_index;
        const category_map& m_cat;
    };

public:
    void add_item(double v, const char* name) {
        m_items.emplace_back(v, name);
    }
    size_t size() const { return m_items.size(); }
    void clear() { m_items.clear(); }
    void swap(category_map& other) { m_items.swap(other.m_items); }
    const item& operator[](size_t index) const { return m_items[index]; }

private:
    std::vector<item> m_items;
};
