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

static std::string fmtNum(double v){ std::ostringstream os; os << std::setprecision(9) << v; return os.str(); }

static std::string polyToString(const std::vector<std::pair<double, double>>& pts){
    std::string s;
    for (size_t i = 0; i < pts.size(); ++i){ if (i) s += ";"; s += fmtNum(pts[i].first) + "," + fmtNum(pts[i].second); }
    return s;
}

struct CNode {
    std::string name;
    std::string adcode;
    std::string citycode;
    std::string level;
    std::string center;
    BBox bbox{};
    std::string polyStr;
    std::vector<CNode> children;
};

static BBox boxOfPoints(const std::vector<std::pair<double, double>>& pts){
    BBox b{};
    if (pts.empty()) return b;
    b.minLng = b.maxLng = pts[0].first;
    b.minLat = b.maxLat = pts[0].second;
    for (const auto& p : pts){
        if (p.first < b.minLng) b.minLng = p.first;
        if (p.first > b.maxLng) b.maxLng = p.first;
        if (p.second < b.minLat) b.minLat = p.second;
        if (p.second > b.maxLat) b.maxLat = p.second;
    }
    return b;
}

static JsonValue strVal(const std::string& s){ JsonValue v; v.type = JsonValue::Type::Str; v.sval = s; return v; }
static JsonValue numVal(double n){ JsonValue v; v.type = JsonValue::Type::Num; v.num = n; return v; }
static JsonValue bboxToJson(const BBox& b){ JsonValue v; v.type = JsonValue::Type::Obj; v.obj["minlng"] = numVal(b.minLng); v.obj["minlat"] = numVal(b.minLat); v.obj["maxlng"] = numVal(b.maxLng); v.obj["maxlat"] = numVal(b.maxLat); return v; }

static DistrictNode fetchTree(const std::string& kw, const std::string& key){
    return amap::fetchDistrictTree(kw, key, 1, 6);
}

static CNode buildProvince(const DistrictNode& prov, const std::string& key){
    CNode p;
    p.name = prov.name;
    p.adcode = prov.adcode;
    DistrictNode pt = amap::fetchDistrictTree(prov.adcode, key, 1, 6);
    p.level = pt.level;
    p.center = pt.center;
    p.bbox = boxOfPoints(pt.poly);
    p.polyStr = polyToString(pt.poly);
    for (const auto& city : pt.children){
        CNode c;
        c.name = city.name;
        c.adcode = city.adcode;
        DistrictNode ct = amap::fetchDistrictTree(city.adcode, key, 2, 6);
        c.level = ct.level;
        c.citycode = ct.citycode;
        c.center = ct.center;
        c.bbox = boxOfPoints(ct.poly);
        c.polyStr = polyToString(ct.poly);
        for (const auto& d : ct.children){
            CNode od;
            od.name = d.name;
            od.adcode = d.adcode;
            od.center = d.center;
            od.level = d.level;
            od.citycode = d.citycode;
            std::vector<std::pair<double, double>> spts{{d.lng, d.lat}};
            for (const auto& ch : d.children) spts.emplace_back(ch.lng, ch.lat);
            od.bbox = boxOfPoints(spts);
            if (!d.poly.empty()) od.polyStr = polyToString(d.poly);
            c.children.push_back(std::move(od));
        }
        p.children.push_back(std::move(c));
    }
    return p;
}

static JsonValue centerToJson(const std::string& c){
    JsonValue v;
    v.type = JsonValue::Type::Obj;
    double lng = 0, lat = 0;
    size_t comma = c.find(',');
    if (comma != std::string::npos){
        try { lng = std::stod(c.substr(0, comma)); lat = std::stod(c.substr(comma + 1)); } catch (...) {}
    }
    v.obj["lng"] = numVal(lng);
    v.obj["lat"] = numVal(lat);
    return v;
}

static void nodeToJson(const CNode& n, JsonValue& v){
    v.type = JsonValue::Type::Obj;
    v.obj["name"] = strVal(n.name);
    v.obj["adcode"] = strVal(n.adcode);
    if (!n.citycode.empty()) v.obj["citycode"] = strVal(n.citycode);
    if (!n.level.empty()) v.obj["level"] = strVal(n.level);
    if (!n.center.empty()) v.obj["center"] = centerToJson(n.center);
    v.obj["bbox"] = bboxToJson(n.bbox);
    v.obj["polyline"] = strVal(n.polyStr);
}

static JsonValue buildCompleteJson(const std::vector<CNode>& provinces){
    JsonValue provArr;
    provArr.type = JsonValue::Type::Arr;
    for (const auto& p : provinces){
        JsonValue pv;
        nodeToJson(p, pv);
        JsonValue carr;
        carr.type = JsonValue::Type::Arr;
        for (const auto& c : p.children){
            JsonValue cv;
            nodeToJson(c, cv);
            JsonValue darr;
            darr.type = JsonValue::Type::Arr;
            for (const auto& d : c.children){
                JsonValue dv;
                nodeToJson(d, dv);
                darr.arr.push_back(std::move(dv));
            }
            cv.obj["districts"] = darr;
            carr.arr.push_back(std::move(cv));
        }
        pv.obj["cities"] = carr;
        provArr.arr.push_back(std::move(pv));
    }
    JsonValue root;
    root.type = JsonValue::Type::Obj;
    root.obj["provinces"] = provArr;
    return root;
}

static void printUsage(){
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

static bool doFetch(const std::string& outPath, const std::string& key, double throttleSec){
    std::cout << "[tile-region-fetch] 正在获取省级行政区列表...\n";
    DistrictNode china = fetchTree("中国", key);
    if (china.children.empty()){
        std::cerr << "[tile-region-fetch] 未获取到省级行政区数据,请检查 --key\n";
        return false;
    }
    std::vector<CNode> provinces;
    int done = 0, total = (int)china.children.size();
    for (const auto& prov : china.children){
        CNode p = buildProvince(prov, key);
        provinces.push_back(std::move(p));
        ++done;
        std::cout << "[tile-region-fetch] [" << done << "/" << total << "] " << prov.name
                  << " (" << provinces.back().children.size() << " 市)" << std::endl;
        if (throttleSec > 0) std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(throttleSec * 1000)));
    }
    JsonValue root = buildCompleteJson(provinces);
    std::ofstream out(outPath, std::ios::binary);
    if (!out){ std::cerr << "[tile-region-fetch] 无法打开输出文件: " << outPath << "\n"; return false; }
    out << root.toJson(2);
    out << "\n";
    out.close();
    std::cout << "[tile-region-fetch] 已完整导出 " << total << " 个省到 " << outPath << "\n";
    return true;
}

static double jsonNum(const JsonValue* v){ if (v && v->isNum()) return v->asNum(); return 0.0; }

static bool convertNode(const JsonValue& n, JsonValue& out){
    const JsonValue* nameV = n.member("name");
    const JsonValue* adcodeV = n.member("adcode");
    const JsonValue* bbox = n.member("bbox");
    if (!bbox || !bbox->isObj()) return false;
    std::string nameS = (nameV && nameV->isStr()) ? nameV->asStr() : std::string();
    std::string adcodeS = (adcodeV && adcodeV->isStr()) ? adcodeV->asStr() : std::string();
    out.type = JsonValue::Type::Obj;
    out.obj["name"] = strVal(nameS);
    out.obj["adcode"] = strVal(adcodeS);
    {
        JsonValue b;
        b.type = JsonValue::Type::Obj;
        b.obj["minlng"] = numVal(jsonNum(bbox->member("minlng")));
        b.obj["minlat"] = numVal(jsonNum(bbox->member("minlat")));
        b.obj["maxlng"] = numVal(jsonNum(bbox->member("maxlng")));
        b.obj["maxlat"] = numVal(jsonNum(bbox->member("maxlat")));
        out.obj["bbox"] = b;
    }
    return true;
}

static bool doConvert(const std::string& inPath, const std::string& outPath){
    std::ifstream in(inPath, std::ios::binary);
    if (!in){ std::cerr << "[tile-region-fetch] 无法打开输入文件: " << inPath << "\n"; return false; }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    JsonValue root;
    try {
        root = JsonValue::parse(text);
    } catch (const JsonParseError& e){
        std::cerr << "[tile-region-fetch] JSON解析失败: " << e.what() << "\n";
        return false;
    }
    const JsonValue* provinces = root.member("provinces");
    if (!provinces || !provinces->isArr()){
        std::cerr << "[tile-region-fetch] 输入文件缺少 provinces 节点\n";
        return false;
    }
    JsonValue provArr;
    provArr.type = JsonValue::Type::Arr;
    long provCount = 0, cityCount = 0, distCount = 0;
    for (const auto& p : provinces->arr){
        JsonValue pv;
        if (!convertNode(p, pv)) continue;
        JsonValue carr;
        carr.type = JsonValue::Type::Arr;
        const JsonValue* cities = p.member("cities");
        if (cities && cities->isArr()){
            for (const auto& c : cities->arr){
                JsonValue cv;
                if (!convertNode(c, cv)) continue;
                ++cityCount;
                JsonValue darr;
                darr.type = JsonValue::Type::Arr;
                const JsonValue* districts = c.member("districts");
                if (districts && districts->isArr()){
                    for (const auto& d : districts->arr){
                        JsonValue dv;
                        if (!convertNode(d, dv)) continue;
                        ++distCount;
                        darr.arr.push_back(std::move(dv));
                    }
                }
                cv.obj["districts"] = darr;
                carr.arr.push_back(std::move(cv));
            }
        }
        pv.obj["cities"] = carr;
        provArr.arr.push_back(std::move(pv));
        ++provCount;
    }
    JsonValue outRoot;
    outRoot.type = JsonValue::Type::Obj;
    outRoot.obj["provinces"] = provArr;
    std::ofstream out(outPath, std::ios::binary);
    if (!out){ std::cerr << "[tile-region-fetch] 无法打开输出文件: " << outPath << "\n"; return false; }
    out << outRoot.toJson(2);
    out << "\n";
    out.close();
    std::cout << "[tile-region-fetch] 已生成 amap-region-simplified.json: " << provCount << " 省, " << cityCount << " 市, " << distCount << " 区县\n";
    return true;
}

int main(int argc, char** argv){
    if (argc < 2){ printUsage(); return 0; }
    std::string first = ansiToUtf8(argv[1]);
    if (first == "-h" || first == "--help"){ printUsage(); return 0; }
    if (first == "help"){ printUsage(); return 0; }

    if (first == "fetch"){
        std::string outPath = (argc >= 3) ? ansiToUtf8(argv[2]) : "";
        std::string key;
        double throttle = 0.0;
        for (int i = 3; i < argc; ++i){
            std::string s = ansiToUtf8(argv[i]);
            if (s == "--key" && i + 1 < argc) key = ansiToUtf8(argv[i + 1]);
            else if (s == "--throttle" && i + 1 < argc) throttle = std::stod(ansiToUtf8(argv[i + 1]));
        }
        if (outPath.empty()){ std::cerr << "用法: tile-region-fetch.exe fetch <outfile> --key <KEY>\n"; return 2; }
        if (key.empty()){ std::cerr << "错误: fetch 需要 --key\n"; return 2; }
        bool ok = doFetch(outPath, key, throttle);
        return ok ? 0 : 1;
    }

    if (first == "convert"){
        std::string inPath = (argc >= 3) ? ansiToUtf8(argv[2]) : "";
        std::string outPath = (argc >= 4) ? ansiToUtf8(argv[3]) : "";
        if (inPath.empty() || outPath.empty()){ std::cerr << "用法: tile-region-fetch.exe convert <infile> <amap-region-simplified.json>\n"; return 2; }
        bool ok = doConvert(inPath, outPath);
        return ok ? 0 : 1;
    }

    printUsage();
    return 1;
}
