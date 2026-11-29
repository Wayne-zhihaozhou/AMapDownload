#pragma once
#include <string>

namespace regiondb {
    struct region {
        std::string name;
        std::string adcode;
        double min_lng = 0, min_lat = 0, max_lng = 0, max_lat = 0;
    };

    bool load(const std::string& path);
    const region* find_by_name(const std::string& name);
    const region* find_by_adcode(const std::string& adcode);
    const region* find(const std::string& name_or_adcode);
    void reset();
}
