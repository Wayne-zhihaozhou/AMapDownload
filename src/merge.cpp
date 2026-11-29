#include "merge.hpp"
#include "img.hpp"
#include <string>
#include <windows.h>

static void make_dirs(const std::string& path){
    size_t start = 0;
    while ((start = path.find('/', start)) != std::string::npos){
        std::string sub = path.substr(0, start);
        if (!sub.empty() && sub != ".") CreateDirectoryA(sub.c_str(), NULL);
        start++;
    }
}

merge_engine::merge_engine() {}

void merge_engine::init(int width, int height){
    m_w_ = width; m_h_ = height;
    m_canvas_.assign((size_t)width * height * 4, 0);
}

void merge_engine::merge_tile(const std::vector<uint8_t>& rgba, int w, int h, long pos_x, long pos_y, bool flag){
    if (!flag || w<=0 || h<=0) return;
    std::lock_guard<std::mutex> lk(m_mtx_);
    for (int dy=0; dy<h; ++dy){
        long row = pos_y + dy;
        if (row < 0 || row >= m_h_) continue;
        for (int dx=0; dx<w; ++dx){
            long col = pos_x + dx;
            if (col < 0 || col >= m_w_) continue;
            size_t dst = (size_t)(row * m_w_ + col) * 4;
            size_t src = ((size_t)dy * w + dx) * 4;
            m_canvas_[dst]   = rgba[src];
            m_canvas_[dst+1] = rgba[src+1];
            m_canvas_[dst+2] = rgba[src+2];
            m_canvas_[dst+3] = rgba[src+3];
        }
    }
}

void merge_engine::merge_tile_file(const std::string& path_and_name, long pos_x, long pos_y, bool flag){
    rgba_image im = img::read_tile(path_and_name);
    if (!im.ok) return;
    merge_tile(im.px, im.w, im.h, pos_x, pos_y, flag);
}

std::string merge_engine::output(const std::string& dir, const std::string& name, const std::string& format){
    if ((long)m_w_ > 65535 || (long)m_h_ > 65535) return "";
    make_dirs(dir);
    std::string out = dir + name + "." + format;
    rgba_image im; im.w=m_w_; im.h=m_h_; im.px=m_canvas_; im.ok=true;
    bool ok = img::write_image(im, out);
    return ok ? out : "";
}

void merge_engine::destroy(){ m_canvas_.clear(); m_canvas_.shrink_to_fit(); m_w_=m_h_=0; }
