#pragma once
#include "geo.hpp"
#include <vector>
#include <map>
#include <string>
#include <functional>

struct block_range {
    long x0, x1, y0, y1;
    std::string name;
    long real_count = 0;
};

struct task_block_divide {
    std::vector<std::array<long,2>> x_ranges, y_ranges;
};

struct layer_inst {
    int z = 0;
    std::vector<map_polygon> polygons;
    long x_start=0, x_end=0, y_start=0, y_end=0;
    long real_count = 0;
    std::map<std::string, block_range> blocks;
};

struct error_tile { int z; long x, y; std::string block_name; };

struct download_config {
    std::vector<int> zooms;
    std::vector<map_polygon> polygons;
    std::string tile_url = "";
    int path_style_index = 3;
    int img_type = 1;
    std::string ori_img_type = "png";
    std::string save_path = "";
    std::string in_path = "";
    std::string merge_out_dir = "";
    bool is_cover_exists = false;
    std::string merge_format = "png";
    int error_handler_type = 1;
    int max_retry_per_tile = 3;
    int retry_passes = 5;
    int threads = 0;
    std::string proxy = "";
    std::function<void(const std::string&)> log;
};

namespace task {
    task_block_divide block_divide(long x_start, long x_end, long y_start, long y_end, double d);

    layer_inst calc_layer_inst(int zoom, const std::vector<map_polygon>& polygons, const download_config& cfg);

    std::map<std::string, error_tile> download_layer(layer_inst& inst, const download_config& cfg);

    std::map<std::string, error_tile> error_retry(layer_inst& inst, std::map<std::string, error_tile>& errors, const download_config& cfg);

    std::string merge_layer(const layer_inst& inst, const download_config& cfg);
}
#include <array>
