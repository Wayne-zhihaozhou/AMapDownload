#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include <mutex>

class merge_engine {
public:
    static const int tile_w = 256, tile_h = 256;
    merge_engine();
    void init(int width, int height);
    void merge_tile(const std::vector<uint8_t>& rgba, int w, int h, long pos_x, long pos_y, bool flag);
    void merge_tile_file(const std::string& path_and_name, long pos_x, long pos_y, bool flag);
    std::string output(const std::string& dir, const std::string& name, const std::string& format);
    void destroy();
private:
    std::vector<uint8_t> m_canvas_;
    int m_w_ = 0, m_h_ = 0;
    std::mutex m_mtx_;
};
