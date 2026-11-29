#include "geo.hpp"
#include "provider.hpp"
#include "task.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <cctype>
#include <windows.h>

static std::string trim(const std::string& s){ size_t a=0,b=s.size(); while(a<b&&isspace((unsigned char)s[a]))a++; while(b>a&&isspace((unsigned char)s[b-1]))b--; return s.substr(a,b-a); }

static void printUsage(){
    std::cout <<
    "地图瓦片下载器 (C++ CLI)\n\n"
    "用法:\n"
    "  mapdl.exe download [options]\n"
    "  mapdl.exe list\n"
    "  mapdl.exe help\n\n"
    "download 选项:\n"
    "  --provider <name>        内置图层(用 list 查看)，或与 --url 一起使用\n"
    "  --url <template>         自定义瓦片URL模板，含 {z}/{x}/{y} 与 {a-z}/{1-9} 子域\n"
    "  --name <name>            图层名(影响Bing/Tencent方言URL)，默认 Custom\n"
    "  --zooms <10,11,12>       指定缩放级别(逗号分隔)\n"
    "  --minz <z> --maxz <z>    或用范围表示缩放级别\n"
    "  --bbox a,b,c,d           边界框:最小经度,最小纬度,最大经度,最大纬度(WGS84度数)\n"
    "  --poly lng,lat;lng,lat... 多边形顶点(逗号或分号分隔)，自动闭合\n"
    "  --out <dir>              瓦片保存目录，默认 ./tiles\n"
    "  --format png|jpg         输出格式(同时决定单片与合并格式;内置头仅支持PNG/JPEG)\n"
    "  --pathstyle <0..3>       文件路径模板索引(默认3)\n"
    "  --coord wgs84|gcj02      输入坐标系统(默认wgs84)\n"
    "  --proxy host:port        HTTP代理(默认直连，需要时填写 host:port)\n"
    "  --threads <N>            并发线程数(默认CPU核数)\n"
    "  --jpgquality <0..1>      JPG质量(默认0.9)\n"
    "  --cover                  覆盖已存在的瓦片\n"
    "  --merge                  下载后按级别合并为整图\n"
    "  --errortype <0|1|2>      0=跳过错误,1=重试至成功,2=固定次数重试(默认1)\n"
    "  --retrytimes <N>         errortype=2时的重试次数\n"
    "  -h,--help                显示此帮助\n";
}

static std::vector<std::string> splitComma(const std::string& s){
    std::vector<std::string> out; std::stringstream ss(s); std::string t;
    while (std::getline(ss, t, ',')) out.push_back(trim(t));
    return out;
}

struct Args {
    std::string command = "download";
    std::string provider;
    std::string url;
    std::string name = "Custom";
    std::vector<int> zooms;
    int minz=-1, maxz=-1;
    bool haveBbox=false; double bbox[4]={0,0,0,0};
    std::string poly;
    std::string out = "tiles";
    std::string format = "png";
    int pathstyle=3;
    int coordSystem=0;
    std::string proxy;
    int threads=0;
    float jpgQuality=0.9f;
    bool cover=false;
    bool merge=false;
    int errortype=1;
    int retrytimes=5;
};

static bool parseArgs(int argc, char** argv, Args& a){
    std::vector<std::string> av(argv+2, argv+argc);
    auto next = [&](int& i, const std::string& s){
        if (i+1 >= (int)av.size()){ std::cerr << "缺少参数: " << s << "\n"; exit(2); }
        return av[++i];
    };
    for (int i=0;i<(int)av.size();++i){
        std::string s = av[i];
        if (s=="--provider") a.provider=next(i,s);
        else if (s=="--url") a.url=next(i,s);
        else if (s=="--name") a.name=next(i,s);
        else if (s=="--zooms"){ for(auto t:splitComma(next(i,s))) if(!t.empty()) a.zooms.push_back(std::stoi(t)); }
        else if (s=="--minz") a.minz=std::stoi(next(i,s));
        else if (s=="--maxz") a.maxz=std::stoi(next(i,s));
        else if (s=="--bbox"){ auto v=splitComma(next(i,s)); if(v.size()!=4){std::cerr<<"--bbox需要4个数\n";return false;} for(int k=0;k<4;k++)a.bbox[k]=std::stod(v[k]); a.haveBbox=true; }
        else if (s=="--poly") a.poly=next(i,s);
        else if (s=="--out") a.out=next(i,s);
        else if (s=="--format"){ a.format=next(i,s); for(auto&c:a.format)c=(char)tolower((unsigned char)c); }
        else if (s=="--pathstyle") a.pathstyle=std::stoi(next(i,s));
        else if (s=="--coord"){ std::string c=next(i,s); for(auto&x:c)x=(char)tolower((unsigned char)x); a.coordSystem=(c=="gcj02"?1:0); }
        else if (s=="--proxy") a.proxy=next(i,s);
        else if (s=="--threads") a.threads=std::stoi(next(i,s));
        else if (s=="--jpgquality") a.jpgQuality=(float)std::stod(next(i,s));
        else if (s=="--cover") a.cover=true;
        else if (s=="--merge") a.merge=true;
        else if (s=="--errortype") a.errortype=std::stoi(next(i,s));
        else if (s=="--retrytimes") a.retrytimes=std::stoi(next(i,s));
        else if (s=="-h"||s=="--help"){ a.command="help"; return true; }
        else if (s=="list"){ a.command="list"; }
        else { std::cerr << "未知参数: " << s << "\n"; return false; }
    }
    return true;
}

static std::vector<MapPolygon> buildMapPolygons(const Args& a){
    std::vector<MercatorPoint> pts;
    if (!a.poly.empty()){
        std::string s = a.poly;
        for (auto& c : s) if (c==';'||c=='，') c=',';
        auto pairs = splitComma(s);
        for (size_t i=0;i+1<pairs.size();i+=2){
            if(pairs[i].empty()||pairs[i+1].empty()) continue;
            LngLatPoint p(std::stod(pairs[i]),std::stod(pairs[i+1]));
            if (a.coordSystem==1) p = GeoUtils::gcj02_To_wgs84(p);
            pts.push_back(GeoUtils::LngLat2Mercator(p));
        }
    } else if (a.haveBbox){
        LngLatPoint corners[4]={{a.bbox[0],a.bbox[1]},{a.bbox[2],a.bbox[1]},{a.bbox[2],a.bbox[3]},{a.bbox[0],a.bbox[3]}};
        for (auto& c:corners){ LngLatPoint p(c.lng,c.lat); if(a.coordSystem==1)p=GeoUtils::gcj02_To_wgs84(p); pts.push_back(GeoUtils::LngLat2Mercator(p)); }
    } else { std::cerr << "错误: 需要 --bbox 或 --poly\n"; exit(2); }
    MapPolygon poly; poly.path = pts; return {poly};
}

static void ensureDir(const std::string& p){ CreateDirectoryA(p.c_str(),NULL); }

int main(int argc, char** argv){
    if (argc < 2){ printUsage(); return 0; }
    std::string first = argv[1];
    if (first=="-h"||first=="--help"){ printUsage(); return 0; }
    if (first=="list"){
        std::cout << "可用图层:\n";
        for (auto& p : provider::all()) std::cout << "  " << p.alias << " / " << p.name << " : " << p.note << "\n";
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

    DownloadConfig cfg;
    const Provider* prov = nullptr;
    if (!a.provider.empty()){
        prov = provider::findByName(a.provider);
        if (!prov){ std::cerr << "未知图层: " << a.provider << "\n"; return 1; }
        cfg.tileUrl = prov->baseUrl; cfg.tileName = prov->name;
        cfg.pathStyleIndex = prov->pathStyleIndex; cfg.imgType = prov->imgType;
        cfg.oriImgType = prov->oriImgType;
    } else if (!a.url.empty()){
        cfg.tileUrl = a.url; cfg.tileName = a.name;
    } else {
        std::cerr << "错误: 需要 --provider 或 --url\n"; return 1;
    }

    if (a.zooms.empty()){
        if (a.minz<0||a.maxz<0){ std::cerr << "错误: 需要 --zooms 或 --minz/--maxz\n"; return 1; }
        for (int z=a.minz;z<=a.maxz;++z) a.zooms.push_back(z);
    }
    if (a.zooms.empty()){ std::cerr << "错误: 没有指定缩放级别\n"; return 1; }

    cfg.tileName = a.name;
    cfg.pathStyleIndex = a.pathstyle;
    // bundled stb supports PNG and JPEG only (WebP/TIFF need libwebp/libtiff)
    if (a.format=="jpg") { cfg.imgType=6; cfg.oriImgType="png"; }
    else { cfg.imgType=1; cfg.oriImgType="png"; }
    cfg.savePath = a.out + "/";
    cfg.isCoverExists = a.cover;
    cfg.isMergeTile = a.merge;
    cfg.mergeFormat = (a.format=="jpg")?"jpg":"png";
    cfg.errorHandlerType = a.errortype;
    cfg.retryPasses = a.retrytimes;
    cfg.threads = a.threads;
    cfg.proxy = a.proxy;
    cfg.jpgQuality = a.jpgQuality;


    cfg.log = [](const std::string& s){ std::cout << "[mapdl] " << s << "\n"; std::cout.flush(); };

    ensureDir(cfg.savePath);
    std::vector<MapPolygon> polys;
    try {
        polys = buildMapPolygons(a);
    } catch (const std::exception& e){
        std::cerr << "坐标无效: " << e.what() << "\n";
        return 2;
    }

    long totalTiles = 0;
    std::vector<LayerInst> layers;
    for (int z : a.zooms){
        LayerInst inst = task::calcLayerInst(z, polys, cfg);
        if (inst.realCount==0){ std::cout << "[mapdl] 第"<<z<<"级在区域内无瓦片，跳过\n"; continue; }
        totalTiles += inst.realCount;
        layers.push_back(inst);
    }
    std::cout << "[mapdl] 计算完成：共 " << totalTiles << " 片 (各级别 " << layers.size() << ")\n";

    long downloadedTotal=0, errorsTotal=0;
    for (auto& inst : layers){
        auto errs = task::downloadLayer(inst, cfg);
        errs = task::errorRetry(inst, errs, cfg);
        long got = inst.realCount - (long)errs.size();
        downloadedTotal += got;
        errorsTotal += errs.size();
        std::cout << "[mapdl] 第"<<inst.z<<"级：下载 "<<got<<" / "<<inst.realCount
                  << "，错误 "<<errs.size()<<"\n";
        if (cfg.isMergeTile){ task::mergeLayer(inst, cfg); }
    }
    std::cout << "[mapdl] 完成：成功 "<<downloadedTotal<<"，错误 "<<errorsTotal<<"，目录 "<<cfg.savePath<<"\n";
    return errorsTotal>0 ? 1 : 0;
}
