#pragma once
#include <string>
#include <vector>

// URL building: subdomain expansion, dialect substitution, path-style file naming.
namespace url {
    std::vector<std::string> expandUrl(const std::string& url);                 // {a-c}, {1-3} -> mirrors
    std::string   getDialectUrl(const std::string& tileName, const std::string& oriUrl, int z, long x, long y);
    std::string   getFilePathNameNoSuffix(const std::string& pathStyle, int z, long x, long y);
    std::string   getImageFileSuffix(int imgType, const std::string& oriImgType);
    // Path style templates (mirrors StaticVar.PATH_STYLE)
    extern const std::vector<std::string> PATH_STYLES;
}
