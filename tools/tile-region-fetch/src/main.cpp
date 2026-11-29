#include "amap.hpp"
#include "json.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <cctype>
#include <iomanip>
#include <fstream>
#include <thread>
#include <chrono>
#include <windows.h>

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

static std::string fmt_num(double v){ std::ostringstream os; os << std::setprecision(9) << v; return os.str(); }

static std::string poly_to_string(const std::vector<std::pair<double, double>>& pts){
    std::string s;
    for (size_t i = 0; i < pts.size(); ++i){ if (i) s += ";"; s += fmt_num(pts[i].first) + "," + fmt_num(pts[i].second); }
    return s;
}

struct c_node {
    std::string name;
    std::string adcode;
    std::string citycode;
    std::string level;
    std::string center;
    bbox bbox{};
    std::string poly_str;
    std::vector<c_node> children;
};

static bbox box_of_points(const std::vector<std::pair<double, double>>& pts){
    bbox b{};
    if (pts.empty()) return b;
    b.min_lng = b.max_lng = pts[0].first;
    b.min_lat = b.max_lat = pts[0].second;
    for (const auto& p : pts){
        if (p.first < b.min_lng) b.min_lng = p.first;
        if (p.first > b.max_lng) b.max_lng = p.first;
        if (p.second < b.min_lat) b.min_lat = p.second;
        if (p.second > b.max_lat) b.max_lat = p.second;
    }
    return b;
}

static json_value str_val(const std::string& s){ json_value v; v.kind_ = json_value::type::str; v.sval_ = s; return v; }
static json_value num_val(double n){ json_value v; v.kind_ = json_value::type::num; v.num_ = n; return v; }
static json_value bbox_to_json(const bbox& b){ json_value v; v.kind_ = json_value::type::obj; v.obj_["minlng"] = num_val(b.min_lng); v.obj_["minlat"] = num_val(b.min_lat); v.obj_["maxlng"] = num_val(b.max_lng); v.obj_["maxlat"] = num_val(b.max_lat); return v; }

static district_node fetch_tree(const std::string& kw, const std::string& key){
    return amap::fetch_district_tree(kw, key, 1, 6);
}

static c_node build_province(const district_node& prov, const std::string& key){
    c_node p;
    p.name = prov.name;
    p.adcode = prov.adcode;
    district_node pt = amap::fetch_district_tree(prov.adcode, key, 1, 6);
    p.level = pt.level;
    p.center = pt.center;
    p.bbox = box_of_points(pt.poly);
    p.poly_str = poly_to_string(pt.poly);
    for (const auto& city : pt.children){
        c_node c;
        c.name = city.name;
        c.adcode = city.adcode;
        district_node ct = amap::fetch_district_tree(city.adcode, key, 2, 6);
        c.level = ct.level;
        c.citycode = ct.citycode;
        c.center = ct.center;
        c.bbox = box_of_points(ct.poly);
        c.poly_str = poly_to_string(ct.poly);
        for (const auto& d : ct.children){
            c_node od;
            od.name = d.name;
            od.adcode = d.adcode;
            od.center = d.center;
            od.level = d.level;
            od.citycode = d.citycode;
            std::vector<std::pair<double, double>> spts{{d.lng, d.lat}};
            for (const auto& ch : d.children) spts.emplace_back(ch.lng, ch.lat);
            od.bbox = box_of_points(spts);
            if (!d.poly.empty()) od.poly_str = poly_to_string(d.poly);
            c.children.push_back(std::move(od));
        }
        p.children.push_back(std::move(c));
    }
    return p;
}

static json_value center_to_json(const std::string& c){
    json_value v;
    v.kind_ = json_value::type::obj;
    double lng = 0, lat = 0;
    size_t comma = c.find(',');
    if (comma != std::string::npos){
        try { lng = std::stod(c.substr(0, comma)); lat = std::stod(c.substr(comma + 1)); } catch (...) {}
    }
    v.obj_["lng"] = num_val(lng);
    v.obj_["lat"] = num_val(lat);
    return v;
}

static void node_to_json(const c_node& n, json_value& v){
    v.kind_ = json_value::type::obj;
    v.obj_["name"] = str_val(n.name);
    v.obj_["adcode"] = str_val(n.adcode);
    if (!n.citycode.empty()) v.obj_["citycode"] = str_val(n.citycode);
    if (!n.level.empty()) v.obj_["level"] = str_val(n.level);
    if (!n.center.empty()) v.obj_["center"] = center_to_json(n.center);
    v.obj_["bbox"] = bbox_to_json(n.bbox);
    v.obj_["polyline"] = str_val(n.poly_str);
}

static json_value build_complete_json(const std::vector<c_node>& provinces){
    json_value prov_arr;
    prov_arr.kind_ = json_value::type::arr;
    for (const auto& p : provinces){
        json_value pv;
        node_to_json(p, pv);
        json_value carr;
        carr.kind_ = json_value::type::arr;
        for (const auto& c : p.children){
            json_value cv;
            node_to_json(c, cv);
            json_value darr;
            darr.kind_ = json_value::type::arr;
            for (const auto& d : c.children){
                json_value dv;
                node_to_json(d, dv);
                darr.arr_.push_back(std::move(dv));
            }
            cv.obj_["districts"] = darr;
            carr.arr_.push_back(std::move(cv));
        }
        pv.obj_["cities"] = carr;
        prov_arr.arr_.push_back(std::move(pv));
    }
    json_value root;
    root.kind_ = json_value::type::obj;
    root.obj_["provinces"] = prov_arr;
    return root;
}

static void print_usage(){
    std::cout <<
    "高德区域信息获取工具 (C++ CLI)\n\n"
    "用法:\n"
    "  tile-region-fetch.exe fetch <outfile> --key <KEY> [--throttle <sec>]\n"
    "  tile-region-fetch.exe convert <infile> <amap-region-simplified.json>\n"
    "  tile-region-fetch.exe help\n\n"
    "fetch 选项:\n"
    "  fetch <outfile>              从高德拉取全部省/市/区县边界,完整保存(含多边形坐标)到JSON文件\n"
    "  --key <KEY>                  高德 Web服务 API Key(必需)\n"
    "  --throttle <sec>             每次请求间隔秒数(默认0,即不延迟)\n\n"
    "convert 选项:\n"
    "  convert <infile> <amap-region-simplified.json>   读取 fetch 生成的完整文件,提取省/市/区县矩形框,\n"
    "                                    生成下载CLI(mapdl)可使用的 amap-region-simplified.json 配置文件\n";
}

static bool do_fetch(const std::string& out_path, const std::string& key, double throttle_sec){
    std::cout << "[tile-region-fetch] 正在获取省级行政区列表...\n";
    district_node china = fetch_tree("中国", key);
    if (china.children.empty()){
        std::cerr << "[tile-region-fetch] 未获取到省级行政区数据,请检查 --key\n";
        return false;
    }
    std::vector<c_node> provinces;
    int done = 0, total = (int)china.children.size();
    for (const auto& prov : china.children){
        c_node p = build_province(prov, key);
        provinces.push_back(std::move(p));
        ++done;
        std::cout << "[tile-region-fetch] [" << done << "/" << total << "] " << prov.name
                  << " (" << provinces.back().children.size() << " 市)" << std::endl;
        if (throttle_sec > 0) std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(throttle_sec * 1000)));
    }
    json_value root = build_complete_json(provinces);
    std::ofstream out(out_path, std::ios::binary);
    if (!out){ std::cerr << "[tile-region-fetch] 无法打开输出文件: " << out_path << "\n"; return false; }
    out << root.to_json(2);
    out << "\n";
    out.close();
    std::cout << "[tile-region-fetch] 已完整导出 " << total << " 个省到 " << out_path << "\n";
    return true;
}

static double json_num(const json_value* v){ if (v && v->is_num()) return v->as_num(); return 0.0; }

static bool convert_node(const json_value& n, json_value& out){
    const json_value* name_v = n.member("name");
    const json_value* adcode_v = n.member("adcode");
    const json_value* bbox = n.member("bbox");
    if (!bbox || !bbox->is_obj()) return false;
    std::string name_s = (name_v && name_v->is_str()) ? name_v->as_str() : std::string();
    std::string adcode_s = (adcode_v && adcode_v->is_str()) ? adcode_v->as_str() : std::string();
    out.kind_ = json_value::type::obj;
    out.obj_["name"] = str_val(name_s);
    out.obj_["adcode"] = str_val(adcode_s);
    {
        json_value b;
        b.kind_ = json_value::type::obj;
        b.obj_["minlng"] = num_val(json_num(bbox->member("minlng")));
        b.obj_["minlat"] = num_val(json_num(bbox->member("minlat")));
        b.obj_["maxlng"] = num_val(json_num(bbox->member("maxlng")));
        b.obj_["maxlat"] = num_val(json_num(bbox->member("maxlat")));
        out.obj_["bbox"] = b;
    }
    return true;
}

static bool do_convert(const std::string& in_path, const std::string& out_path){
    std::ifstream in(in_path, std::ios::binary);
    if (!in){ std::cerr << "[tile-region-fetch] 无法打开输入文件: " << in_path << "\n"; return false; }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    json_value root;
    try {
        root = json_value::parse(text);
    } catch (const json_parse_error& e){
        std::cerr << "[tile-region-fetch] JSON解析失败: " << e.what() << "\n";
        return false;
    }
    const json_value* provinces = root.member("provinces");
    if (!provinces || !provinces->is_arr()){
        std::cerr << "[tile-region-fetch] 输入文件缺少 provinces 节点\n";
        return false;
    }
    json_value prov_arr;
    prov_arr.kind_ = json_value::type::arr;
    long prov_count = 0, city_count = 0, dist_count = 0;
    for (const auto& p : provinces->arr_){
        json_value pv;
        if (!convert_node(p, pv)) continue;
        json_value carr;
        carr.kind_ = json_value::type::arr;
        const json_value* cities = p.member("cities");
        if (cities && cities->is_arr()){
            for (const auto& c : cities->arr_){
                json_value cv;
                if (!convert_node(c, cv)) continue;
                ++city_count;
                json_value darr;
                darr.kind_ = json_value::type::arr;
                const json_value* districts = c.member("districts");
                if (districts && districts->is_arr()){
                    for (const auto& d : districts->arr_){
                        json_value dv;
                        if (!convert_node(d, dv)) continue;
                        ++dist_count;
                        darr.arr_.push_back(std::move(dv));
                    }
                }
                cv.obj_["districts"] = darr;
                carr.arr_.push_back(std::move(cv));
            }
        }
        pv.obj_["cities"] = carr;
        prov_arr.arr_.push_back(std::move(pv));
        ++prov_count;
    }
    json_value out_root;
    out_root.kind_ = json_value::type::obj;
    out_root.obj_["provinces"] = prov_arr;
    std::ofstream out(out_path, std::ios::binary);
    if (!out){ std::cerr << "[tile-region-fetch] 无法打开输出文件: " << out_path << "\n"; return false; }
    out << out_root.to_json(2);
    out << "\n";
    out.close();
    std::cout << "[tile-region-fetch] 已生成 amap-region-simplified.json: " << prov_count << " 省, " << city_count << " 市, " << dist_count << " 区县\n";
    return true;
}

int main(int argc, char** argv){
    if (argc < 2){ print_usage(); return 0; }
    std::string first = ansi_to_utf8(argv[1]);
    if (first == "-h" || first == "--help"){ print_usage(); return 0; }
    if (first == "help"){ print_usage(); return 0; }

    if (first == "fetch"){
        std::string out_path = (argc >= 3) ? ansi_to_utf8(argv[2]) : "";
        std::string key;
        double throttle = 0.0;
        for (int i = 3; i < argc; ++i){
            std::string s = ansi_to_utf8(argv[i]);
            if (s == "--key" && i + 1 < argc) key = ansi_to_utf8(argv[i + 1]);
            else if (s == "--throttle" && i + 1 < argc) throttle = std::stod(ansi_to_utf8(argv[i + 1]));
        }
        if (out_path.empty()){ std::cerr << "用法: tile-region-fetch.exe fetch <outfile> --key <KEY>\n"; return 2; }
        if (key.empty()){ std::cerr << "错误: fetch 需要 --key\n"; return 2; }
        bool ok = do_fetch(out_path, key, throttle);
        return ok ? 0 : 1;
    }

    if (first == "convert"){
        std::string in_path = (argc >= 3) ? ansi_to_utf8(argv[2]) : "";
        std::string out_path = (argc >= 4) ? ansi_to_utf8(argv[3]) : "";
        if (in_path.empty() || out_path.empty()){ std::cerr << "用法: tile-region-fetch.exe convert <infile> <amap-region-simplified.json>\n"; return 2; }
        bool ok = do_convert(in_path, out_path);
        return ok ? 0 : 1;
    }

    print_usage();
    return 1;
}
