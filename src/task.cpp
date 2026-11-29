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

// Task orchestration: tile calculation, threaded download, error retry, merge.
// Mirrors com.jmd.task.TaskStepFunc / TileCalculationTask / TileDownloadExecInst / TileMergeTask.

namespace task {
static int cpuCount(){
    SYSTEM_INFO si; GetSystemInfo(&si);
    if (si.dwNumberOfProcessors > 0) return (int)si.dwNumberOfProcessors;
    auto hc = std::thread::hardware_concurrency();
    return hc > 0 ? (int)hc : 4;
}

// Tile download is bound by connection setup, not CPU. Scale the default worker
// count well past core count so sockets stay busy, clamped to a sane ceiling.
static int defaultThreads(){
    int t = cpuCount() * 4;
    if (t < 16) t = 16;
    if (t > 96) t = 96;
    return t;
}

static bool fileExists(const std::string& path){
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static void makeDirsRecursive(const std::string& dir){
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

static std::string pathStyleOf(const DownloadConfig& cfg){
    const auto& styles = url::PATH_STYLES;
    int idx = cfg.pathStyleIndex;
    if (idx < 0 || idx >= (int)styles.size()) idx = 3;
    return styles[idx];
}

static bool saveTileBytes(const std::vector<uint8_t>& data, const std::string& pathAndName, const DownloadConfig& cfg){
    (void)cfg;
    makeDirsRecursive(pathAndName);
    FILE* f = fopen(pathAndName.c_str(), "wb");
    if (!f) return false;
    size_t n = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), f);
    fclose(f);
    return n == data.size();
}

static std::string tilePath(const DownloadConfig& cfg, const std::string& style, int z, long x, long y){
    return cfg.savePath + url::getFilePathNameNoSuffix(style, z, x, y) + "." + url::getImageFileSuffix(cfg.imgType, cfg.oriImgType);
}

TaskBlockDivide blockDivide(long xStart, long xEnd, long yStart, long yEnd, double d){
    TaskBlockDivide r;
    long step = (long)d;
    if (step < 1) step = 1;
    for (long x = xStart; x <= xEnd; x += step){
        std::array<long,2> br;
        br[0] = x;
        br[1] = std::min(x + step - 1, xEnd);
        r.xRanges.push_back(br);
    }
    for (long y = yStart; y <= yEnd; y += step){
        std::array<long,2> br;
        br[0] = y;
        br[1] = std::min(y + step - 1, yEnd);
        r.yRanges.push_back(br);
    }
    return r;
}

static bool tileInAnyPolygon(const Tile& t, const std::vector<MapPolygon>& polygons){
    for (auto& p : polygons)
        if (GeoUtils::isTileInMapPolygon(t, p) || GeoUtils::isMapPolygonInTile(t, p)) return true;
    return false;
}

LayerInst calcLayerInst(int zoom, const std::vector<MapPolygon>& polygons, const DownloadConfig& cfg){
    (void)cfg;
    LayerInst inst; inst.z = zoom;
    inst.polygons = polygons;
    if (polygons.empty()) return inst;
    long n = 1L << zoom;
    const double RM = 20037508.342789244;
    double minx = 1e18, maxx = -1e18, miny = 1e18, maxy = -1e18;
    for (auto& poly : polygons)
        for (auto& mp : poly.path){
            minx = std::min(minx, mp.x); maxx = std::max(maxx, mp.x);
            miny = std::min(miny, mp.y); maxy = std::max(maxy, mp.y);
        }
    minx = std::max(minx, -RM); maxx = std::min(maxx, RM);
    miny = std::max(miny, -RM); maxy = std::min(maxy, RM);
    double xFracMin = (minx / RM + 1.0) / 2.0;
    double xFracMax = (maxx / RM + 1.0) / 2.0;
    double yFracTop = (1.0 - miny / RM) / 2.0;   // top edge (smaller y index)
    double yFracBot = (1.0 - maxy / RM) / 2.0;    // bottom edge (larger y index)
    long xStart = std::max(0L, (long)std::floor(xFracMin * n));
    long xEnd   = std::min((long)n - 1, (long)std::ceil(xFracMax * n) - 1);
    long yStart = std::max(0L, (long)std::floor(std::min(yFracTop, yFracBot) * n));
    long yEnd   = std::min((long)n - 1, (long)std::ceil(std::max(yFracTop, yFracBot) * n) - 1);
    if (xEnd < xStart) xEnd = xStart;
    if (yEnd < yStart) yEnd = yStart;
    inst.xStart = xStart; inst.xEnd = xEnd; inst.yStart = yStart; inst.yEnd = yEnd;

    long spanX = xEnd - xStart + 1, spanY = yEnd - yStart + 1;
    double d = 16.0;
    if (spanX < 64 && spanY < 64){
        double m = std::min((double)spanX, (double)spanY);
        if (m < 1.0) m = 1.0;
        d = m;
    }
    TaskBlockDivide td = blockDivide(xStart, xEnd, yStart, yEnd, d);

    long totalReal = 0; int bi = 0;
    for (auto& xr : td.xRanges)
        for (auto& yr : td.yRanges){
            std::string name = "blk_" + std::to_string(bi++);
            BlockRange br;
            br.x0 = xr[0]; br.x1 = xr[1]; br.y0 = yr[0]; br.y1 = yr[1];
            long real = 0;
            for (long x = br.x0; x <= br.x1; ++x)
                for (long y = br.y0; y <= br.y1; ++y){
                    if (tileInAnyPolygon(GeoUtils::getTile(zoom, x, y), polygons)) ++real;
                }
            br.realCount = real; totalReal += real;
            inst.blocks[name] = br;
        }
    inst.realCount = totalReal;
    return inst;
}

std::map<std::string, ErrorTile> downloadLayer(LayerInst& inst, const DownloadConfig& cfg){
    std::map<std::string, ErrorTile> errors;
    int threads = cfg.threads > 0 ? cfg.threads : defaultThreads();
    struct TileReq { std::string blockName; int z; long x, y; };
    std::vector<TileReq> reqs;
    for (auto& kv : inst.blocks){
        const BlockRange& b = kv.second;
        if (b.realCount <= 0) continue;
        for (long x = b.x0; x <= b.x1; ++x)
            for (long y = b.y0; y <= b.y1; ++y){
                if (tileInAnyPolygon(GeoUtils::getTile(inst.z, x, y), inst.polygons))
                    reqs.push_back({kv.first, inst.z, x, y});
            }
    }
    std::atomic<size_t> idx{0};
    std::mutex mtx;
    auto worker = [&](){
        // One persistent connection pool per worker: tiles on the same host reuse
        // a single keep-alive socket instead of opening a new one each request.
        HttpClient http(cfg.proxy);
        while (true){
            size_t i = idx.fetch_add(1);
            if (i >= reqs.size()) break;
            const TileReq& r = reqs[i];
            bool saved = false;
            std::string style = pathStyleOf(cfg);
            std::string pathAndName = tilePath(cfg, style, r.z, r.x, r.y);
            // 默认跳过已存在的瓦片；--cover 才覆盖重下。
            if (!cfg.isCoverExists && fileExists(pathAndName)){ saved = true; continue; }
            std::vector<std::string> bases = url::expandUrl(cfg.tileUrl);
            for (auto& base : bases){
                std::string u = url::getDialectUrl(cfg.tileName, base, r.z, r.x, r.y);
                HttpRes res = http.getFileBytes(u, cfg.maxRetryPerTile);
                if (res.ok && !res.data.empty()){
                    if (saveTileBytes(res.data, pathAndName, cfg)){ saved = true; break; }
                }
            }
            if (!saved)
                errors[std::to_string(r.z) + "_" + std::to_string(r.x) + "_" + std::to_string(r.y)] = ErrorTile{r.z, r.x, r.y, r.blockName};
        }
    };
    std::vector<std::thread> pool;
    int nt = std::min(threads, (int)reqs.size());
    if (nt < 1) nt = 1;
    for (int i = 0; i < nt; ++i) pool.emplace_back(worker);
    for (auto& t : pool) t.join();
    return errors;
}

std::map<std::string, ErrorTile> errorRetry(LayerInst& inst, std::map<std::string, ErrorTile>& errors, const DownloadConfig& cfg){
    int type = cfg.errorHandlerType;
    if (type == 0) return errors; // skip
    // 上限保护：永远失败的瓦片不能无限重试。
    //   type==1: 重试至成功，但受 kMaxRoundsType1 限制。
    //   type==2: 最多重试 retryPasses 轮后放弃。
    const int kMaxRoundsType1 = 64;
    int maxRounds = (type == 2) ? std::max(1, cfg.retryPasses) : kMaxRoundsType1;
    int round = 0;
    while (!errors.empty()){
        if (round >= maxRounds) break;
        ++round;
        std::vector<std::pair<std::string, ErrorTile>> list(errors.begin(), errors.end());
        std::string style = pathStyleOf(cfg);
        int threads = cfg.threads > 0 ? cfg.threads : defaultThreads();
        std::mutex errMtx;
        std::atomic<long> ok{0};
        auto worker = [&](const ErrorTile& et){
            HttpClient http(cfg.proxy);
            // 与主下载一致，先展开子域占位符({1-4}/{a-c})。
            std::vector<std::string> bases = url::expandUrl(cfg.tileUrl);
            bool saved = false;
            for (auto& base : bases){
                std::string u = url::getDialectUrl(cfg.tileName, base, et.z, et.x, et.y);
                HttpRes res = http.getFileBytes(u, cfg.maxRetryPerTile);
                if (res.ok && !res.data.empty()){
                    std::string pathAndName = tilePath(cfg, style, et.z, et.x, et.y);
                    if (saveTileBytes(res.data, pathAndName, cfg)){ saved = true; break; }
                }
            }
            if (saved){ std::lock_guard<std::mutex> lk(errMtx); ok++; }
        };
        // simple fan-out over error tiles
        std::vector<std::thread> pool;
        for (auto& et : list) pool.emplace_back(worker, et.second);
        for (auto& t : pool) t.join();
        // recompute remaining errors by checking files
        std::map<std::string, ErrorTile> remaining;
        for (auto& kv : list){
            std::string pathAndName = tilePath(cfg, style, kv.second.z, kv.second.x, kv.second.y);
            if (!fileExists(pathAndName)) remaining[kv.first] = kv.second;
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

std::string mergeLayer(const LayerInst& inst, const DownloadConfig& cfg){
    if (inst.z == 0) return "";
    long w = MergeEngine::TILE_W * (inst.xEnd - inst.xStart + 1);
    long h = MergeEngine::TILE_H * (inst.yEnd - inst.yStart + 1);
    if (w > 65535 || h > 65535) { if (cfg.log) cfg.log("合并图过大 " + std::to_string(w) + "x" + std::to_string(h) + "，跳过"); return ""; }
    MergeEngine mat; mat.init((int)w, (int)h);
    std::string style = pathStyleOf(cfg);
    int threads = cfg.threads > 0 ? cfg.threads : cpuCount();
    // distribute blocks across threads by iterating tile ranges
    std::atomic<long> nextIdx{0};
    std::vector<std::string> names;
    for (auto& kv : inst.blocks) names.push_back(kv.first);
    auto worker = [&](){
        while (true){
            int i = nextIdx.fetch_add(1);
            if (i >= (int)names.size()) break;
            const BlockRange& b = inst.blocks.at(names[i]);
            for (long x = b.x0; x <= b.x1; ++x)
                for (long y = b.y0; y <= b.y1; ++y){
                    Tile t = GeoUtils::getTile(inst.z, x, y);
                    bool isIn = false;
                    for (auto& p : inst.polygons)
                        if (GeoUtils::isTileInMapPolygon(t, p) || GeoUtils::isMapPolygonInTile(t, p)) { isIn = true; break; }
                    long px = MergeEngine::TILE_W * (x - inst.xStart);
                    long py = MergeEngine::TILE_H * (y - inst.yStart);
                    std::string pathAndName = tilePath(cfg, style, inst.z, x, y);
                    mat.mergeTileFile(pathAndName, px, py, isIn);
                }
        }
    };
    if (cfg.log) cfg.log("正在合并 " + std::to_string(inst.z) + " 级地图，尺寸 " + std::to_string((int)w) + "x" + std::to_string((int)h));
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; ++i) pool.emplace_back(worker);
    for (auto& t : pool) t.join();
    std::string outDir = cfg.savePath + "tile-merge" + "/";
    std::string name = "z=" + std::to_string(inst.z);
    std::string path = mat.output(outDir, name, cfg.mergeFormat);
    mat.destroy();
    if (cfg.log && !path.empty()) cfg.log("第 " + std::to_string(inst.z) + " 级合并完成 -> " + path);
    return path;
}
}