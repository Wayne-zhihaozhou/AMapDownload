#pragma once
#include <vector>
#include <cstdint>
#include <string>

// Image read/write via stb (PNG/JPEG/BMP). Tiles handled as 8-bit RGBA.
// Note: bundled stb header is v1.19 (no WebP/TIFF); PNG and JPEG are supported.
struct RgbaImage {
    int w = 0, h = 0;
    std::vector<uint8_t> px; // size w*h*4, order R,G,B,A
    bool ok = false;
};

namespace img {
    RgbaImage readTile(const std::string& path);
    RgbaImage readTileMem(const std::vector<uint8_t>& data);
    bool writeImage(const RgbaImage& im, const std::string& path, const std::string& format, float jpgQuality = 0.9f);
    bool saveRaw(const std::vector<uint8_t>& data, const std::string& path);
};
