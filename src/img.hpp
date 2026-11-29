#pragma once
#include <vector>
#include <cstdint>
#include <string>

struct RgbaImage {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    bool ok = false;
};

namespace img {
    RgbaImage readTile(const std::string& path);
    bool writeImage(const RgbaImage& im, const std::string& path);
};
