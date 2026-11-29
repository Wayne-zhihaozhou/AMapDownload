#pragma once
#include <string>
#include <vector>
#include <utility>

struct bbox {
    double min_lng, min_lat, max_lng, max_lat;
};

struct amap_result {
    bool ok = false;
    std::string place_name;
    double min_lng = 0, min_lat = 0, max_lng = 0, max_lat = 0;
    std::vector<std::pair<double, double>> poly;
    std::string center;
    std::string info;
};

struct district_node {
    std::string name;
    std::string adcode;
    std::string citycode;
    std::string level;
    std::string center;
    double lng = 0, lat = 0;
    std::vector<district_node> children;
    std::vector<std::pair<double, double>> poly;
};

namespace amap {
    amap_result fetch_district_bbox(const std::string& place_name, const std::string& api_key);
    district_node fetch_district_tree(const std::string& keywords, const std::string& api_key, int subdistrict, int retries = 4);
    bool export_config(const std::string& api_key, const std::string& path, double throttle_sec = 0.5);
}
