#include "amap.hpp"
#include "http.hpp"
#include <string>

namespace {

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

std::vector<std::vector<std::pair<double, double>>> allPolygons(const std::string& body) {
    std::vector<std::vector<std::pair<double, double>>> result;
    size_t from = 0;
    while (true) {
        std::string value = jsonStr(body, from, "polygon");
        if (value.empty()) break;
        from += value.size() + 1;
        std::vector<std::pair<double, double>> pts = parsePolygon(value);
        if (!pts.empty()) result.push_back(std::move(pts));
    }
    return result;
}

std::string geoBoundaryObject(const std::string& body) {
    size_t p = body.find("\"boundary\":");
    if (p == std::string::npos) return "";
    p = body.find('{', p);
    if (p == std::string::npos) return "";
    int depth = 0;
    std::string out;
    for (size_t i = p; i < body.size(); ++i) {
        char c = body[i];
        if (c == '{') { ++depth; }
        else if (c == '}') { --depth; if (depth == 0) { ++i; break; } }
        out += c;
    }
    return out;
}

std::vector<std::pair<double, double>> parseGeoJSONCoords(const std::string& obj) {
    std::vector<double> nums;
    std::string cur;
    auto flush = [&]() {
        if (!cur.empty()) { try { nums.push_back(std::stod(cur)); } catch (...) {} cur.clear(); }
    };
    for (char c : obj) {
        if (c == '-' || c == '.' || (c >= '0' && c <= '9')) cur += c;
        else flush();
    }
    flush();
    std::vector<std::pair<double, double>> pts;
    for (size_t i = 0; i + 1 < nums.size(); i += 2) pts.emplace_back(nums[i], nums[i + 1]);
    return pts;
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
                      "&subdistrict=1&base_tool";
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
    for (const auto& p : allPolygons(body)) {
        if (p.empty()) continue;
        r.poly.insert(r.poly.end(), p.begin(), p.end());
    }
    std::string geo = geoBoundaryObject(body);
    if (!geo.empty()) {
        std::vector<std::pair<double, double>> g = parseGeoJSONCoords(geo);
        if (!g.empty()) r.poly.insert(r.poly.end(), g.begin(), g.end());
    }
    if (r.poly.empty()) {
        r.info = "未找到边界数据";
        return r;
    }
    r.center = jsonStr(body, 0, "center");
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
