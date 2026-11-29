#pragma once
#include "geo.hpp"
#include <vector>
#include <map>
#include <string>
#include <functional>

// Task orchestration: tile calculation, threaded download, error retry, merge. Mirrors
// com.jmd.task.TaskStepFunc / TileCalculationTask / TileDownloadExecInst / TileMergeTask.

struct BlockRange {
    long x0, x1, y0, y1;      // inclusive tile indices relative to layer origin added by caller
    std::string name;
    long realCount = 0;
    long allCount = 0;
};

struct TaskBlockDivide {
    std::vector<std::array<long,2>> xRanges, yRanges;
    long countX = 0, countY = 0;
};

struct LayerInst {
    int z = 0;
    std::vector<MapPolygon> polygons;
    long xStart=0, xEnd=0, yStart=0, yEnd=0;
    long realCount = 0, allCount = 0;
    bool needMerge = false;
    std::map<std::string, BlockRange> blocks;
};

struct ErrorTile { int z; long x, y; std::string blockName; };

struct DownloadConfig {
    std::vector<int> zooms;
    std::vector<MapPolygon> polygons;
    std::string tileUrl = "";
    std::string tileName = "Custom";
    int pathStyleIndex = 3;
    int imgType = 1;            // 1=png,2=webp,4/5/6=jpg(var quality),0=orig
    std::string oriImgType = "png";
    std::string savePath = "";
    bool isCoverExists = false;
    bool isMergeTile = false;
    std::string mergeFormat = "png";
    int errorHandlerType = 1;   // 0=skip,1=retry-until-ok,2=fixed-retry
    int maxRetryPerTile = 3;
    int retryPasses = 5;        // for errorHandlerType==2
    int threads = 0;            // 0 => auto (cpu count)
    std::string proxy = "";
    float jpgQuality = 0.9f;
    std::function<void(const std::string&)> log;
};

namespace task {
    TaskBlockDivide blockDivide(long xStart, long xEnd, long yStart, long yEnd, double d);

    // Build per-zoom layer instances (tile ranges + counts). Throws on cancellation not needed for CLI.
    LayerInst calcLayerInst(int zoom, const std::vector<MapPolygon>& polygons, const DownloadConfig& cfg);

    // Download one layer's tiles into savePath using `threads` workers. Returns error tiles.
    std::map<std::string, ErrorTile> downloadLayer(LayerInst& inst, const DownloadConfig& cfg);

    // Retry failed tiles per errorHandlerType. Returns remaining errors.
    std::map<std::string, ErrorTile> errorRetry(LayerInst& inst, std::map<std::string, ErrorTile>& errors, const DownloadConfig& cfg);

    // Merge one layer into a big image; returns output path or "".
    std::string mergeLayer(const LayerInst& inst, const DownloadConfig& cfg);
}
#include <array>
