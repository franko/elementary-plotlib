#include "image_buf.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {

bool fail_next_allocation = false;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

} // namespace

// Fail only the next nothrow array allocation in this test executable.
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
    if (fail_next_allocation) {
        fail_next_allocation = false;
        return nullptr;
    }
    try {
        return ::operator new[](size);
    } catch (...) {
        return nullptr;
    }
}

template<bool FlipY>
void check_resize()
{
    constexpr unsigned width = 5, height = 3;
    constexpr int row_bytes = width * 3;
    constexpr int stride = FlipY ? -row_bytes : row_bytes;
    constexpr unsigned invalid_dimension = std::numeric_limits<unsigned>::max();

    fail_next_allocation = true;
    image_gen<3, FlipY> image(width, height);
    require(!fail_next_allocation && !image.defined() && image.width() == 0 &&
            image.height() == 0 && image.stride() == 0,
            "failed initial allocation did not leave an empty image");
    require(image.ensure_size(width, height), "could not allocate an image after failure");
    for (unsigned y = 0; y < height; ++y) {
        std::fill_n(image.row_ptr(y), row_bytes, static_cast<unsigned char>(y + 1));
    }
    const auto* original = image.buf();
    const auto* first_row = image.row_ptr(0);

    fail_next_allocation = true;
    require(image.ensure_size(width, height) && fail_next_allocation,
            "ensure_size tried to allocate an image at its existing size");
    require(!image.ensure_size(7, 4) && !fail_next_allocation,
            "ensure_size did not report the injected allocation failure");
    require(!image.resize(0, height) && !image.resize(width, 0) &&
            !image.resize(invalid_dimension, height) && !image.resize(width, invalid_dimension),
            "resize accepted dimensions that AGG cannot address");
    require(image.defined() && image.buf() == original && image.row_ptr(0) == first_row &&
            image.width() == width && image.height() == height && image.stride() == stride,
            "failed resize changed the active buffer or row layout");
    for (unsigned y = 0; y < height; ++y) {
        const auto* row = image.row_ptr(y);
        require(std::all_of(row, row + row_bytes, [y](unsigned char pixel) { return pixel == y + 1; }),
                "failed resize changed the active pixels");
    }

    require(image.ensure_size(7, 4) && image.width() == 7 && image.height() == 4 &&
            image.stride() == (FlipY ? -21 : 21) && image.row_ptr(0) == image.buf() + (FlipY ? 63 : 0),
            "successful retry did not install the new row layout");
    if constexpr (FlipY) {
        // Exercise destruction while the image still owns the last good buffer.
        fail_next_allocation = true;
        require(!image.resize(8, 4) && !fail_next_allocation, "could not inject failure before destruction");
    } else {
        image.clear();
        require(!image.defined() && image.width() == 0 && image.height() == 0 && image.stride() == 0,
                "clear did not reset the buffer and row layout");
    }
}

int main()
{
    check_resize<false>();
    check_resize<true>();
}
