#pragma once
#include <string>
#include <vector>
#include <utility>

struct BBox {
    double minLng, minLat, maxLng, maxLat;
};

struct AmapResult {
    bool ok = false;
    std::string placeName;
    double minLng = 0, minLat = 0, maxLng = 0, maxLat = 0;
    std::vector<std::pair<double, double>> poly;
    std::string center;
    std::string info;
};

namespace amap {
    AmapResult fetchDistrictBBox(const std::string& placeName, const std::string& apiKey);
}
