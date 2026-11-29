#include "amap.hpp"
#include "http.hpp"
#include "json.hpp"
#include <string>
#include <thread>
#include <chrono>
#include <fstream>
#include <iostream>

namespace {

json_value str_val(const std::string& s) {
    json_value v;
    v.kind_ = json_value::type::str;
    v.sval_ = s;
    return v;
}

json_value num_val(double n) {
    json_value v;
    v.kind_ = json_value::type::num;
    v.num_ = n;
    return v;
}

json_value bbox_to_json(const bbox& b) {
    json_value v;
    v.kind_ = json_value::type::obj;
    v.obj_["minlng"] = num_val(b.min_lng);
    v.obj_["minlat"] = num_val(b.min_lat);
    v.obj_["maxlng"] = num_val(b.max_lng);
    v.obj_["maxlat"] = num_val(b.max_lat);
    return v;
}

bbox box_of_points(const std::vector<std::pair<double, double>>& pts) {
    bbox b{};
    b.min_lng = b.max_lng = pts.empty() ? 0 : pts[0].first;
    b.min_lat = b.max_lat = pts.empty() ? 0 : pts[0].second;
    for (const auto& p : pts) {
        if (p.first < b.min_lng) b.min_lng = p.first;
        if (p.first > b.max_lng) b.max_lng = p.first;
        if (p.second < b.min_lat) b.min_lat = p.second;
        if (p.second > b.max_lat) b.max_lat = p.second;
    }
    return b;
}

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

bool amap::export_config(const std::string& api_key, const std::string& path, double throttle_sec) {
    if (api_key.empty()) return false;

    struct out_node {
        std::string name;
        std::string adcode;
        bbox bbox{};
        std::vector<out_node> children;
    };

    auto poly_box = [](const district_node& n) -> bbox {
        if (!n.poly.empty()) return box_of_points(n.poly);
        std::vector<std::pair<double, double>> pts;
        for (const auto& c : n.children) {
            pts.emplace_back(c.lng, c.lat);
            for (const auto& gc : c.poly) pts.push_back(gc);
        }
        return box_of_points(pts);
    };

    auto china = fetch_district_tree("中国", api_key, 1);

    std::vector<out_node> out_provinces;
    int done = 0, total = (int)china.children.size();
    for (const auto& prov : china.children) {
        out_node province;
        province.name = prov.name;
        province.adcode = prov.adcode;

        district_node prov_tree = fetch_district_tree(prov.adcode, api_key, 1);
        province.bbox = poly_box(prov_tree);
        std::cout << "[mapdl] [" << ++done << "/" << total << "] " << province.name
                  << " (" << prov_tree.children.size() << " 市, 边界点 " << prov_tree.poly.size() << ")" << std::endl;

        for (const auto& city : prov_tree.children) {
            out_node oc;
            oc.name = city.name;
            oc.adcode = city.adcode;

            district_node city_tree = fetch_district_tree(city.adcode, api_key, 2);
            if (throttle_sec > 0) std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(throttle_sec * 1000)));
            oc.bbox = poly_box(city_tree);

            for (const auto& d : city_tree.children) {
                out_node od;
                od.name = d.name;
                od.adcode = d.adcode;
                std::vector<std::pair<double, double>> spts{{d.lng, d.lat}};
                for (const auto& s : d.children) spts.emplace_back(s.lng, s.lat);
                od.bbox = box_of_points(spts);
                oc.children.push_back(std::move(od));
            }
            province.children.push_back(std::move(oc));
        }
        out_provinces.push_back(std::move(province));
        if (throttle_sec > 0) std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(throttle_sec * 1000)));
    }

    auto build_districts = [](const std::vector<out_node>& dists) {
        json_value arr;
        arr.kind_ = json_value::type::arr;
        for (const auto& d : dists) {
            json_value v;
            v.kind_ = json_value::type::obj;
            v.obj_["name"] = str_val(d.name);
            v.obj_["adcode"] = str_val(d.adcode);
            v.obj_["bbox"] = bbox_to_json(d.bbox);
            arr.arr_.push_back(std::move(v));
        }
        return arr;
    };

    json_value prov_arr;
    prov_arr.kind_ = json_value::type::arr;
    for (const auto& p : out_provinces) {
        json_value pv;
        pv.kind_ = json_value::type::obj;
        pv.obj_["name"] = str_val(p.name);
        pv.obj_["adcode"] = str_val(p.adcode);
        pv.obj_["bbox"] = bbox_to_json(p.bbox);
        json_value carr;
        carr.kind_ = json_value::type::arr;
        for (const auto& c : p.children) {
            json_value cv;
            cv.kind_ = json_value::type::obj;
            cv.obj_["name"] = str_val(c.name);
            cv.obj_["adcode"] = str_val(c.adcode);
            cv.obj_["bbox"] = bbox_to_json(c.bbox);
            cv.obj_["districts"] = build_districts(c.children);
            carr.arr_.push_back(std::move(cv));
        }
        pv.obj_["cities"] = carr;
        prov_arr.arr_.push_back(std::move(pv));
    }
    json_value root;
    root.kind_ = json_value::type::obj;
    root.obj_["provinces"] = prov_arr;

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << root.to_json(2);
    out << "\n";
    out.close();
    return true;
}
