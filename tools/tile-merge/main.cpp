#include "regiondb.hpp"
#include "task.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <cctype>
#include <windows.h>
#include <filesystem>

namespace fs = std::filesystem;

static std::string trim(const std::string& s){ size_t a=0,b=s.size(); while(a<b&&isspace((unsigned char)s[a]))a++; while(b>a&&isspace((unsigned char)s[b-1]))b--; return s.substr(a,b-a); }

// 获取可执行文件所在目录（Windows）
static std::string get_exe_dir(){
    wchar_t buf[1024];
    DWORD len = GetModuleFileNameW(NULL, buf, 1024);
    if (len == 0 || len >= 1024) return "";
    return fs::path(buf).parent_path().string();
}

// 查找配置文件：用户未通过 --config 指定时，优先当前工作目录，其次 exe 同目录。
static std::string find_config(const std::string& user_path, bool have_config){
    const std::string default_name = "amap-region-simplified.json";
    if (have_config) return user_path;                       // 用户显式指定，直接使用
    fs::path cwd = fs::current_path() / default_name;
    if (fs::exists(cwd)) return cwd.string();                // 工作目录优先
    fs::path exe_dir = fs::path(get_exe_dir()) / default_name;
    if (fs::exists(exe_dir)) return exe_dir.string();        // 回退到 exe 同目录
    return default_name;                                     // 都找不到，交由 regiondb::load 处理
}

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
    "地图瓦片合并整图工具 (C++ CLI)\n\n"
    "用法:\n"
    "  tile-merge.exe [options]\n\n"
    "选项:\n"
    "  --in <dir>               已下载瓦片目录（含 z/x/y.png），默认 ./tiles\n"
    "  --out <dir>              合并整图输出目录，默认 <in>/tile-merge\n"
    "  --config <path>          区域配置文件路径，默认 amap-region-simplified.json；\n"
    "                           不指定时依次从当前工作目录、exe 同目录查找该文件\n"
    "  --minz <z> --maxz <z>    指定缩放级别\n"
    "  --bbox a,b,c,d           边界框:最小经度,最小纬度,最大经度,最大纬度(gcj02度数)\n"
    "  --region <name>            区域名(省/市/区县,支持中文名或adcode),读 amap-region-simplified.json\n"
    "  --threads <N>            并发线程数(默认CPU核数)\n"
    "  -h,--help                显示此帮助\n\n";
}

static std::vector<std::string> split_comma(const std::string& s){
    std::vector<std::string> out; std::stringstream ss(s); std::string t;
    while (std::getline(ss, t, ',')) out.push_back(trim(t));
    return out;
}

struct merge_args {
    std::string in = "tiles";
    std::string out = "";
    std::string config_path = "";   // 空表示未通过 --config 指定
    bool        have_config = false;
    int minz=-1, maxz=-1;
    bool have_bbox=false; double bbox[4]={0,0,0,0};
    std::string region;
    int threads=0;
};

static bool parse_merge_args(int argc, char** argv, merge_args& a){
    std::vector<std::string> av(argv+1, argv+argc);
    for (auto& arg : av) arg = ansi_to_utf8(arg);
    auto next = [&](int& i, const std::string& s){
        if (i+1 >= (int)av.size()){ std::cerr << "缺少参数: " << s << "\n"; exit(2); }
        return av[++i];
    };
    for (int i=0;i<(int)av.size();++i){
        std::string s = av[i];
        if (s=="--in") a.in=next(i,s);
        else if (s=="--out") a.out=next(i,s);
        else if (s=="--config"){ a.config_path=next(i,s); a.have_config=true; }
        else if (s=="--minz") a.minz=std::stoi(next(i,s));
        else if (s=="--maxz") a.maxz=std::stoi(next(i,s));
        else if (s=="--bbox"){ auto v=split_comma(next(i,s)); if(v.size()!=4){std::cerr<<"--bbox需要4个数\n";return false;} for(int k=0;k<4;k++)a.bbox[k]=std::stod(v[k]); a.have_bbox=true; }
        else if (s=="--region") a.region=next(i,s);
        else if (s=="--threads") a.threads=std::stoi(next(i,s));
        else if (s=="-h"||s=="--help"){ return false; }
        else { std::cerr << "未知参数: " << s << "\n"; return false; }
    }
    return true;
}

static int run_merge(int argc, char** argv){
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "-h" || std::string(argv[i]) == "--help"){ print_usage(); return 0; }
    merge_args a;
    if (!parse_merge_args(argc, argv, a)) return 1;

    // 查找并加载配置文件：用户未指定 --config 时，从工作目录或 exe 同目录查找
    std::string config = find_config(a.config_path, a.have_config);
    regiondb::load(config);

    if (a.minz<0||a.maxz<0){ std::cerr << "错误: 需要 --minz/--maxz\n"; return 2; }

    download_config cfg;
    cfg.in_path = fs::path(a.in).u8string() + "/";
    fs::path merge_out = a.out.empty() ? (fs::path(a.in) / "tile-merge") : fs::path(a.out);
    cfg.merge_out_dir = merge_out.u8string() + "/";
    cfg.threads = a.threads;
    cfg.log = [](const std::string& s){ std::cout << "[tile-merge] " << s << "\n"; std::cout.flush(); };

    if (!a.have_bbox && !a.region.empty()){
        const regiondb::region* reg = regiondb::find(a.region);
        if (reg){
            a.bbox[0]=reg->min_lng; a.bbox[1]=reg->min_lat; a.bbox[2]=reg->max_lng; a.bbox[3]=reg->max_lat;
            a.have_bbox=true;
            std::cout << "[tile-merge] 区域边界: " << reg->name << " (" << reg->min_lng << "," << reg->min_lat << "~" << reg->max_lng << "," << reg->max_lat << ")\n";
        } else {
            std::cerr << "配置中未找到区域: " << a.region << "(请提供 --bbox 或确保 amap-region-simplified.json 包含该区域)\n"; return 2;
        }
    }
    if (!a.have_bbox){ std::cerr << "错误: 需要 --bbox 或 --region\n"; return 2; }

    lng_lat_point corners[4]={{a.bbox[0],a.bbox[1]},{a.bbox[2],a.bbox[1]},{a.bbox[2],a.bbox[3]},{a.bbox[0],a.bbox[3]}};
    std::vector<mercator_point> pts;
    for (auto& c:corners) pts.push_back(geo_utils::lng_lat2_mercator(c));
    map_polygon poly; poly.path = pts;
    std::vector<map_polygon> polys{poly};

    long errors_total=0;
    for (int z=a.minz;z<=a.maxz;++z){
        layer_inst inst = task::calc_layer_inst(z, polys, cfg);
        if (inst.real_count==0){ std::cout << "[tile-merge] 第"<<z<<"级在区域内无瓦片，跳过\n"; continue; }
        errors_total += inst.real_count;
        std::string path = task::merge_layer(inst, cfg);
        (void)path;
    }
    std::cout << "[tile-merge] 合并完成：共处理 " << errors_total << " 片\n";
    return 0;
}

int main(int argc, char** argv){
    if (argc < 2){ print_usage(); return 0; }
    std::string first = argc >= 2 ? argv[1] : "";
    if (first=="-h"||first=="--help"){ print_usage(); return 0; }
    return run_merge(argc, argv);
}
