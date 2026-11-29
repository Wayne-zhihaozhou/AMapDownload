#include "img.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// Image read/write via bundled stb (PNG/JPEG/BMP). Tiles handled as 8-bit RGBA.
// Fully self-contained: no GDI+ / external DLL required at runtime.

namespace img {

RgbaImage readTile(const std::string& path) {
    RgbaImage im;
    int w = 0, h = 0, comp = 0;
    // Force 4 channels (RGBA); stbi_load decodes PNG/JPEG/BMP natively.
    uint8_t* px = stbi_load(path.c_str(), &w, &h, &comp, 4);
    if (!px || w <= 0 || h <= 0) return im;
    im.w = w; im.h = h;
    im.px.resize((size_t)w * h * 4);
    // stbi returns R,G,B,A interleaved which matches RgbaImage layout.
    for (size_t i = 0; i < (size_t)w * h * 4; ++i) im.px[i] = px[i];
    im.ok = true;
    stbi_image_free(px);
    return im;
}

static bool writePng(const RgbaImage& im, const std::string& path) {
    if (im.w <= 0 || im.h <= 0 || im.px.empty()) return false;
    int stride = im.w * 4;
    return stbi_write_png(path.c_str(), im.w, im.h, 4, im.px.data(), stride) != 0;
}

static bool writeJpg(const RgbaImage& im, const std::string& path, float jpgQuality) {
    if (im.w <= 0 || im.h <= 0 || im.px.empty()) return false;
    int q = (int)(jpgQuality * 100.0f + 0.5f);
    if (q < 1) q = 1; else if (q > 100) q = 100;
    // JPEG has no alpha: pack R,G,B interleaved from the RGBA buffer.
    std::vector<uint8_t> rgb((size_t)im.w * im.h * 3);
    for (size_t i = 0, j = 0; i < (size_t)im.w * im.h; ++i, j += 4) {
        rgb[j + 0] = im.px[j + 0];
        rgb[j + 1] = im.px[j + 1];
        rgb[j + 2] = im.px[j + 2];
    }
    return stbi_write_jpg(path.c_str(), im.w, im.h, 3, rgb.data(), q) != 0;
}

static bool writeBmp(const RgbaImage& im, const std::string& path) {
    if (im.w <= 0 || im.h <= 0 || im.px.empty()) return false;
    int w = im.w, h = im.h;
    int rowBytes = w * 4;
    int dataSize = rowBytes * h;
    std::vector<uint8_t> out((size_t)(54 + dataSize));
    uint32_t bfSize = (uint32_t)(54 + dataSize);
    out[0] = 'B'; out[1] = 'M';
    *(uint32_t*)&out[2] = bfSize;
    *(uint32_t*)&out[10] = 54;
    *(uint32_t*)&out[14] = 40;
    *(int32_t*)&out[18] = w;
    *(int32_t*)&out[22] = h;
    *(uint16_t*)&out[26] = 1;
    *(uint16_t*)&out[28] = 32;
    *(uint32_t*)&out[34] = (uint32_t)dataSize;
    uint32_t defaultClr = 0;
    *(uint32_t*)&out[38] = defaultClr;
    *(uint32_t*)&out[42] = defaultClr;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t src = ((size_t)y * w + x) * 4;
            size_t dst = 54 + (size_t)(h - 1 - y) * rowBytes + (size_t)x * 4;
            out[dst + 0] = im.px[src + 2]; // B
            out[dst + 1] = im.px[src + 1]; // G
            out[dst + 2] = im.px[src + 0]; // R
            out[dst + 3] = im.px[src + 3]; // A
        }
    }
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    size_t n = fwrite(out.data(), 1, out.size(), f);
    fclose(f);
    return n == out.size();
}

bool writeImage(const RgbaImage& im, const std::string& path, const std::string& format, float jpgQuality) {
    if (format == "jpg" || format == "jpeg") return writeJpg(im, path, jpgQuality);
    if (format == "bmp") return writeBmp(im, path);
    return writePng(im, path);
}

} // namespace img