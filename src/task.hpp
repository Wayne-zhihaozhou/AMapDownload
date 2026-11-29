#pragma once
#include "geo.hpp"
#include <vector>
#include <map>
#include <string>
#include <functional>

struct BlockRange {
    long x0, x1, y0, y1;
    std::string name;
    long realCount = 0;
};

struct TaskBlockDivide {
    std::vector<std::array<long,2>> xRanges, yRanges;
};

struct LayerInst {
    int z = 0;
    std::vector<MapPolygon> polygons;
    long xStart=0, xEnd=0, yStart=0, yEnd=0;
    long realCount = 0;
    std::map<std::string, BlockRange> blocks;
};

struct ErrorTile { int z; long x, y; std::string blockName; };

struct DownloadConfig {
    std::vector<int> zooms;
    std::vector<MapPolygon> polygons;
    std::string tileUrl = "";
    int pathStyleIndex = 3;
    int imgType = 1;
    std::string oriImgType = "png";
    std::string savePath = "";
    std::string inPath = "";
    std::string mergeOutDir = "";
    bool isCoverExists = false;
    bool isMergeTile = false;
    std::string mergeFormat = "png";
    int errorHandlerType = 1;
    int maxRetryPerTile = 3;
    int retryPasses = 5;
    int threads = 0;
    std::string proxy = "";
    std::function<void(const std::string&)> log;
};

namespace task {
    TaskBlockDivide blockDivide(long xStart, long xEnd, long yStart, long yEnd, double d);

    LayerInst calcLayerInst(int zoom, const std::vector<MapPolygon>& polygons, const DownloadConfig& cfg);

    std::map<std::string, ErrorTile> downloadLayer(LayerInst& inst, const DownloadConfig& cfg);

    std::map<std::string, ErrorTile> errorRetry(LayerInst& inst, std::map<std::string, ErrorTile>& errors, const DownloadConfig& cfg);

    std::string mergeLayer(const LayerInst& inst, const DownloadConfig& cfg);
}
#include <array>
