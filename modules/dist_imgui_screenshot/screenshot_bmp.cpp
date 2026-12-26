// Minimal uncompressed 24-bit BMP writer used by the display backends for visual debugging.

#include "dist/distimgui_screenshot.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
void Put16(std::vector<unsigned char>& out, uint16_t value)
{
    out.push_back(static_cast<unsigned char>(value & 0xFFu));
    out.push_back(static_cast<unsigned char>((value >> 8) & 0xFFu));
}

void Put32(std::vector<unsigned char>& out, uint32_t value)
{
    out.push_back(static_cast<unsigned char>(value & 0xFFu));
    out.push_back(static_cast<unsigned char>((value >> 8) & 0xFFu));
    out.push_back(static_cast<unsigned char>((value >> 16) & 0xFFu));
    out.push_back(static_cast<unsigned char>((value >> 24) & 0xFFu));
}
}  // namespace

extern "C" int distimgui_save_bmp_rgba(const char* path, const unsigned char* rgba, int width, int height)
{
    if (path == nullptr || path[0] == '\0' || rgba == nullptr || width <= 0 || height <= 0)
    {
        return 1;
    }
    const int row_bytes = width * 3;
    const int row_stride = (row_bytes + 3) & ~3;
    const uint32_t pixel_bytes = static_cast<uint32_t>(row_stride) * static_cast<uint32_t>(height);
    const uint32_t file_size = 54u + pixel_bytes;

    std::vector<unsigned char> header;
    header.reserve(54);
    header.push_back('B');
    header.push_back('M');
    Put32(header, file_size);
    Put16(header, 0);
    Put16(header, 0);
    Put32(header, 54);
    Put32(header, 40);
    Put32(header, static_cast<uint32_t>(width));
    Put32(header, static_cast<uint32_t>(height));  // positive: bottom-up rows
    Put16(header, 1);
    Put16(header, 24);
    Put32(header, 0);  // BI_RGB
    Put32(header, pixel_bytes);
    Put32(header, 2835);
    Put32(header, 2835);
    Put32(header, 0);
    Put32(header, 0);

    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr)
    {
        return 2;
    }
    bool ok = std::fwrite(header.data(), 1, header.size(), file) == header.size();
    std::vector<unsigned char> row(static_cast<std::size_t>(row_stride), 0);
    for (int y = height - 1; y >= 0 && ok; y--)
    {
        const unsigned char* src = rgba + static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * 4u;
        for (int x = 0; x < width; x++)
        {
            row[static_cast<std::size_t>(x) * 3u + 0u] = src[static_cast<std::size_t>(x) * 4u + 2u];
            row[static_cast<std::size_t>(x) * 3u + 1u] = src[static_cast<std::size_t>(x) * 4u + 1u];
            row[static_cast<std::size_t>(x) * 3u + 2u] = src[static_cast<std::size_t>(x) * 4u + 0u];
        }
        ok = std::fwrite(row.data(), 1, row.size(), file) == row.size();
    }
    std::fclose(file);
    return ok ? 0 : 3;
}
