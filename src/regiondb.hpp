#pragma once
#include <string>

namespace regiondb {
    struct Region {
        std::string name;
        std::string adcode;
        double minLng = 0, minLat = 0, maxLng = 0, maxLat = 0;
    };

    bool load(const std::string& path);
    const Region* findByName(const std::string& name);
    const Region* findByAdcode(const std::string& adcode);
    const Region* find(const std::string& nameOrAdcode);
    void reset();
}
