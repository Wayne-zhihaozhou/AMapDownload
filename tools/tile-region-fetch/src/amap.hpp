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

struct DistrictNode {
    std::string name;
    std::string adcode;
    std::string citycode;
    std::string level;
    std::string center;
    double lng = 0, lat = 0;
    std::vector<DistrictNode> children;
    std::vector<std::pair<double, double>> poly;
};

namespace amap {
    AmapResult fetchDistrictBBox(const std::string& placeName, const std::string& apiKey);
    DistrictNode fetchDistrictTree(const std::string& keywords, const std::string& apiKey, int subdistrict, int retries = 4);
    bool exportConfig(const std::string& apiKey, const std::string& path, double throttleSec = 0.5);
}
