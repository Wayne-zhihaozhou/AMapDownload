#pragma once
#include <vector>
#include <cstdint>
#include <string>

struct rgba_image {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    bool ok = false;
};

namespace img {
    rgba_image read_tile(const std::string& path);
    bool write_image(const rgba_image& im, const std::string& path);
};
