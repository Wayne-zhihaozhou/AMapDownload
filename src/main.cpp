#include "amap.hpp"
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
    "  mapdl.exe download [options]\n"
    "  mapdl.exe regionbbox <name>\n"
    "  mapdl.exe export <path> --key <KEY>\n"
    "  mapdl.exe help\n\n"
    "download 选项:\n"
    "  --minz <z> --maxz <z>    指定缩放级别\n"
    "  --bbox a,b,c,d           边界框:最小经度,最小纬度,最大经度,最大纬度(gcj02度数)\n"
    "  --region <name>            区域名(省/市/区县,支持中文名或adcode),优先读 regions.conf,未找到且给了--key时向高德实时查询\n"
    "  --key <KEY>                高德 Web服务 API Key(--region 未在配置中找到时用)\n"
    "  --out <dir>              瓦片保存目录，默认 ./tiles\n"
    "  --proxy host:port        HTTP代理(默认直连，需要时填写 host:port)\n"
    "  --threads <N>            并发线程数(默认CPU核数)\n"
    "  --cover                  覆盖已存在的瓦片\n"
    "  --no-download            跳过下载阶段，仅对已存在瓦片执行合并(需配合 --merge)\n"
    "  --merge                  下载后按级别合并为整图\n"
    "  --errortype <0|1|2>      0=跳过错误,1=重试至成功,2=固定次数重试(默认1)\n"
    "  --retrytimes <N>         errortype=2时的重试次数\n"
    "  -h,--help                显示此帮助\n\n"
    "regionbbox 选项:\n"
    "  regionbbox <name>          按名称向高德查询精确边界框(gcj02)并打印,需 --key\n\n"
    "export 选项:\n"
    "  export <path>              从高德拉取全部省/市/区县矩形框,保存为JSON配置文件(如 data/regions.conf),需 --key\n";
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
    std::string key;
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
        else if (s=="--key") a.key=next(i,s);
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
    if (!a.key.empty()){
        AmapResult r = amap::fetchDistrictBBox(a.region, a.key);
        if (r.ok){
            a.bbox[0]=r.minLng; a.bbox[1]=r.minLat; a.bbox[2]=r.maxLng; a.bbox[3]=r.maxLat;
            a.haveBbox=true;
            std::cout << "[mapdl] 高德实时边界: " << r.placeName << " (" << r.minLng << "," << r.minLat << "~" << r.maxLng << "," << r.maxLat << ") center=" << r.center << "\n";
            return true;
        }
        std::cerr << "区域未在配置中找到,且高德查询失败(" << r.info << "): " << a.region << "\n";
        return false;
    }
    std::cerr << "配置中未找到区域: " << a.region << "(运行 export 生成配置,或提供 --key 实时查询)\n";
    return false;
}

static std::vector<MapPolygon> buildMapPolygons(const Args& a){
    if (!a.haveBbox){ std::cerr << "错误: 需要 --bbox\n"; exit(2); }
    LngLatPoint corners[4]={{a.bbox[0],a.bbox[1]},{a.bbox[2],a.bbox[1]},{a.bbox[2],a.bbox[3]},{a.bbox[0],a.bbox[3]}};
    std::vector<MercatorPoint> pts;
    for (auto& c:corners){ LngLatPoint p(c.lng,c.lat); p=GeoUtils::gcj02_To_wgs84(p); pts.push_back(GeoUtils::LngLat2Mercator(p)); }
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

int main(int argc, char** argv){
    if (argc < 2){ printUsage(); return 0; }
    std::string first = argv[1];
    regiondb::load(kConfigPath);
    if (first=="-h"||first=="--help"){ printUsage(); return 0; }
    if (first=="export"){
        std::string outPath = (argc >= 3) ? ansiToUtf8(argv[2]) : "";
        std::string key;
        for (int i = 3; i < argc; ++i){
            std::string s = ansiToUtf8(argv[i]);
            if (s == "--key" && i + 1 < argc) key = ansiToUtf8(argv[i + 1]);
        }
        if (outPath.empty()){ std::cerr << "用法: mapdl.exe export <path> --key <KEY>\n"; return 2; }
        if (key.empty()){ std::cerr << "错误: export 需要 --key\n"; return 2; }
        std::cout << "[mapdl] 正在从高德拉取省/市/区县边界(可能需要数分钟)...\n";
        bool ok = amap::exportConfig(key, outPath);
        if (!ok){ std::cerr << "导出失败,请检查 --key 是否正确\n"; return 1; }
        std::cout << "[mapdl] 已导出到 " << outPath << "\n";
        return 0;
    }
    if (first=="regionbbox"){
        std::string name = (argc >= 3) ? ansiToUtf8(argv[2]) : "";
        std::string key;
        for (int i = 3; i < argc; ++i){
            std::string s = ansiToUtf8(argv[i]);
            if (s == "--key" && i + 1 < argc) key = ansiToUtf8(argv[i + 1]);
        }
        if (name.empty()){ std::cerr << "用法: mapdl.exe regionbbox <名称> --key <KEY>\n"; return 2; }
        if (key.empty()){ std::cerr << "错误: regionbbox 需要 --key\n"; return 2; }
        AmapResult r = amap::fetchDistrictBBox(name, key);
        if (!r.ok){ std::cerr << "高德边界查询失败(" << r.info << "): " << name << "\n"; return 2; }
        std::cout << name << " : (" << r.minLng << "," << r.minLat << "~" << r.maxLng << "," << r.maxLat << ") center=" << r.center << "\n";
        return 0;
    }
    if (first!="download"){ printUsage(); return 1; }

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
