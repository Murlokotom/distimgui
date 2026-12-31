// Driver-independent texture pixel conversion (include/dist/distimgui_texture.h).
// Every supported input format is decoded to RGBA8, which is the format Dear ImGui and all renderer
// backends in this project consume. Encoding supports every advertised destination format.

#include "dist/distimgui_texture.h"

#include <cmath>
#include <cstring>

namespace
{
unsigned char ToByte(float value)
{
    if (!(value > 0.0f))
    {
        return 0;
    }
    if (value >= 1.0f)
    {
        return 255;
    }
    return static_cast<unsigned char>(value * 255.0f + 0.5f);
}

unsigned char HighByte16(unsigned short value)
{
    return static_cast<unsigned char>((static_cast<unsigned int>(value) * 255u + 32767u) / 65535u);
}

unsigned short FromByte16(unsigned char value)
{
    return static_cast<unsigned short>(static_cast<unsigned int>(value) * 257u);
}

unsigned char Luma(unsigned char red, unsigned char green, unsigned char blue)
{
    return static_cast<unsigned char>((77u * red + 150u * green + 29u * blue + 128u) >> 8);
}

void DecodePixel(const unsigned char* source, uint32_t format, unsigned char* rgba)
{
    switch (format)
    {
        case DISTIMGUI_TEXTURE_RGBA32:
            rgba[0] = source[0];
            rgba[1] = source[1];
            rgba[2] = source[2];
            rgba[3] = source[3];
            break;
        case DISTIMGUI_TEXTURE_ALPHA8:
            rgba[0] = 255;
            rgba[1] = 255;
            rgba[2] = 255;
            rgba[3] = source[0];
            break;
        case DISTIMGUI_TEXTURE_BGRA8:
            rgba[0] = source[2];
            rgba[1] = source[1];
            rgba[2] = source[0];
            rgba[3] = source[3];
            break;
        case DISTIMGUI_TEXTURE_RGB8:
            rgba[0] = source[0];
            rgba[1] = source[1];
            rgba[2] = source[2];
            rgba[3] = 255;
            break;
        case DISTIMGUI_TEXTURE_BGR8:
            rgba[0] = source[2];
            rgba[1] = source[1];
            rgba[2] = source[0];
            rgba[3] = 255;
            break;
        case DISTIMGUI_TEXTURE_GRAY8:
            rgba[0] = source[0];
            rgba[1] = source[0];
            rgba[2] = source[0];
            rgba[3] = 255;
            break;
        case DISTIMGUI_TEXTURE_RGBA32F:
        case DISTIMGUI_TEXTURE_RGB32F:
        case DISTIMGUI_TEXTURE_GRAY32F:
        {
            float values[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            const int channels = format == DISTIMGUI_TEXTURE_RGBA32F ? 4 : (format == DISTIMGUI_TEXTURE_RGB32F ? 3 : 1);
            std::memcpy(values, source, sizeof(float) * static_cast<size_t>(channels));
            if (channels == 1)
            {
                rgba[0] = rgba[1] = rgba[2] = ToByte(values[0]);
                rgba[3] = 255;
            }
            else
            {
                rgba[0] = ToByte(values[0]);
                rgba[1] = ToByte(values[1]);
                rgba[2] = ToByte(values[2]);
                rgba[3] = channels == 4 ? ToByte(values[3]) : 255;
            }
            break;
        }
        case DISTIMGUI_TEXTURE_RGBA16:
        {
            unsigned short values[4] = {};
            std::memcpy(values, source, sizeof(values));
            for (int i = 0; i < 4; i++)
            {
                rgba[i] = HighByte16(values[i]);
            }
            break;
        }
        case DISTIMGUI_TEXTURE_GRAY16:
        {
            unsigned short value = 0;
            std::memcpy(&value, source, sizeof(value));
            const unsigned char gray = HighByte16(value);
            rgba[0] = rgba[1] = rgba[2] = gray;
            rgba[3] = 255;
            break;
        }
        default:
            rgba[0] = rgba[1] = rgba[2] = 0;
            rgba[3] = 0;
            break;
    }
}

void EncodePixel(const unsigned char* rgba, uint32_t format, unsigned char* destination)
{
    switch (format)
    {
        case DISTIMGUI_TEXTURE_RGBA32:
            std::memcpy(destination, rgba, 4);
            break;
        case DISTIMGUI_TEXTURE_ALPHA8:
            destination[0] = rgba[3];
            break;
        case DISTIMGUI_TEXTURE_BGRA8:
            destination[0] = rgba[2];
            destination[1] = rgba[1];
            destination[2] = rgba[0];
            destination[3] = rgba[3];
            break;
        case DISTIMGUI_TEXTURE_RGB8:
            std::memcpy(destination, rgba, 3);
            break;
        case DISTIMGUI_TEXTURE_BGR8:
            destination[0] = rgba[2];
            destination[1] = rgba[1];
            destination[2] = rgba[0];
            break;
        case DISTIMGUI_TEXTURE_GRAY8:
            destination[0] = Luma(rgba[0], rgba[1], rgba[2]);
            break;
        case DISTIMGUI_TEXTURE_RGBA32F:
        case DISTIMGUI_TEXTURE_RGB32F:
        case DISTIMGUI_TEXTURE_GRAY32F:
        {
            const int channels = format == DISTIMGUI_TEXTURE_RGBA32F ? 4 : (format == DISTIMGUI_TEXTURE_RGB32F ? 3 : 1);
            float values[4] = {static_cast<float>(rgba[0]) / 255.0f,
                               static_cast<float>(rgba[1]) / 255.0f,
                               static_cast<float>(rgba[2]) / 255.0f,
                               static_cast<float>(rgba[3]) / 255.0f};
            if (channels == 1)
            {
                values[0] = static_cast<float>(Luma(rgba[0], rgba[1], rgba[2])) / 255.0f;
            }
            std::memcpy(destination, values, sizeof(float) * static_cast<size_t>(channels));
            break;
        }
        case DISTIMGUI_TEXTURE_RGBA16:
        {
            unsigned short values[4] = {FromByte16(rgba[0]), FromByte16(rgba[1]), FromByte16(rgba[2]), FromByte16(rgba[3])};
            std::memcpy(destination, values, sizeof(values));
            break;
        }
        case DISTIMGUI_TEXTURE_GRAY16:
        {
            const unsigned short value = FromByte16(Luma(rgba[0], rgba[1], rgba[2]));
            std::memcpy(destination, &value, sizeof(value));
            break;
        }
        default:
            break;
    }
}
}  // namespace

extern "C" uint32_t distimgui_texture_format_bytes_per_pixel(uint32_t format)
{
    switch (format)
    {
        case DISTIMGUI_TEXTURE_RGBA32:
            return 4u;
        case DISTIMGUI_TEXTURE_ALPHA8:
        case DISTIMGUI_TEXTURE_GRAY8:
            return 1u;
        case DISTIMGUI_TEXTURE_BGRA8:
            return 4u;
        case DISTIMGUI_TEXTURE_RGB8:
        case DISTIMGUI_TEXTURE_BGR8:
            return 3u;
        case DISTIMGUI_TEXTURE_RGBA32F:
            return 16u;
        case DISTIMGUI_TEXTURE_RGB32F:
            return 12u;
        case DISTIMGUI_TEXTURE_GRAY32F:
            return 4u;
        case DISTIMGUI_TEXTURE_RGBA16:
            return 8u;
        case DISTIMGUI_TEXTURE_GRAY16:
            return 2u;
        default:
            return 0u;
    }
}

extern "C" int distimgui_texture_convert(
    const void* pixels, uint32_t width, uint32_t height, uint32_t src_format, void* out_pixels, uint32_t out_size, uint32_t dst_format)
{
    if (pixels == nullptr || out_pixels == nullptr || width == 0u || height == 0u)
    {
        return 1;
    }
    const uint32_t src_bpp = distimgui_texture_format_bytes_per_pixel(src_format);
    const uint32_t dst_bpp = distimgui_texture_format_bytes_per_pixel(dst_format);
    if (src_bpp == 0u || dst_bpp == 0u)
    {
        return 2;
    }
    const uint64_t count = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
    const uint64_t needed = count * static_cast<uint64_t>(dst_bpp);
    if (static_cast<uint64_t>(out_size) < needed)
    {
        return 3;
    }
    const unsigned char* source = static_cast<const unsigned char*>(pixels);
    unsigned char* destination = static_cast<unsigned char*>(out_pixels);
    if (src_format == dst_format)
    {
        std::memcpy(destination, source, static_cast<size_t>(needed));
        return 0;
    }
    for (uint64_t index = 0; index < count; index++)
    {
        unsigned char rgba[4];
        DecodePixel(source + index * src_bpp, src_format, rgba);
        EncodePixel(rgba, dst_format, destination + index * dst_bpp);
    }
    return 0;
}
