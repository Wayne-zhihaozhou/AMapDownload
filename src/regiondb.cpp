#include "regiondb.hpp"
#include "json.hpp"
#include <fstream>
#include <map>
#include <vector>

namespace {
    std::string safeStr(const JsonValue* v) {
        if (!v || !v->isStr()) return std::string();
        return v->asStr();
    }
    double safeNum(const JsonValue* v, double def = 0) {
        if (!v || !v->isNum()) return def;
        return v->asNum();
    }
}

namespace regiondb {

static std::vector<Region> gRegions;
static std::map<std::string, const Region*> gByName;
static std::map<std::string, const Region*> gByAdcode;

void collectRegions(const JsonValue& node, int level, std::vector<Region>& out) {
    Region r;
    r.name = safeStr(node.member("name"));
    r.adcode = safeStr(node.member("adcode"));
    const JsonValue* bb = node.member("bbox");
    if (bb) {
        r.minLng = safeNum(bb->member("minlng"));
        r.minLat = safeNum(bb->member("minlat"));
        r.maxLng = safeNum(bb->member("maxlng"));
        r.maxLat = safeNum(bb->member("maxlat"));
    }
    out.push_back(r);
    const JsonValue* kids = node.member(level == 0 ? "cities" : "districts");
    if (kids && kids->isArr()) {
        for (const auto& c : kids->arr) collectRegions(c, level + 1, out);
    }
}

bool load(const std::string& path) {
    reset();
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    if (text.empty()) return false;
    JsonValue root;
    try {
        root = JsonValue::parse(text);
    } catch (const JsonParseError&) {
        return false;
    }
    const JsonValue* provinces = root.member("provinces");
    if (!provinces || !provinces->isArr()) return false;

    for (const auto& p : provinces->arr) collectRegions(p, 0, gRegions);

    for (const auto& r : gRegions) {
        if (!r.name.empty()) gByName[r.name] = &r;
        if (!r.adcode.empty()) gByAdcode[r.adcode] = &r;
    }
    return !gRegions.empty();
}

const Region* findByName(const std::string& name) {
    auto it = gByName.find(name);
    return it == gByName.end() ? nullptr : it->second;
}

const Region* findByAdcode(const std::string& adcode) {
    auto it = gByAdcode.find(adcode);
    return it == gByAdcode.end() ? nullptr : it->second;
}

const Region* find(const std::string& nameOrAdcode) {
    const Region* r = findByName(nameOrAdcode);
    if (r) return r;
    return findByAdcode(nameOrAdcode);
}

void reset() {
    gRegions.clear();
    gByName.clear();
    gByAdcode.clear();
}

}
