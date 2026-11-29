#include "merge.hpp"
#include "img.hpp"
#include <string>
#include <windows.h>

static void makeDirs(const std::string& path){
    size_t start = 0;
    while ((start = path.find('/', start)) != std::string::npos){
        std::string sub = path.substr(0, start);
        if (!sub.empty() && sub != ".") CreateDirectoryA(sub.c_str(), NULL);
        start++;
    }
}

MergeEngine::MergeEngine() {}

void MergeEngine::init(int width, int height){
    m_w = width; m_h = height;
    m_canvas.assign((size_t)width * height * 4, 0);
}

void MergeEngine::mergeTile(const std::vector<uint8_t>& rgba, int w, int h, long posX, long posY, bool flag){
    if (!flag || w<=0 || h<=0) return;
    std::lock_guard<std::mutex> lk(m_mtx);
    for (int dy=0; dy<h; ++dy){
        long row = posY + dy;
        if (row < 0 || row >= m_h) continue;
        for (int dx=0; dx<w; ++dx){
            long col = posX + dx;
            if (col < 0 || col >= m_w) continue;
            size_t dst = (size_t)(row * m_w + col) * 4;
            size_t src = ((size_t)dy * w + dx) * 4;
            m_canvas[dst]   = rgba[src];
            m_canvas[dst+1] = rgba[src+1];
            m_canvas[dst+2] = rgba[src+2];
            m_canvas[dst+3] = rgba[src+3];
        }
    }
}

void MergeEngine::mergeTileFile(const std::string& pathAndName, long posX, long posY, bool flag){
    RgbaImage im = img::readTile(pathAndName);
    if (!im.ok) return;
    mergeTile(im.px, im.w, im.h, posX, posY, flag);
}

std::string MergeEngine::output(const std::string& dir, const std::string& name, const std::string& format){
    if ((long)m_w > 65535 || (long)m_h > 65535) return ""; // encode limit
    makeDirs(dir);
    std::string out = dir + name + "." + format;
    RgbaImage im; im.w=m_w; im.h=m_h; im.px=m_canvas; im.ok=true;
    bool ok = img::writeImage(im, out, format);
    return ok ? out : "";
}

void MergeEngine::destroy(){ m_canvas.clear(); m_canvas.shrink_to_fit(); m_w=m_h=0; }
