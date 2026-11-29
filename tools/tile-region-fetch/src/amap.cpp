#include "amap.hpp"
#include "http.hpp"
#include "json.hpp"
#include <string>
#include <thread>
#include <chrono>
#include <fstream>
#include <iostream>

namespace {

JsonValue strVal(const std::string& s) {
    JsonValue v;
    v.type = JsonValue::Type::Str;
    v.sval = s;
    return v;
}

JsonValue numVal(double n) {
    JsonValue v;
    v.type = JsonValue::Type::Num;
    v.num = n;
    return v;
}

JsonValue bboxToJson(const BBox& b) {
    JsonValue v;
    v.type = JsonValue::Type::Obj;
    v.obj["minlng"] = numVal(b.minLng);
    v.obj["minlat"] = numVal(b.minLat);
    v.obj["maxlng"] = numVal(b.maxLng);
    v.obj["maxlat"] = numVal(b.maxLat);
    return v;
}

BBox boxOfPoints(const std::vector<std::pair<double, double>>& pts) {
    BBox b{};
    b.minLng = b.maxLng = pts.empty() ? 0 : pts[0].first;
    b.minLat = b.maxLat = pts.empty() ? 0 : pts[0].second;
    for (const auto& p : pts) {
        if (p.first < b.minLng) b.minLng = p.first;
        if (p.first > b.maxLng) b.maxLng = p.first;
        if (p.second < b.minLat) b.minLat = p.second;
        if (p.second > b.maxLat) b.maxLat = p.second;
    }
    return b;
}

std::string percentEncodeUtf8(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                          (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                          c == '.' || c == '~';
        if (unreserved) {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

std::string jsonStr(const std::string& s, size_t from, const std::string& key) {
    std::string needle = "\"" + key + "\":\"";
    size_t p = s.find(needle, from);
    if (p == std::string::npos) return "";
    p += needle.size();
    std::string out;
    for (size_t i = p; i < s.size(); ++i) {
        char c = s[i];
        if (c == '\\') {
            if (i + 1 < s.size()) { out += s[i + 1]; ++i; }
            continue;
        }
        if (c == '"') break;
        out += c;
    }
    return out;
}

std::vector<std::pair<double, double>> parsePolygon(const std::string& value) {
    std::vector<std::pair<double, double>> pts;
    std::string cur;
    auto flush = [&]() {
        if (cur.empty()) return;
        size_t comma = cur.find(',');
        if (comma != std::string::npos) {
            try {
                double lng = std::stod(cur.substr(0, comma));
                double lat = std::stod(cur.substr(comma + 1));
                pts.emplace_back(lng, lat);
            } catch (...) {}
        }
        cur.clear();
    };
    for (char c : value) {
        if (c == ';') { flush(); continue; }
        cur += c;
    }
    flush();
    return pts;
}

DistrictNode jsonToNode(const JsonValue& v) {
    DistrictNode n;
    const JsonValue* name = v.member("name");
    if (name && name->isStr()) n.name = name->asStr();
    const JsonValue* adcode = v.member("adcode");
    if (adcode && adcode->isStr()) n.adcode = adcode->asStr();
    const JsonValue* citycode = v.member("citycode");
    if (citycode && citycode->isStr()) n.citycode = citycode->asStr();
    const JsonValue* level = v.member("level");
    if (level && level->isStr()) n.level = level->asStr();
    const JsonValue* center = v.member("center");
    if (center && center->isStr()) {
        n.center = center->asStr();
        std::string c = n.center;
        size_t comma = c.find(',');
        if (comma != std::string::npos) {
            try {
                n.lng = std::stod(c.substr(0, comma));
                n.lat = std::stod(c.substr(comma + 1));
            } catch (...) {}
        }
    }
    const JsonValue* polyline = v.member("polyline");
    if (polyline && polyline->isStr()) {
        n.poly = parsePolygon(polyline->asStr());
    }
    const JsonValue* children = v.member("districts");
    if (children && children->isArr()) {
        for (const auto& c : children->arr) n.children.push_back(jsonToNode(c));
    }
    return n;
}

std::string buildTreeUrl(const std::string& keywords, const std::string& apiKey, int subdistrict) {
    return "https://restapi.amap.com/v3/config/district?keywords=" +
           percentEncodeUtf8(keywords) + "&key=" + apiKey +
           "&subdistrict=" + std::to_string(subdistrict) + "&extensions=all";
}

}

AmapResult amap::fetchDistrictBBox(const std::string& placeName, const std::string& apiKey) {
    AmapResult r;
    r.placeName = placeName;
    if (apiKey.empty()) {
        r.info = "缺少API Key";
        return r;
    }
    std::string url = "https://restapi.amap.com/v3/config/district?keywords=" +
                       percentEncodeUtf8(placeName) + "&key=" + apiKey +
                       "&subdistrict=1&extensions=all";
    HttpClient client("", "mapdl-amap-boundary/1.0");
    HttpRes res = client.getFileBytes(url, 2);
    if (!res.ok || res.data.empty()) {
        r.info = "网络请求失败";
        return r;
    }
    std::string body(reinterpret_cast<const char*>(res.data.data()), res.data.size());
    std::string status = jsonStr(body, 0, "status");
    std::string info = jsonStr(body, 0, "info");
    r.info = info;
    if (status != "1") {
        return r;
    }
    JsonValue bodyVal;
    try {
        bodyVal = JsonValue::parse(body);
    } catch (const JsonParseError&) {
        r.info = "JSON解析失败";
        return r;
    }
    const JsonValue* districts = bodyVal.member("districts");
    if (!districts || !districts->isArr() || districts->arr.empty()) {
        r.info = "未返回行政区数据";
        return r;
    }
    DistrictNode node = jsonToNode(districts->arr[0]);
    r.center = jsonStr(body, 0, "center");
    if (!node.poly.empty()) {
        r.poly = node.poly;
    } else {
        for (const auto& c : node.children) r.poly.emplace_back(c.lng, c.lat);
    }
    if (r.poly.empty()) {
        r.info = "未找到边界数据";
        return r;
    }
    r.minLng = r.maxLng = r.poly[0].first;
    r.minLat = r.maxLat = r.poly[0].second;
    for (const auto& p : r.poly) {
        if (p.first < r.minLng) r.minLng = p.first;
        if (p.first > r.maxLng) r.maxLng = p.first;
        if (p.second < r.minLat) r.minLat = p.second;
        if (p.second > r.maxLat) r.maxLat = p.second;
    }
    r.ok = true;
    return r;
}

DistrictNode amap::fetchDistrictTree(const std::string& keywords, const std::string& apiKey, int subdistrict, int retries) {
    if (apiKey.empty()) return {};
    HttpClient client("", "mapdl-amap-boundary/1.0");
    std::string url = buildTreeUrl(keywords, apiKey, subdistrict);
    for (int attempt = 0; attempt <= retries; ++attempt) {
        HttpRes res = client.getFileBytes(url, 2);
        if (!res.ok || res.data.empty()) {
            std::this_thread::sleep_for(std::chrono::seconds(1 << std::min(attempt, 4)));
            continue;
        }
        std::string body(reinterpret_cast<const char*>(res.data.data()), res.data.size());
        std::string status = jsonStr(body, 0, "status");
        if (status != "1") {
            std::this_thread::sleep_for(std::chrono::seconds(2 << std::min(attempt, 3)));
            continue;
        }
        JsonValue bodyVal;
        try {
            bodyVal = JsonValue::parse(body);
        } catch (const JsonParseError&) {
            return {};
        }
        const JsonValue* districts = bodyVal.member("districts");
        if (!districts || !districts->isArr() || districts->arr.empty()) return {};
        return jsonToNode(districts->arr[0]);
    }
    return {};
}

bool amap::exportConfig(const std::string& apiKey, const std::string& path, double throttleSec) {
    if (apiKey.empty()) return false;

    struct OutNode {
        std::string name;
        std::string adcode;
        BBox bbox{};
        std::vector<OutNode> children;
    };

    auto polyBox = [](const DistrictNode& n) -> BBox {
        if (!n.poly.empty()) return boxOfPoints(n.poly);
        std::vector<std::pair<double, double>> pts;
        for (const auto& c : n.children) {
            pts.emplace_back(c.lng, c.lat);
            for (const auto& gc : c.poly) pts.push_back(gc);
        }
        return boxOfPoints(pts);
    };

    auto china = fetchDistrictTree("中国", apiKey, 1);

    std::vector<OutNode> outProvinces;
    int done = 0, total = (int)china.children.size();
    for (const auto& prov : china.children) {
        OutNode province;
        province.name = prov.name;
        province.adcode = prov.adcode;

        DistrictNode provTree = fetchDistrictTree(prov.adcode, apiKey, 1);
        province.bbox = polyBox(provTree);
        std::cout << "[mapdl] [" << ++done << "/" << total << "] " << province.name
                  << " (" << provTree.children.size() << " 市, 边界点 " << provTree.poly.size() << ")" << std::endl;

        for (const auto& city : provTree.children) {
            OutNode oc;
            oc.name = city.name;
            oc.adcode = city.adcode;

            DistrictNode cityTree = fetchDistrictTree(city.adcode, apiKey, 2);
            if (throttleSec > 0) std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(throttleSec * 1000)));
            oc.bbox = polyBox(cityTree);

            for (const auto& d : cityTree.children) {
                OutNode od;
                od.name = d.name;
                od.adcode = d.adcode;
                std::vector<std::pair<double, double>> spts{{d.lng, d.lat}};
                for (const auto& s : d.children) spts.emplace_back(s.lng, s.lat);
                od.bbox = boxOfPoints(spts);
                oc.children.push_back(std::move(od));
            }
            province.children.push_back(std::move(oc));
        }
        outProvinces.push_back(std::move(province));
        if (throttleSec > 0) std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(throttleSec * 1000)));
    }

    auto buildDistricts = [](const std::vector<OutNode>& dists) {
        JsonValue arr;
        arr.type = JsonValue::Type::Arr;
        for (const auto& d : dists) {
            JsonValue v;
            v.type = JsonValue::Type::Obj;
            v.obj["name"] = strVal(d.name);
            v.obj["adcode"] = strVal(d.adcode);
            v.obj["bbox"] = bboxToJson(d.bbox);
            arr.arr.push_back(std::move(v));
        }
        return arr;
    };

    JsonValue provArr;
    provArr.type = JsonValue::Type::Arr;
    for (const auto& p : outProvinces) {
        JsonValue pv;
        pv.type = JsonValue::Type::Obj;
        pv.obj["name"] = strVal(p.name);
        pv.obj["adcode"] = strVal(p.adcode);
        pv.obj["bbox"] = bboxToJson(p.bbox);
        JsonValue carr;
        carr.type = JsonValue::Type::Arr;
        for (const auto& c : p.children) {
            JsonValue cv;
            cv.type = JsonValue::Type::Obj;
            cv.obj["name"] = strVal(c.name);
            cv.obj["adcode"] = strVal(c.adcode);
            cv.obj["bbox"] = bboxToJson(c.bbox);
            cv.obj["districts"] = buildDistricts(c.children);
            carr.arr.push_back(std::move(cv));
        }
        pv.obj["cities"] = carr;
        provArr.arr.push_back(std::move(pv));
    }
    JsonValue root;
    root.type = JsonValue::Type::Obj;
    root.obj["provinces"] = provArr;

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << root.toJson(2);
    out << "\n";
    out.close();
    return true;
}
