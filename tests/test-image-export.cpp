#include "elem/elem.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <vector>

namespace {

std::vector<unsigned char> read_file(const char* path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) return {};
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::uint16_t read_be16(const unsigned char* bytes)
{
    return (std::uint16_t(bytes[0]) << 8) | std::uint16_t(bytes[1]);
}

std::uint32_t read_be32(const unsigned char* bytes)
{
    return (std::uint32_t(bytes[0]) << 24) |
           (std::uint32_t(bytes[1]) << 16) |
           (std::uint32_t(bytes[2]) << 8) |
           std::uint32_t(bytes[3]);
}

std::uint16_t read_le16(const unsigned char* bytes)
{
    return std::uint16_t(bytes[0]) | (std::uint16_t(bytes[1]) << 8);
}

std::uint32_t read_le32(const unsigned char* bytes)
{
    return std::uint32_t(bytes[0]) |
           (std::uint32_t(bytes[1]) << 8) |
           (std::uint32_t(bytes[2]) << 16) |
           (std::uint32_t(bytes[3]) << 24);
}

bool valid_png(const char* path, unsigned expected_width, unsigned expected_height)
{
    const auto bytes = read_file(path);
    constexpr unsigned char signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (bytes.size() < sizeof(signature) ||
        std::memcmp(bytes.data(), signature, sizeof(signature)) != 0) {
        return false;
    }

    std::size_t offset = sizeof(signature);
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    bool has_header = false;
    bool has_image_data = false;
    bool has_end = false;

    while (bytes.size() - offset >= 12) {
        const std::uint32_t chunk_length = read_be32(bytes.data() + offset);
        if (std::size_t(chunk_length) > bytes.size() - offset - 12) return false;

        const unsigned char* type = bytes.data() + offset + 4;
        const unsigned char* data = bytes.data() + offset + 8;
        if (!has_header) {
            if (std::memcmp(type, "IHDR", 4) != 0 || chunk_length != 13) return false;
            width = read_be32(data);
            height = read_be32(data + 4);
            if (data[8] != 8 || data[9] != 2 || data[10] != 0 ||
                data[11] != 0 || data[12] != 0) {
                return false;
            }
            has_header = true;
        } else if (std::memcmp(type, "IHDR", 4) == 0) {
            return false;
        }

        if (std::memcmp(type, "IDAT", 4) == 0) {
            has_image_data = has_image_data || chunk_length > 0;
        } else if (std::memcmp(type, "IEND", 4) == 0) {
            if (chunk_length != 0 || !has_image_data) return false;
            offset += 12;
            has_end = true;
            break;
        }

        offset += std::size_t(chunk_length) + 12;
    }

    return has_header && has_image_data && has_end && offset == bytes.size() &&
           width == expected_width && height == expected_height;
}

bool is_jpeg_start_of_frame(unsigned char marker)
{
    switch (marker) {
    case 0xc0: case 0xc1: case 0xc2: case 0xc3:
    case 0xc5: case 0xc6: case 0xc7:
    case 0xc9: case 0xca: case 0xcb:
    case 0xcd: case 0xce: case 0xcf:
        return true;
    default:
        return false;
    }
}

bool valid_jpeg(const char* path, unsigned expected_width, unsigned expected_height)
{
    const auto bytes = read_file(path);
    if (bytes.size() < 4 || bytes[0] != 0xff || bytes[1] != 0xd8 ||
        bytes[bytes.size() - 2] != 0xff || bytes.back() != 0xd9) {
        return false;
    }

    std::size_t offset = 2;
    while (offset + 2 < bytes.size() - 2) {
        if (bytes[offset++] != 0xff) return false;
        while (offset < bytes.size() && bytes[offset] == 0xff) ++offset;
        if (offset >= bytes.size()) return false;
        const unsigned char marker = bytes[offset++];

        if (marker == 0xda || marker == 0xd9 || marker == 0x00) return false;
        if (marker == 0x01 || (marker >= 0xd0 && marker <= 0xd7)) continue;
        if (offset + 2 > bytes.size()) return false;

        const std::uint16_t segment_length = read_be16(bytes.data() + offset);
        if (segment_length < 2 || std::size_t(segment_length) > bytes.size() - offset) return false;
        if (is_jpeg_start_of_frame(marker)) {
            if (segment_length < 8) return false;
            const unsigned height = read_be16(bytes.data() + offset + 3);
            const unsigned width = read_be16(bytes.data() + offset + 5);
            return width == expected_width && height == expected_height;
        }

        offset += segment_length;
    }
    return false;
}

bool valid_bmp(const char* path, unsigned expected_width, unsigned expected_height)
{
    const auto bytes = read_file(path);
    if (bytes.size() < 54 || bytes[0] != 'B' || bytes[1] != 'M') return false;

    const std::uint32_t file_size = read_le32(bytes.data() + 2);
    const std::uint32_t pixel_offset = read_le32(bytes.data() + 10);
    const std::uint32_t dib_size = read_le32(bytes.data() + 14);
    const std::int32_t width = static_cast<std::int32_t>(read_le32(bytes.data() + 18));
    const std::int32_t height = static_cast<std::int32_t>(read_le32(bytes.data() + 22));
    if (file_size != bytes.size() || dib_size != 40 ||
        width != static_cast<std::int32_t>(expected_width) ||
        height != static_cast<std::int32_t>(expected_height) ||
        read_le16(bytes.data() + 26) != 1 || read_le16(bytes.data() + 28) != 24 ||
        read_le32(bytes.data() + 30) != 0 || pixel_offset < 54 || pixel_offset > bytes.size()) {
        return false;
    }

    const std::uint64_t row_size = (std::uint64_t(expected_width) * 3 + 3) & ~std::uint64_t(3);
    const std::uint64_t image_size = row_size * expected_height;
    return image_size <= bytes.size() - pixel_offset;
}

} // namespace

int main()
{
    using namespace elem;
    InitializeFonts();
    Plot plot;
    plot.SetLimits(0, 0, 1, 1);
    Polygon triangle{{0.1, 0.6}, {0.9, 0.6}, {0.5, 0.95}};
    plot.Add(triangle, color::Red, 1, color::Red);
    Window window;
    window.Attach(plot, "");

    if (plot.WritePng("test-export.png", 0, 200) ||
        window.WriteJpeg("test-export.jpg", 300, 200, 1.0, 0) ||
        window.WriteJpeg("test-export.jpg", 300, 200, 1.0, 101) ||
        window.WriteBmp("test-export.bmp", 300, 200, -1)) {
        return 1;
    }

    for (bool standalone : {true, false}) {
        const unsigned width = standalone ? 600 : 300;
        const unsigned height = standalone ? 400 : 200;

        const char* png_path = "test-export.png";
        const bool png_written = standalone ? plot.WritePng(png_path, 300, 200, 2)
                                            : window.WritePng(png_path, 300, 200);
        const bool png_valid = png_written && valid_png(png_path, width, height);
        std::remove(png_path);
        if (!png_valid) return 2;

        const char* jpeg_path = "test-export.jpg";
        const bool jpeg_written = standalone ? plot.WriteJpeg(jpeg_path, 300, 200, 2, 85)
                                             : window.WriteJpeg(jpeg_path, 300, 200);
        const bool jpeg_valid = jpeg_written && valid_jpeg(jpeg_path, width, height);
        std::remove(jpeg_path);
        if (!jpeg_valid) return 3;

        const char* bmp_path = "test-export.bmp";
        const bool bmp_written = standalone ? plot.WriteBmp(bmp_path, 300, 200, 2)
                                            : window.WriteBmp(bmp_path, 300, 200);
        const bool bmp_valid = bmp_written && valid_bmp(bmp_path, width, height);
        std::remove(bmp_path);
        if (!bmp_valid) return 4;
    }
}
