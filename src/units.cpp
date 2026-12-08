
/* units.cpp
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

#include <stdio.h>
#include <math.h>
#include <cstdint>
#include <limits>

#include "utils.h"
#include "units.h"
#include "printf_check.h"

void units::set(double yinf, double ysup, double spacefact)
{
    if (ysup == yinf)
        ysup = yinf + 1.0;
    if (!try_set(yinf, ysup, spacefact))
        clear();
}

bool units::try_set(double yinf, double ysup, double spacefact)
{
    const double del = (ysup - yinf) / spacefact;
    if (!(del > 0) || !isfinite(del))
        return false;
    const int exponent = int(floor(log10(del)));
    const double expf = pow(10, exponent);
    if (!(expf > 0))
        return false;
    double delr = del / expf;
    const int major = delr >= 5 ? 5 : (delr >= 2 ? 2 : 1);
    const double step = major * expf;
    const double first = floor(yinf / step + 1e-5);
    const double last = ceil(ysup / step - 1e-5);
    // Keep room for the iterator's final increment and for abs(m_inf).
    constexpr int limit = std::numeric_limits<int>::max();
    if (!(first > -limit && last < limit && last >= first) ||
        !isfinite(first * step) || !isfinite(last * step))
        return false;
    order = exponent;
    m_major = major;
    m_inf = int(first);
    m_sup = int(last);
    nb_decimals = (order < 0 ? -order : 0);
    dmajor = step;
    return true;
}

void units::mark_label (char *lab, unsigned size, int mark) const
{
    if (size == 0)
        return;

    constexpr int max_fixed_decimals = 9;
    const double value = mark_value(mark);
    if (nb_decimals > max_fixed_decimals) {
        if (mark == 0) {
            snprintf(lab, size, "0");
            return;
        }

        // A tick is an integer coefficient times a power of ten. Use its
        // significant digits so adjacent ticks differ without trailing zeros.
        auto coefficient = std::int64_t(mark) * m_major;
        while (coefficient % 10 == 0) {
            coefficient /= 10;
        }
        int decimals = 0;
        for (; coefficient <= -10 || coefficient >= 10; coefficient /= 10) {
            ++decimals;
        }
        snprintf(lab, size, "%.*e", decimals, value);
        return;
    }

    if (nb_decimals == 0) {
        snprintf(lab, size, "%.0f", value);
    } else {
        const bool minus = m_inf < 0;
        const double base = floor((minus ? -m_inf : m_sup) * dmajor);
        const int width = nb_decimals + (base > 0 ? int(log10(base)) : 0) + 2 + minus;
        snprintf(lab, size, "%*.*f", width, nb_decimals, value);
    }
}

double units::mark_scale (double x)
{
    double xinf = m_inf * dmajor, xsup = m_sup * dmajor;
    return (x - xinf) / (xsup - xinf);
}

void units::fmt_label(char* label, unsigned size, format_e tag, const char* fmt, int mark) const
{
    double val = mark_value(mark);
    switch (tag)
    {
    case format_int:
    {
        if (val < std::numeric_limits<int>::min() || val > std::numeric_limits<int>::max()) {
            mark_label(label, size, mark);
            break;
        }
        unsigned nchars = snprintf(label, size, fmt, int(val));
        if (nchars >= size)
            label[size-1] = 0;
        break;
    }
    case format_float:
    {
        unsigned nchars = snprintf(label, size, fmt, val);
        if (nchars >= size)
            label[size-1] = 0;
        break;
    }
    default:
        memcpy(label, "*", 2);
    }
}

units::format_e units::parse_label_format(const char* fmt)
{
    if (strlen(fmt) >= label_format_max_size)
        return format_invalid;

    arg_type_e arg_type;
    const char* tail;
    int n = check_printf_argument(fmt, tail, arg_type);
    if (n != 1)
        return format_invalid;
    else
    {
        const char* tt;
        arg_type_e aa;
        if (check_printf_argument(tail, tt, aa) != 0)
            return format_invalid;
    }

    return (arg_type == argument_int ? format_int : format_float);
}
