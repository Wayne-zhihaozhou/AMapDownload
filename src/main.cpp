#include "regiondb.hpp"
#include "task.hpp"

static const std::string k_config_path = "amap-region-simplified.json";
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <cctype>
#include <windows.h>

static std::string trim(const std::string& s){ size_t a=0,b=s.size(); while(a<b&&isspace((unsigned char)s[a]))a++; while(b>a&&isspace((unsigned char)s[b-1]))b--; return s.substr(a,b-a); }

static std::string ansi_to_utf8(const std::string& s){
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

static void print_usage(){
    std::cout <<
    "地图瓦片下载器 (C++ CLI)\n\n"
    "用法:\n"
    "  amap-download.exe download [options]\n"
    "  amap-download.exe help\n\n"
    "download 选项:\n"
    "  --minz <z> --maxz <z>    指定缩放级别\n"
    "  --bbox a,b,c,d           边界框:最小经度,最小纬度,最大经度,最大纬度(gcj02度数)\n"
    "  --region <name>            区域名(省/市/区县,支持中文名或adcode),读 amap-region-simplified.json\n"
    "  --out <dir>              瓦片保存目录，默认 ./tiles\n"
    "  --proxy host:port        HTTP代理(默认直连，需要时填写 host:port)\n"
    "  --threads <N>            并发线程数(默认CPU核数)\n"
    "  --cover                  覆盖已存在的瓦片\n"
    "  --errortype <0|1|2>      0=跳过错误,1=重试至成功,2=固定次数重试(默认1)\n"
    "  --retrytimes <N>         errortype=2时的重试次数\n"
    "  -h,--help                显示此帮助\n\n";
}

static std::vector<std::string> split_comma(const std::string& s){
    std::vector<std::string> out; std::stringstream ss(s); std::string t;
    while (std::getline(ss, t, ',')) out.push_back(trim(t));
    return out;
}

struct args {
    std::string command = "download";
    int minz=-1, maxz=-1;
    bool have_bbox=false; double bbox[4]={0,0,0,0};
    std::string region;
    std::string out = "tiles";
    std::string proxy;
    int threads=0;
    bool cover=false;
    int errortype=1;
    int retrytimes=5;
};

static bool parse_args(int argc, char** argv, args& a){
    std::vector<std::string> av(argv+2, argv+argc);
    for (auto& arg : av) arg = ansi_to_utf8(arg);
    auto next = [&](int& i, const std::string& s){
        if (i+1 >= (int)av.size()){ std::cerr << "缺少参数: " << s << "\n"; exit(2); }
        return av[++i];
    };
    for (int i=0;i<(int)av.size();++i){
        std::string s = av[i];
        if (s=="--minz") a.minz=std::stoi(next(i,s));
        else if (s=="--maxz") a.maxz=std::stoi(next(i,s));
        else if (s=="--bbox"){ auto v=split_comma(next(i,s)); if(v.size()!=4){std::cerr<<"--bbox需要4个数\n";return false;} for(int k=0;k<4;k++)a.bbox[k]=std::stod(v[k]); a.have_bbox=true; }
        else if (s=="--out") a.out=next(i,s);
        else if (s=="--region") a.region=next(i,s);
        else if (s=="--proxy") a.proxy=next(i,s);
        else if (s=="--threads") a.threads=std::stoi(next(i,s));
        else if (s=="--cover") a.cover=true;
        else if (s=="--errortype") a.errortype=std::stoi(next(i,s));
        else if (s=="--retrytimes") a.retrytimes=std::stoi(next(i,s));
        else if (s=="-h"||s=="--help"){ a.command="help"; return true; }
        else { std::cerr << "未知参数: " << s << "\n"; return false; }
    }
    return true;
}

static void ensure_dir(const std::string& p){ CreateDirectoryA(p.c_str(),NULL); }

static bool resolve_region(args& a){
    if (a.region.empty()) return true;
    const regiondb::region* reg = regiondb::find(a.region);
    if (reg){
        a.bbox[0]=reg->min_lng; a.bbox[1]=reg->min_lat; a.bbox[2]=reg->max_lng; a.bbox[3]=reg->max_lat;
        a.have_bbox=true;
        std::cout << "[amap-download] 区域边界: " << reg->name << " (" << reg->min_lng << "," << reg->min_lat << "~" << reg->max_lng << "," << reg->max_lat << ")\n";
        return true;
    }
    std::cerr << "配置中未找到区域: " << a.region << "(请提供 --bbox 或确保 amap-region-simplified.json 包含该区域)\n";
    return false;
}

static std::vector<map_polygon> build_map_polygons(const args& a){
    if (!a.have_bbox){ std::cerr << "错误: 需要 --bbox\n"; exit(2); }
    lng_lat_point corners[4]={{a.bbox[0],a.bbox[1]},{a.bbox[2],a.bbox[1]},{a.bbox[2],a.bbox[3]},{a.bbox[0],a.bbox[3]}};
    std::vector<mercator_point> pts;
    for (auto& c:corners){ pts.push_back(geo_utils::lng_lat2_mercator(c)); }
    map_polygon poly; poly.path = pts; return {poly};
}

static std::vector<int> prepare_zooms(args& a){
    if (a.minz<0||a.maxz<0){ std::cerr << "错误: 需要 --minz/--maxz\n"; return {}; }
    std::vector<int> zooms;
    for (int z=a.minz;z<=a.maxz;++z) zooms.push_back(z);
    if (zooms.empty()){ std::cerr << "错误: 没有指定缩放级别\n"; return {}; }
    return zooms;
}

static download_config setup_config(const args& a){
    download_config cfg;
    cfg.tile_url = "https://webrd0{1-4}.is.autonavi.com/appmaptile?x={x}&y={y}&z={z}&lang=zh_cn&size=1&scl=1&style=8";
    cfg.path_style_index = 3;
    cfg.img_type = 1;
    cfg.ori_img_type = "png";
    cfg.save_path = a.out + "/";
    cfg.is_cover_exists = a.cover;
    cfg.merge_format = "png";
    cfg.error_handler_type = a.errortype;
    cfg.retry_passes = a.retrytimes;
    cfg.threads = a.threads;
    cfg.proxy = a.proxy;
    cfg.log = [](const std::string& s){ std::cout << "[amap-download] " << s << "\n"; std::cout.flush(); };
    return cfg;
}

static std::vector<layer_inst> build_layers(const download_config& cfg, const std::vector<int>& zooms, const std::vector<map_polygon>& polys){
    std::vector<layer_inst> layers;
    long total=0;
    for (int z : zooms){
        layer_inst inst = task::calc_layer_inst(z, polys, cfg);
        if (inst.real_count==0){ std::cout << "[amap-download] 第"<<z<<"级在区域内无瓦片，跳过\n"; continue; }
        total += inst.real_count;
        layers.push_back(inst);
    }
    std::cout << "[amap-download] 计算完成：共 " << total << " 片 (各级别 " << layers.size() << ")\n";
    return layers;
}

static void download_stage(std::vector<layer_inst>& layers, download_config& cfg){
    long downloaded_total=0, errors_total=0;
    for (auto& inst : layers){
        auto errs = task::download_layer(inst, cfg);
        errs = task::error_retry(inst, errs, cfg);
        long got = inst.real_count - (long)errs.size();
        downloaded_total += got;
        errors_total += errs.size();
        std::cout << "[amap-download] 第"<<inst.z<<"级：下载 "<<got<<" / "<<inst.real_count
                  << "，错误 "<<errs.size()<<"\n";
    }
    std::cout << "[amap-download] 下载完成：成功 "<<downloaded_total<<"，错误 "<<errors_total<<"\n";
}

int main(int argc, char** argv){
    if (argc < 2){ print_usage(); return 0; }
    std::string first = argv[1];
    regiondb::load(k_config_path);
    if (first=="-h"||first=="--help"){ print_usage(); return 0; }
    if (first!="download"){ print_usage(); return 1; }

    args a;
    try {
        if (!parse_args(argc, argv, a)){ print_usage(); return 1; }
    } catch (const std::exception& e){
        std::cerr << "参数无效: " << e.what() << "\n";
        return 2;
    }
    if (a.command=="help"){ print_usage(); return 0; }

    if (!resolve_region(a)) return 2;
    std::vector<int> zooms = prepare_zooms(a);
    if (zooms.empty()) return 1;
    download_config cfg = setup_config(a);

    ensure_dir(cfg.save_path);
    std::vector<map_polygon> polys;
    try {
        polys = build_map_polygons(a);
    } catch (const std::exception& e){
        std::cerr << "坐标无效: " << e.what() << "\n";
        return 2;
    }

    std::vector<layer_inst> layers = build_layers(cfg, zooms, polys);

    long errors_total=0;
    download_stage(layers, cfg);

    return errors_total>0 ? 1 : 0;
}
