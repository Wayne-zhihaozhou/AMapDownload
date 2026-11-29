#include "amap.hpp"
#include "http.hpp"
#include "json.hpp"
#include <string>
#include <thread>
#include <chrono>
#include <fstream>
#include <iostream>

namespace {

std::string percent_encode_utf8(const std::string& s) {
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

std::string json_str(const std::string& s, size_t from, const std::string& key) {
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

std::vector<std::pair<double, double>> parse_polygon(const std::string& value) {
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

district_node json_to_node(const json_value& v) {
    district_node n;
    const json_value* name = v.member("name");
    if (name && name->is_str()) n.name = name->as_str();
    const json_value* adcode = v.member("adcode");
    if (adcode && adcode->is_str()) n.adcode = adcode->as_str();
    const json_value* citycode = v.member("citycode");
    if (citycode && citycode->is_str()) n.citycode = citycode->as_str();
    const json_value* level = v.member("level");
    if (level && level->is_str()) n.level = level->as_str();
    const json_value* center = v.member("center");
    if (center && center->is_str()) {
        n.center = center->as_str();
        std::string c = n.center;
        size_t comma = c.find(',');
        if (comma != std::string::npos) {
            try {
                n.lng = std::stod(c.substr(0, comma));
                n.lat = std::stod(c.substr(comma + 1));
            } catch (...) {}
        }
    }
    const json_value* polyline = v.member("polyline");
    if (polyline && polyline->is_str()) {
        n.poly = parse_polygon(polyline->as_str());
    }
    const json_value* children = v.member("districts");
    if (children && children->is_arr()) {
        for (const auto& c : children->arr_) n.children.push_back(json_to_node(c));
    }
    return n;
}

std::string build_tree_url(const std::string& keywords, const std::string& api_key, int subdistrict) {
    return "https://restapi.amap.com/v3/config/district?keywords=" +
           percent_encode_utf8(keywords) + "&key=" + api_key +
           "&subdistrict=" + std::to_string(subdistrict) + "&extensions=all";
}

}

amap_result amap::fetch_district_bbox(const std::string& place_name, const std::string& api_key) {
    amap_result r;
    r.place_name = place_name;
    if (api_key.empty()) {
        r.info = "缺少API Key";
        return r;
    }
    std::string url = "https://restapi.amap.com/v3/config/district?keywords=" +
                       percent_encode_utf8(place_name) + "&key=" + api_key +
                       "&subdistrict=1&extensions=all";
    http_client client("", "mapdl-amap-boundary/1.0");
    http_res res = client.get_file_bytes(url, 2);
    if (!res.ok || res.data.empty()) {
        r.info = "网络请求失败";
        return r;
    }
    std::string body(reinterpret_cast<const char*>(res.data.data()), res.data.size());
    std::string status = json_str(body, 0, "status");
    std::string info = json_str(body, 0, "info");
    r.info = info;
    if (status != "1") {
        return r;
    }
    json_value body_val;
    try {
        body_val = json_value::parse(body);
    } catch (const json_parse_error&) {
        r.info = "JSON解析失败";
        return r;
    }
    const json_value* districts = body_val.member("districts");
    if (!districts || !districts->is_arr() || districts->arr_.empty()) {
        r.info = "未返回行政区数据";
        return r;
    }
    district_node node = json_to_node(districts->arr_[0]);
    r.center = json_str(body, 0, "center");
    if (!node.poly.empty()) {
        r.poly = node.poly;
    } else {
        for (const auto& c : node.children) r.poly.emplace_back(c.lng, c.lat);
    }
    if (r.poly.empty()) {
        r.info = "未找到边界数据";
        return r;
    }
    r.min_lng = r.max_lng = r.poly[0].first;
    r.min_lat = r.max_lat = r.poly[0].second;
    for (const auto& p : r.poly) {
        if (p.first < r.min_lng) r.min_lng = p.first;
        if (p.first > r.max_lng) r.max_lng = p.first;
        if (p.second < r.min_lat) r.min_lat = p.second;
        if (p.second > r.max_lat) r.max_lat = p.second;
    }
    r.ok = true;
    return r;
}

district_node amap::fetch_district_tree(const std::string& keywords, const std::string& api_key, int subdistrict, int retries) {
    if (api_key.empty()) return {};
    http_client client("", "mapdl-amap-boundary/1.0");
    std::string url = build_tree_url(keywords, api_key, subdistrict);
    for (int attempt = 0; attempt <= retries; ++attempt) {
        http_res res = client.get_file_bytes(url, 2);
        if (!res.ok || res.data.empty()) {
            std::this_thread::sleep_for(std::chrono::seconds(1 << std::min(attempt, 4)));
            continue;
        }
        std::string body(reinterpret_cast<const char*>(res.data.data()), res.data.size());
        std::string status = json_str(body, 0, "status");
        if (status != "1") {
            std::this_thread::sleep_for(std::chrono::seconds(2 << std::min(attempt, 3)));
            continue;
        }
        json_value body_val;
        try {
            body_val = json_value::parse(body);
        } catch (const json_parse_error&) {
            return {};
        }
        const json_value* districts = body_val.member("districts");
        if (!districts || !districts->is_arr() || districts->arr_.empty()) return {};
        return json_to_node(districts->arr_[0]);
    }
    return {};
}
