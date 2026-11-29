#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include <mutex>

// Tile-to-image assembly (RGBA canvas), port of com.jmd.task.TileMergeMatWrap + TileMergeTask.
class MergeEngine {
public:
    static const int TILE_W = 256, TILE_H = 256;
    MergeEngine();
    void init(int width, int height);
    // Place a decoded tile (RGBA) at canvas offset (posX,posY). flag=false => skip.
    void mergeTile(const std::vector<uint8_t>& rgba, int w, int h, long posX, long posY, bool flag);
    void mergeTileFile(const std::string& pathAndName, long posX, long posY, bool flag);
    // Write canvas to disk; format: png|jpg|webp. returns output path or "" on failure/oversize.
    std::string output(const std::string& dir, const std::string& name, const std::string& format);
    int width() const { return m_w; }
    int height() const { return m_h; }
    void destroy();
private:
    std::vector<uint8_t> m_canvas; // w*h*4 RGBA
    int m_w = 0, m_h = 0;
    std::mutex m_mtx;
};
