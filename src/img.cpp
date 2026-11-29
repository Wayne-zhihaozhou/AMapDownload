#include "img.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace img {

rgba_image read_tile(const std::string& path) {
    rgba_image im;
    int w = 0, h = 0, comp = 0;
    uint8_t* px = stbi_load(path.c_str(), &w, &h, &comp, 4);
    if (!px || w <= 0 || h <= 0) return im;
    im.w = w; im.h = h;
    im.px.resize((size_t)w * h * 4);
    for (size_t i = 0; i < (size_t)w * h * 4; ++i) im.px[i] = px[i];
    im.ok = true;
    stbi_image_free(px);
    return im;
}

static bool write_png(const rgba_image& im, const std::string& path) {
    if (im.w <= 0 || im.h <= 0 || im.px.empty()) return false;
    int stride = im.w * 4;
    return stbi_write_png(path.c_str(), im.w, im.h, 4, im.px.data(), stride) != 0;
}

bool write_image(const rgba_image& im, const std::string& path) {
    return write_png(im, path);
}

}
