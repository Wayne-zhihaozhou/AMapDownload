#include "provider.hpp"
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>

namespace provider {

static const Provider kProviders[] = {
    {"amap", "高德地图", "https://webrd0{1-4}.is.autonavi.com/appmaptile?x={x}&y={y}&z={z}&lang=zh_cn&size=1&scl=1&style=8", 3, 1, "png", 1, "高德地图(中国.gcj02,子域s=1-4)"},
};

const std::vector<Provider>& all() {
    static const std::vector<Provider> v(std::begin(kProviders), std::end(kProviders));
    return v;
}

static std::string toLower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

const Provider* findByName(const std::string& name) {
    std::string target = toLower(name);
    for (const auto& p : all()) {
        if (toLower(p.alias) == target || toLower(p.name) == target) return &p;
    }
    return nullptr;
}

} // namespace provider