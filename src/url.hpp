#pragma once
#include <string>
#include <vector>

namespace url {
    std::vector<std::string> expand_url(const std::string& url);
    std::string   get_dialect_url(const std::string& ori_url, int z, long x, long y);
    std::string   get_file_path_name_no_suffix(const std::string& path_style, int z, long x, long y);
    std::string   get_image_file_suffix(int img_type, const std::string& ori_img_type);
    extern const std::vector<std::string> path_styles;
}
