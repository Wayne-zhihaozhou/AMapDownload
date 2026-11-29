#include "regiondb.hpp"
#include "json.hpp"
#include <fstream>
#include <map>
#include <vector>

namespace {
    std::string safe_str(const json_value* v) {
        if (!v || !v->is_str()) return std::string();
        return v->as_str();
    }
    double safe_num(const json_value* v, double def = 0) {
        if (!v || !v->is_num()) return def;
        return v->as_num();
    }
}

namespace regiondb {

static std::vector<region> g_g_regions;
static std::map<std::string, const region*> g_g_by_name;
static std::map<std::string, const region*> g_g_by_adcode;

void collect_regions(const json_value& node, int level, std::vector<region>& out) {
    region r;
    r.name = safe_str(node.member("name"));
    r.adcode = safe_str(node.member("adcode"));
    const json_value* bb = node.member("bbox");
    if (bb) {
        r.min_lng = safe_num(bb->member("minlng"));
        r.min_lat = safe_num(bb->member("minlat"));
        r.max_lng = safe_num(bb->member("maxlng"));
        r.max_lat = safe_num(bb->member("maxlat"));
    }
    out.push_back(r);
    const json_value* kids = node.member(level == 0 ? "cities" : "districts");
    if (kids && kids->is_arr()) {
        for (const auto& c : kids->arr) collect_regions(c, level + 1, out);
    }
}

bool load(const std::string& path) {
    reset();
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    if (text.empty()) return false;
    json_value root;
    try {
        root = json_value::parse(text);
    } catch (const json_parse_error&) {
        return false;
    }
    const json_value* provinces = root.member("provinces");
    if (!provinces || !provinces->is_arr()) return false;

    for (const auto& p : provinces->arr) collect_regions(p, 0, g_g_regions);

    for (const auto& r : g_g_regions) {
        if (!r.name.empty()) g_g_by_name[r.name] = &r;
        if (!r.adcode.empty()) g_g_by_adcode[r.adcode] = &r;
    }
    return !g_g_regions.empty();
}

const region* find_by_name(const std::string& name) {
    auto it = g_g_by_name.find(name);
    return it == g_g_by_name.end() ? nullptr : it->second;
}

const region* find_by_adcode(const std::string& adcode) {
    auto it = g_g_by_adcode.find(adcode);
    return it == g_g_by_adcode.end() ? nullptr : it->second;
}

const region* find(const std::string& name_or_adcode) {
    const region* r = find_by_name(name_or_adcode);
    if (r) return r;
    return find_by_adcode(name_or_adcode);
}

void reset() {
    g_g_regions.clear();
    g_g_by_name.clear();
    g_g_by_adcode.clear();
}

}
