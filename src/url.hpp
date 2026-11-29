#pragma once
#include <string>
#include <vector>

namespace url {
    std::vector<std::string> expandUrl(const std::string& url);
    std::string   getDialectUrl(const std::string& oriUrl, int z, long x, long y);
    std::string   getFilePathNameNoSuffix(const std::string& pathStyle, int z, long x, long y);
    std::string   getImageFileSuffix(int imgType, const std::string& oriImgType);
    extern const std::vector<std::string> PATH_STYLES;
}
