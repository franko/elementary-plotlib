#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <new>

#include "agg_rendering_buffer.h"
#include "rendering_buffer_utils.h"

template <unsigned PixelSize, bool FlipY>
struct image_gen : agg::rendering_buffer
{
    static_assert(PixelSize > 0, "pixels must occupy at least one byte");

    enum { pixel_size = PixelSize };

    image_gen() = default;
    image_gen(unsigned w, unsigned h)
    {
        resize(w, h);
    }

    image_gen(const image_gen&) = delete;
    image_gen& operator=(const image_gen&) = delete;

    bool defined() const
    {
        return (buf() != 0);
    }

    bool resize(unsigned w, unsigned h)
    {
        // AGG uses int for both the stride and the offset to each row.
        constexpr unsigned max_offset = std::numeric_limits<int>::max();
        if (w == 0 || h == 0 || w > max_offset / PixelSize) {
            return false;
        }
        const unsigned row_bytes = w * PixelSize;
        if (h - 1 > max_offset / row_bytes) {
            return false;
        }

        std::unique_ptr<agg::int8u[]> replacement(
            new(std::nothrow) agg::int8u[std::size_t(row_bytes) * h]);
        if (!replacement) {
            return false;
        }

        const int stride = static_cast<int>(row_bytes);
        m_pixels.swap(replacement);
        attach(m_pixels.get(), w, h, FlipY ? -stride : stride);
        return true;
    }

    void clear()
    {
        attach(nullptr, 0, 0, 0);
        m_pixels.reset();
    }

    bool ensure_size(unsigned w, unsigned h)
    {
        if (!defined() || width() != w || height() != h)
            return resize(w, h);
        return true;
    }

    static bool match(const image_gen& a, const image_gen& b)
    {
        if (!a.defined() || !b.defined())
            return false;
        return (a.width() == b.width() && a.height() == b.height());
    }

    static void copy_region(image_gen& dest_img, const image_gen& src_img, const agg::rect_i& r)
    {
        rendering_buffer_ro src;
        rendering_buffer_get_const_view(src, src_img, r, PixelSize);

        agg::rendering_buffer dest;
        rendering_buffer_get_view(dest, dest_img, r, PixelSize);

        dest.copy_from(src);
    }

private:
    std::unique_ptr<agg::int8u[]> m_pixels;
};
