#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include <mutex>

class MergeEngine {
public:
    static const int TILE_W = 256, TILE_H = 256;
    MergeEngine();
    void init(int width, int height);
    void mergeTile(const std::vector<uint8_t>& rgba, int w, int h, long posX, long posY, bool flag);
    void mergeTileFile(const std::string& pathAndName, long posX, long posY, bool flag);
    std::string output(const std::string& dir, const std::string& name, const std::string& format);
    void destroy();
private:
    std::vector<uint8_t> m_canvas;
    int m_w = 0, m_h = 0;
    std::mutex m_mtx;
};
