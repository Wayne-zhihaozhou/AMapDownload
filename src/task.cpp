#define NOMINMAX
#include "task.hpp"
#include "geo.hpp"
#include "http.hpp"
#include "url.hpp"
#include "merge.hpp"
#include <windows.h>
#include <thread>
#include <mutex>
#include <atomic>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <cstdint>
#include <cmath>

namespace task {
static int cpu_count(){
    SYSTEM_INFO si; GetSystemInfo(&si);
    if (si.dwNumberOfProcessors > 0) return (int)si.dwNumberOfProcessors;
    auto hc = std::thread::hardware_concurrency();
    return hc > 0 ? (int)hc : 4;
}

static int default_threads(){
    int t = cpu_count() * 4;
    if (t < 16) t = 16;
    if (t > 96) t = 96;
    return t;
}

static bool file_exists(const std::string& path){
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static void make_dirs_recursive(const std::string& dir){
    if (dir.empty()) return;
    for (size_t i = 1; i <= dir.size(); ++i){
        char c = (i <= dir.size()) ? dir[i-1] : '\0';
        if (c == '/' || c == '\\') {
            std::string sub = dir.substr(0, i);
            if (sub.size() > 2 && sub[1] == ':') CreateDirectoryA(sub.c_str(), NULL);
            else if (sub != "." && sub != "/") CreateDirectoryA(sub.c_str(), NULL);
        }
    }
}

static std::string path_style_of(const download_config& cfg){
    const auto& styles = url::path_styles;
    int idx = cfg.path_style_index;
    if (idx < 0 || idx >= (int)styles.size()) idx = 3;
    return styles[idx];
}

static bool save_tile_bytes(const std::vector<uint8_t>& data, const std::string& path_and_name, const download_config& cfg){
    (void)cfg;
    make_dirs_recursive(path_and_name);
    FILE* f = fopen(path_and_name.c_str(), "wb");
    if (!f) return false;
    size_t n = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), f);
    fclose(f);
    return n == data.size();
}

static std::string tile_base_of(const download_config& cfg){
    return !cfg.in_path.empty() ? cfg.in_path : cfg.save_path;
}

static std::string tile_path(const download_config& cfg, const std::string& style, int z, long x, long y){
    return tile_base_of(cfg) + url::get_file_path_name_no_suffix(style, z, x, y) + "." + url::get_image_file_suffix(cfg.img_type, cfg.ori_img_type);
}

task_block_divide block_divide(long x_start, long x_end, long y_start, long y_end, double d){
    task_block_divide r;
    long step = (long)d;
    if (step < 1) step = 1;
    for (long x = x_start; x <= x_end; x += step){
        std::array<long,2> br;
        br[0] = x;
        br[1] = std::min(x + step - 1, x_end);
        r.x_ranges.push_back(br);
    }
    for (long y = y_start; y <= y_end; y += step){
        std::array<long,2> br;
        br[0] = y;
        br[1] = std::min(y + step - 1, y_end);
        r.y_ranges.push_back(br);
    }
    return r;
}

static bool tile_in_any_polygon(const tile& t, const std::vector<map_polygon>& polygons){
    for (auto& p : polygons)
        if (geo_utils::is_tile_in_map_polygon(t, p) || geo_utils::is_map_polygon_in_tile(t, p)) return true;
    return false;
}

layer_inst calc_layer_inst(int zoom, const std::vector<map_polygon>& polygons, const download_config& cfg){
    (void)cfg;
    layer_inst inst; inst.z = zoom;
    inst.polygons = polygons;
    if (polygons.empty()) return inst;
    long n = 1L << zoom;
    const double rm = 20037508.342789244;
    double minx = 1e18, maxx = -1e18, miny = 1e18, maxy = -1e18;
    for (auto& poly : polygons)
        for (auto& mp : poly.path){
            minx = std::min(minx, mp.x); maxx = std::max(maxx, mp.x);
            miny = std::min(miny, mp.y); maxy = std::max(maxy, mp.y);
        }
    minx = std::max(minx, -rm); maxx = std::min(maxx, rm);
    miny = std::max(miny, -rm); maxy = std::min(maxy, rm);
    double x_frac_min = (minx / rm + 1.0) / 2.0;
    double x_frac_max = (maxx / rm + 1.0) / 2.0;
    double y_frac_top = (1.0 - miny / rm) / 2.0;
    double y_frac_bot = (1.0 - maxy / rm) / 2.0;
    long x_start = std::max(0L, (long)std::floor(x_frac_min * n));
    long x_end   = std::min((long)n - 1, (long)std::ceil(x_frac_max * n) - 1);
    long y_start = std::max(0L, (long)std::floor(std::min(y_frac_top, y_frac_bot) * n));
    long y_end   = std::min((long)n - 1, (long)std::ceil(std::max(y_frac_top, y_frac_bot) * n) - 1);
    if (x_end < x_start) x_end = x_start;
    if (y_end < y_start) y_end = y_start;
    inst.x_start = x_start; inst.x_end = x_end; inst.y_start = y_start; inst.y_end = y_end;

    long span_x = x_end - x_start + 1, span_y = y_end - y_start + 1;
    double d = 16.0;
    if (span_x < 64 && span_y < 64){
        double m = std::min((double)span_x, (double)span_y);
        if (m < 1.0) m = 1.0;
        d = m;
    }
    task_block_divide td = block_divide(x_start, x_end, y_start, y_end, d);

    long total_real = 0; int bi = 0;
    for (auto& xr : td.x_ranges)
        for (auto& yr : td.y_ranges){
            std::string name = "blk_" + std::to_string(bi++);
            block_range br;
            br.x0 = xr[0]; br.x1 = xr[1]; br.y0 = yr[0]; br.y1 = yr[1];
            long real = 0;
            for (long x = br.x0; x <= br.x1; ++x)
                for (long y = br.y0; y <= br.y1; ++y){
                    if (tile_in_any_polygon(geo_utils::get_tile(zoom, x, y), polygons)) ++real;
                }
            br.real_count = real; total_real += real;
            inst.blocks[name] = br;
        }
    inst.real_count = total_real;
    return inst;
}

std::map<std::string, error_tile> download_layer(layer_inst& inst, const download_config& cfg){
    std::map<std::string, error_tile> errors;
    int threads = cfg.threads > 0 ? cfg.threads : default_threads();
    struct tile_req { std::string block_name; int z; long x, y; };
    std::vector<tile_req> reqs;
    for (auto& kv : inst.blocks){
        const block_range& b = kv.second;
        if (b.real_count <= 0) continue;
        for (long x = b.x0; x <= b.x1; ++x)
            for (long y = b.y0; y <= b.y1; ++y){
                if (tile_in_any_polygon(geo_utils::get_tile(inst.z, x, y), inst.polygons))
                    reqs.push_back({kv.first, inst.z, x, y});
            }
    }
    std::atomic<size_t> idx{0};
    std::mutex mtx;
    auto worker = [&](){
        http_client http(cfg.proxy);
        while (true){
            size_t i = idx.fetch_add(1);
            if (i >= reqs.size()) break;
            const tile_req& r = reqs[i];
            bool saved = false;
            std::string style = path_style_of(cfg);
            std::string path_and_name = tile_path(cfg, style, r.z, r.x, r.y);
            if (!cfg.is_cover_exists && file_exists(path_and_name)){ saved = true; continue; }
            std::vector<std::string> bases = url::expand_url(cfg.tile_url);
            for (auto& base : bases){
                std::string u = url::get_dialect_url(base, r.z, r.x, r.y);
                http_res res = http.get_file_bytes(u, cfg.max_retry_per_tile);
                if (res.ok && !res.data.empty()){
                    if (save_tile_bytes(res.data, path_and_name, cfg)){ saved = true; break; }
                }
            }
            if (!saved)
                errors[std::to_string(r.z) + "_" + std::to_string(r.x) + "_" + std::to_string(r.y)] = error_tile{r.z, r.x, r.y, r.block_name};
        }
    };
    std::vector<std::thread> pool;
    int nt = std::min(threads, (int)reqs.size());
    if (nt < 1) nt = 1;
    for (int i = 0; i < nt; ++i) pool.emplace_back(worker);
    for (auto& t : pool) t.join();
    return errors;
}

std::map<std::string, error_tile> error_retry(layer_inst& inst, std::map<std::string, error_tile>& errors, const download_config& cfg){
    int type = cfg.error_handler_type;
    if (type == 0) return errors;
    const int k_max_rounds_type1 = 64;
    int max_rounds = (type == 2) ? std::max(1, cfg.retry_passes) : k_max_rounds_type1;
    int round = 0;
    while (!errors.empty()){
        if (round >= max_rounds) break;
        ++round;
        std::vector<std::pair<std::string, error_tile>> list(errors.begin(), errors.end());
        std::string style = path_style_of(cfg);
        int threads = cfg.threads > 0 ? cfg.threads : default_threads();
        std::mutex err_mtx;
        std::atomic<long> ok{0};
        auto worker = [&](const error_tile& et){
            http_client http(cfg.proxy);
            std::vector<std::string> bases = url::expand_url(cfg.tile_url);
            bool saved = false;
            for (auto& base : bases){
                std::string u = url::get_dialect_url(base, et.z, et.x, et.y);
                http_res res = http.get_file_bytes(u, cfg.max_retry_per_tile);
                if (res.ok && !res.data.empty()){
                    std::string path_and_name = tile_path(cfg, style, et.z, et.x, et.y);
                    if (save_tile_bytes(res.data, path_and_name, cfg)){ saved = true; break; }
                }
            }
            if (saved){ std::lock_guard<std::mutex> lk(err_mtx); ok++; }
        };
        std::vector<std::thread> pool;
        for (auto& et : list) pool.emplace_back(worker, et.second);
        for (auto& t : pool) t.join();
        std::map<std::string, error_tile> remaining;
        for (auto& kv : list){
            std::string path_and_name = tile_path(cfg, style, kv.second.z, kv.second.x, kv.second.y);
            if (!file_exists(path_and_name)) remaining[kv.first] = kv.second;
        }
        errors = remaining;
        if (cfg.log) cfg.log("瓦片重试，剩余 " + std::to_string(errors.size()) + " 张");
        if (type == 1 && !errors.empty()){
            long n = errors.size();
            Sleep(n >= 6 ? 1500 : (n >= 3 ? 3000 : 5000));
        }
    }
    return errors;
}

std::string merge_layer(const layer_inst& inst, const download_config& cfg){
    if (inst.z == 0) return "";
    long w = merge_engine::tile_w * (inst.x_end - inst.x_start + 1);
    long h = merge_engine::tile_h * (inst.y_end - inst.y_start + 1);
    if (w > 65535 || h > 65535) { if (cfg.log) cfg.log("合并图过大 " + std::to_string(w) + "x" + std::to_string(h) + "，跳过"); return ""; }
    merge_engine mat; mat.init((int)w, (int)h);
    std::string style = path_style_of(cfg);
    int threads = cfg.threads > 0 ? cfg.threads : cpu_count();
    std::atomic<long> next_idx{0};
    std::vector<std::string> names;
    for (auto& kv : inst.blocks) names.push_back(kv.first);
    auto worker = [&](){
        while (true){
            int i = next_idx.fetch_add(1);
            if (i >= (int)names.size()) break;
            const block_range& b = inst.blocks.at(names[i]);
            for (long x = b.x0; x <= b.x1; ++x)
                for (long y = b.y0; y <= b.y1; ++y){
                    tile t = geo_utils::get_tile(inst.z, x, y);
                    bool is_in = false;
                    for (auto& p : inst.polygons)
                        if (geo_utils::is_tile_in_map_polygon(t, p) || geo_utils::is_map_polygon_in_tile(t, p)) { is_in = true; break; }
                    long px = merge_engine::tile_w * (x - inst.x_start);
                    long py = merge_engine::tile_h * (y - inst.y_start);
                    std::string path_and_name = tile_path(cfg, style, inst.z, x, y);
                    mat.merge_tile_file(path_and_name, px, py, is_in);
                }
        }
    };
    if (cfg.log) cfg.log("正在合并 " + std::to_string(inst.z) + " 级地图，尺寸 " + std::to_string((int)w) + "x" + std::to_string((int)h));
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; ++i) pool.emplace_back(worker);
    for (auto& t : pool) t.join();
    std::string out_dir = cfg.merge_out_dir.empty() ? (tile_base_of(cfg) + "tile-merge" + "/") : cfg.merge_out_dir;
    std::string name = "z=" + std::to_string(inst.z);
    std::string path = mat.output(out_dir, name, cfg.merge_format);
    mat.destroy();
    if (cfg.log && !path.empty()) cfg.log("第 " + std::to_string(inst.z) + " 级合并完成 -> " + path);
    return path;
}
}
