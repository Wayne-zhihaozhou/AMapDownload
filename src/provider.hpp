#pragma once
#include <functional>
#include <string>
#include <vector>

// Built-in map provider definitions (URL templates, path style, image type, coord system).
struct Provider {
    std::string name;
    std::string alias;
    std::string baseUrl;
    int pathStyleIndex = 3;
    int imgType = 1;
    std::string oriImgType = "png";
    int coordSystem = 0;   // 0=wgs84, 1=gcj02 (input coordinate interpretation)
    std::string note;
};

namespace provider {
    const std::vector<Provider>& all();
    const Provider* findByName(const std::string& name);
}
