#include "regiondb.hpp"
#include "task.hpp"

static const std::string kConfigPath = "data/regions.conf";
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <cctype>
#include <windows.h>

static std::string trim(const std::string& s){ size_t a=0,b=s.size(); while(a<b&&isspace((unsigned char)s[a]))a++; while(b>a&&isspace((unsigned char)s[b-1]))b--; return s.substr(a,b-a); }

static std::string ansiToUtf8(const std::string& s){
    if (s.empty()) return s;
    int cp = GetACP();
    int wn = MultiByteToWideChar(cp, 0, s.c_str(), -1, nullptr, 0);
    if (wn <= 1) return s;
    std::wstring ws(wn, 0);
    MultiByteToWideChar(cp, 0, s.c_str(), -1, ws.data(), wn);
    int un = WideCharToMultiByte(CP_UTF8, 0, ws.data(), -1, nullptr, 0, nullptr, nullptr);
    if (un <= 1) return s;
    std::string us(un, 0);
    WideCharToMultiByte(CP_UTF8, 0, ws.data(), -1, us.data(), un, nullptr, nullptr);
    while (!us.empty() && us.back() == '\0') us.pop_back();
    return us;
}

static void printUsage(){
    std::cout <<
    "地图瓦片下载器 (C++ CLI)\n\n"
    "用法:\n"
    "  mapdl.exe download [options]   下载瓦片(可选 --merge 合并为整图)\n"
    "  mapdl.exe merge [options]      对已存在的瓦片按级别合并为整图\n"
    "  mapdl.exe help\n\n"
    "download 选项:\n"
    "  --minz <z> --maxz <z>    指定缩放级别\n"
    "  --bbox a,b,c,d           边界框:最小经度,最小纬度,最大经度,最大纬度(gcj02度数)\n"
    "  --region <name>            区域名(省/市/区县,支持中文名或adcode),读 regions.conf\n"
    "  --out <dir>              瓦片保存目录，默认 ./tiles\n"
    "  --proxy host:port        HTTP代理(默认直连，需要时填写 host:port)\n"
    "  --threads <N>            并发线程数(默认CPU核数)\n"
    "  --cover                  覆盖已存在的瓦片\n"
    "  --no-download            跳过下载阶段，仅对已存在瓦片执行合并(需配合 --merge)\n"
    "  --merge                  下载后按级别合并为整图\n"
    "  --errortype <0|1|2>      0=跳过错误,1=重试至成功,2=固定次数重试(默认1)\n"
    "  --retrytimes <N>         errortype=2时的重试次数\n"
    "\n"
    "merge 选项:\n"
    "  --in <dir>               已下载瓦片目录（含 z/x/y.png），默认 ./tiles\n"
    "  --out <dir>              合并整图输出目录，默认 <in>/tile-merge\n"
    "  --minz <z> --maxz <z>    指定缩放级别\n"
    "  --bbox a,b,c,d           边界框:最小经度,最小纬度,最大经度,最大纬度(gcj02度数)\n"
    "  --region <name>            区域名(省/市/区县,支持中文名或adcode),读 regions.conf\n"
    "  --threads <N>            并发线程数(默认CPU核数)\n"
    "  -h,--help                显示此帮助\n\n";
}

static std::vector<std::string> splitComma(const std::string& s){
    std::vector<std::string> out; std::stringstream ss(s); std::string t;
    while (std::getline(ss, t, ',')) out.push_back(trim(t));
    return out;
}

struct Args {
    std::string command = "download";
    int minz=-1, maxz=-1;
    bool haveBbox=false; double bbox[4]={0,0,0,0};
    std::string region;
    std::string out = "tiles";
    std::string proxy;
    int threads=0;
    bool cover=false;
    bool noDownload=false;
    bool merge=false;
    int errortype=1;
    int retrytimes=5;
};

static bool parseArgs(int argc, char** argv, Args& a){
    std::vector<std::string> av(argv+2, argv+argc);
    for (auto& arg : av) arg = ansiToUtf8(arg);
    auto next = [&](int& i, const std::string& s){
        if (i+1 >= (int)av.size()){ std::cerr << "缺少参数: " << s << "\n"; exit(2); }
        return av[++i];
    };
    for (int i=0;i<(int)av.size();++i){
        std::string s = av[i];
        if (s=="--minz") a.minz=std::stoi(next(i,s));
        else if (s=="--maxz") a.maxz=std::stoi(next(i,s));
        else if (s=="--bbox"){ auto v=splitComma(next(i,s)); if(v.size()!=4){std::cerr<<"--bbox需要4个数\n";return false;} for(int k=0;k<4;k++)a.bbox[k]=std::stod(v[k]); a.haveBbox=true; }
        else if (s=="--out") a.out=next(i,s);
        else if (s=="--region") a.region=next(i,s);
        else if (s=="--proxy") a.proxy=next(i,s);
        else if (s=="--threads") a.threads=std::stoi(next(i,s));
        else if (s=="--cover") a.cover=true;
        else if (s=="--no-download") a.noDownload=true;
        else if (s=="--merge") a.merge=true;
        else if (s=="--errortype") a.errortype=std::stoi(next(i,s));
        else if (s=="--retrytimes") a.retrytimes=std::stoi(next(i,s));
        else if (s=="-h"||s=="--help"){ a.command="help"; return true; }
        else { std::cerr << "未知参数: " << s << "\n"; return false; }
    }
    return true;
}

static void ensureDir(const std::string& p){ CreateDirectoryA(p.c_str(),NULL); }

static bool resolveRegion(Args& a){
    if (a.region.empty()) return true;
    const regiondb::Region* reg = regiondb::find(a.region);
    if (reg){
        a.bbox[0]=reg->minLng; a.bbox[1]=reg->minLat; a.bbox[2]=reg->maxLng; a.bbox[3]=reg->maxLat;
        a.haveBbox=true;
        std::cout << "[mapdl] 区域边界: " << reg->name << " (" << reg->minLng << "," << reg->minLat << "~" << reg->maxLng << "," << reg->maxLat << ")\n";
        return true;
    }
    std::cerr << "配置中未找到区域: " << a.region << "(请提供 --bbox 或确保 data/regions.conf 包含该区域)\n";
    return false;
}

static std::vector<MapPolygon> buildMapPolygons(const Args& a){
    if (!a.haveBbox){ std::cerr << "错误: 需要 --bbox\n"; exit(2); }
    LngLatPoint corners[4]={{a.bbox[0],a.bbox[1]},{a.bbox[2],a.bbox[1]},{a.bbox[2],a.bbox[3]},{a.bbox[0],a.bbox[3]}};
    std::vector<MercatorPoint> pts;
    for (auto& c:corners){ pts.push_back(GeoUtils::LngLat2Mercator(c)); }
    MapPolygon poly; poly.path = pts; return {poly};
}

static std::vector<int> prepareZooms(Args& a){
    if (a.minz<0||a.maxz<0){ std::cerr << "错误: 需要 --minz/--maxz\n"; return {}; }
    std::vector<int> zooms;
    for (int z=a.minz;z<=a.maxz;++z) zooms.push_back(z);
    if (zooms.empty()){ std::cerr << "错误: 没有指定缩放级别\n"; return {}; }
    return zooms;
}

static DownloadConfig setupConfig(const Args& a){
    DownloadConfig cfg;
    cfg.tileUrl = "https://webrd0{1-4}.is.autonavi.com/appmaptile?x={x}&y={y}&z={z}&lang=zh_cn&size=1&scl=1&style=8";
    cfg.pathStyleIndex = 3;
    cfg.imgType = 1;
    cfg.oriImgType = "png";
    cfg.savePath = a.out + "/";
    cfg.isCoverExists = a.cover;
    cfg.isMergeTile = a.merge;
    cfg.mergeFormat = "png";
    cfg.errorHandlerType = a.errortype;
    cfg.retryPasses = a.retrytimes;
    cfg.threads = a.threads;
    cfg.proxy = a.proxy;
    cfg.log = [](const std::string& s){ std::cout << "[mapdl] " << s << "\n"; std::cout.flush(); };
    return cfg;
}

static std::vector<LayerInst> buildLayers(const DownloadConfig& cfg, const std::vector<int>& zooms, const std::vector<MapPolygon>& polys){
    std::vector<LayerInst> layers;
    long total=0;
    for (int z : zooms){
        LayerInst inst = task::calcLayerInst(z, polys, cfg);
        if (inst.realCount==0){ std::cout << "[mapdl] 第"<<z<<"级在区域内无瓦片，跳过\n"; continue; }
        total += inst.realCount;
        layers.push_back(inst);
    }
    std::cout << "[mapdl] 计算完成：共 " << total << " 片 (各级别 " << layers.size() << ")\n";
    return layers;
}

static void downloadStage(std::vector<LayerInst>& layers, DownloadConfig& cfg){
    long downloadedTotal=0, errorsTotal=0;
    for (auto& inst : layers){
        auto errs = task::downloadLayer(inst, cfg);
        errs = task::errorRetry(inst, errs, cfg);
        long got = inst.realCount - (long)errs.size();
        downloadedTotal += got;
        errorsTotal += errs.size();
        std::cout << "[mapdl] 第"<<inst.z<<"级：下载 "<<got<<" / "<<inst.realCount
                  << "，错误 "<<errs.size()<<"\n";
    }
    std::cout << "[mapdl] 下载完成：成功 "<<downloadedTotal<<"，错误 "<<errorsTotal<<"\n";
}

static void mergeStage(const std::vector<LayerInst>& layers, const DownloadConfig& cfg){
    for (auto& inst : layers) task::mergeLayer(inst, cfg);
}

struct MergeArgs {
    std::string in = "tiles";
    std::string out = "";
    int minz=-1, maxz=-1;
    bool haveBbox=false; double bbox[4]={0,0,0,0};
    std::string region;
    int threads=0;
};

static bool parseMergeArgs(int argc, char** argv, MergeArgs& a){
    std::vector<std::string> av(argv+2, argv+argc);
    for (auto& arg : av) arg = ansiToUtf8(arg);
    auto next = [&](int& i, const std::string& s){
        if (i+1 >= (int)av.size()){ std::cerr << "缺少参数: " << s << "\n"; exit(2); }
        return av[++i];
    };
    for (int i=0;i<(int)av.size();++i){
        std::string s = av[i];
        if (s=="--in") a.in=next(i,s);
        else if (s=="--out") a.out=next(i,s);
        else if (s=="--minz") a.minz=std::stoi(next(i,s));
        else if (s=="--maxz") a.maxz=std::stoi(next(i,s));
        else if (s=="--bbox"){ auto v=splitComma(next(i,s)); if(v.size()!=4){std::cerr<<"--bbox需要4个数\n";return false;} for(int k=0;k<4;k++)a.bbox[k]=std::stod(v[k]); a.haveBbox=true; }
        else if (s=="--region") a.region=next(i,s);
        else if (s=="--threads") a.threads=std::stoi(next(i,s));
        else if (s=="-h"||s=="--help"){ return false; }
        else { std::cerr << "未知参数: " << s << "\n"; return false; }
    }
    return true;
}

static int runMerge(int argc, char** argv){
    for (int i = 2; i < argc; ++i)
        if (std::string(argv[i]) == "-h" || std::string(argv[i]) == "--help"){ printUsage(); return 0; }
    MergeArgs a;
    if (!parseMergeArgs(argc, argv, a)) return 1;
    if (a.minz<0||a.maxz<0){ std::cerr << "错误: 需要 --minz/--maxz\n"; return 2; }

    DownloadConfig cfg;
    cfg.inPath = a.in + "/";
    cfg.mergeOutDir = a.out.empty() ? (a.in + "/tile-merge/") : (a.out + "/");
    cfg.threads = a.threads;
    cfg.log = [](const std::string& s){ std::cout << "[mapdl] " << s << "\n"; std::cout.flush(); };

    if (!a.haveBbox && !a.region.empty()){
        const regiondb::Region* reg = regiondb::find(a.region);
        if (reg){
            a.bbox[0]=reg->minLng; a.bbox[1]=reg->minLat; a.bbox[2]=reg->maxLng; a.bbox[3]=reg->maxLat;
            a.haveBbox=true;
            std::cout << "[mapdl] 区域边界: " << reg->name << " (" << reg->minLng << "," << reg->minLat << "~" << reg->maxLng << "," << reg->maxLat << ")\n";
        } else {
            std::cerr << "配置中未找到区域: " << a.region << "(请提供 --bbox 或确保 data/regions.conf 包含该区域)\n"; return 2;
        }
    }
    if (!a.haveBbox){ std::cerr << "错误: 需要 --bbox 或 --region\n"; return 2; }

    LngLatPoint corners[4]={{a.bbox[0],a.bbox[1]},{a.bbox[2],a.bbox[1]},{a.bbox[2],a.bbox[3]},{a.bbox[0],a.bbox[3]}};
    std::vector<MercatorPoint> pts;
    for (auto& c:corners) pts.push_back(GeoUtils::LngLat2Mercator(c));
    MapPolygon poly; poly.path = pts;
    std::vector<MapPolygon> polys{poly};

    long errorsTotal=0;
    for (int z=a.minz;z<=a.maxz;++z){
        LayerInst inst = task::calcLayerInst(z, polys, cfg);
        if (inst.realCount==0){ std::cout << "[mapdl] 第"<<z<<"级在区域内无瓦片，跳过\n"; continue; }
        errorsTotal += inst.realCount;
        std::string path = task::mergeLayer(inst, cfg);
        (void)path;
    }
    std::cout << "[mapdl] 合并完成：共处理 " << errorsTotal << " 片\n";
    return 0;
}

int main(int argc, char** argv){
    if (argc < 2){ printUsage(); return 0; }
    std::string first = argv[1];
    regiondb::load(kConfigPath);
    if (first=="-h"||first=="--help"){ printUsage(); return 0; }
    if (first=="download"){
        Args a;
    try {
        if (!parseArgs(argc, argv, a)){ printUsage(); return 1; }
    } catch (const std::exception& e){
        std::cerr << "参数无效: " << e.what() << "\n";
        return 2;
    }
    if (a.command=="help"){ printUsage(); return 0; }

    if (!resolveRegion(a)) return 2;
    std::vector<int> zooms = prepareZooms(a);
    if (zooms.empty()) return 1;
    DownloadConfig cfg = setupConfig(a);

    ensureDir(cfg.savePath);
    std::vector<MapPolygon> polys;
    try {
        polys = buildMapPolygons(a);
    } catch (const std::exception& e){
        std::cerr << "坐标无效: " << e.what() << "\n";
        return 2;
    }

    std::vector<LayerInst> layers = buildLayers(cfg, zooms, polys);

    long errorsTotal=0;
    if (a.noDownload){
        std::cout << "[mapdl] 已跳过下载阶段，仅处理已存在的瓦片\n";
    } else {
        downloadStage(layers, cfg);
    }

    if (a.merge) mergeStage(layers, cfg);

    return errorsTotal>0 ? 1 : 0;
    }
    else if (first=="merge"){
        return runMerge(argc, argv);
    }
    printUsage();
    return 1;
}
