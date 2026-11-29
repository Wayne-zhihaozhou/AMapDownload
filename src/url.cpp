#include "url.hpp"
#include <string>
#include <vector>
#include <sstream>
#include <cctype>

// URL building tools: subdomain expansion, dialect placeholder substitution,
// path-style tile file naming.
namespace url {

const std::vector<std::string> PATH_STYLES = {
    "{z}/{x}/{y}",   // index 0: standard directory style
    "{z}/{xy}",      // index 1: merged xy
    "{z}/{xz}{y}",   // index 2: xz concatenated with y
    "{z}/{x}/{y}"    // index 3: standard directory style (default)
};

// Expand mirror/subdomain placeholders ({s}, {a-c}, {1-4}) into full URLs by
// substituting values into the template, while leaving coordinate placeholders
// ({x},{y},{z}) intact for later getDialectUrl substitution.
std::vector<std::string> expandUrl(const std::string& url) {
    struct Ph { std::string inner; };
    std::vector<Ph> phs;
    std::vector<std::string> segs;   // text between/around placeholders
    size_t i = 0, last = 0;
    while (i < url.size()) {
        if (url[i] == '{') {
            size_t j = url.find('}', i);
            if (j != std::string::npos) {
                phs.push_back({ url.substr(i + 1, j - i - 1) });
                segs.push_back(url.substr(last, i - last));
                i = j + 1; last = i;
            } else { ++i; }
        } else { ++i; }
    }
    segs.push_back(url.substr(last));

    auto expandGroup = [](const std::string& inner) -> std::vector<std::string> {
        std::vector<std::string> vals;
        if (inner == "s") {
            vals = {"0", "1", "2", "3"};
        } else if (inner.find('-') != std::string::npos) {
            size_t dash = inner.find('-');
            char lo = inner[dash - 1];
            char hi = inner[dash + 1];
            if (isalpha(static_cast<unsigned char>(lo))) {
                for (char c = lo; c <= hi; ++c) vals.push_back(std::string(1, c));
            } else if (isdigit(static_cast<unsigned char>(lo))) {
                int a = lo - '0', b = hi - '0';
                for (int k = a; k <= b; ++k) vals.push_back(std::to_string(k));
            } else {
                vals.push_back("{" + inner + "}");
            }
        } else {
            // single token placeholder (e.g. {x},{y},{z}): preserve literally
            vals.push_back("{" + inner + "}");
        }
        return vals;
    };

    std::vector<std::vector<std::string>> valLists;
    for (auto& ph : phs) valLists.push_back(expandGroup(ph.inner));

    // Enumerate the cartesian product via mixed-radix indices, interleaving each
    // placeholder's chosen value with the surrounding template segments.
    size_t total = 1;
    for (auto& vl : valLists) total *= vl.size();
    std::vector<std::string> out;
    out.reserve(total);
    for (size_t c = 0; c < total; ++c) {
        std::string s = segs[0];
        size_t rem = c;
        for (size_t p = 0; p < valLists.size(); ++p) {
            size_t sz = valLists[p].size();
            size_t idx = rem % sz;
            rem /= sz;
            s += valLists[p][idx];
            s += segs[p + 1];
        }
        out.push_back(s);
    }
    if (out.empty()) out.push_back(url);
    return out;
}

std::string getDialectUrl(const std::string& tileName, const std::string& oriUrl, int z, long x, long y) {
    (void)tileName;
    std::string out = oriUrl;
    auto repl = [](std::string& s, const std::string& from, const std::string& to) {
        size_t pos;
        while ((pos = s.find(from)) != std::string::npos) { s.replace(pos, from.size(), to); }
    };
    repl(out, "{z}", std::to_string(z));
    repl(out, "{x}", std::to_string(x));
    repl(out, "{y}", std::to_string(y));
    return out;
}

std::string getFilePathNameNoSuffix(const std::string& pathStyle, int z, long x, long y) {
    std::string out = pathStyle;
    auto repl = [](std::string& s, const std::string& from, const std::string& to) {
        size_t pos;
        while ((pos = s.find(from)) != std::string::npos) { s.replace(pos, from.size(), to); }
    };
    repl(out, "{xy}", std::to_string(x) + std::to_string(y));
    repl(out, "{xz}", std::to_string(x) + std::to_string(z));
    repl(out, "{y}",  std::to_string(y));
    repl(out, "{z}",  std::to_string(z));
    repl(out, "{x}",  std::to_string(x));
    return out;
}

std::string getImageFileSuffix(int imgType, const std::string& oriImgType) {
    // 主信号来自 --format / provider 的 imgType；oriImgType 仅用于 orig(0) 等未指定场景。
    if (imgType == 4 || imgType == 5 || imgType == 6) return "jpg";
    if (imgType == 1) return "png";
    if (oriImgType.empty()) return "png";
    return oriImgType;
}

} // namespace url
