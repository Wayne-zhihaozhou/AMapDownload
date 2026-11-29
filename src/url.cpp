#include "url.hpp"
#include <string>
#include <vector>
#include <sstream>
#include <cctype>

namespace url {

const std::vector<std::string> path_styles = {
    "{z}/{x}/{y}",
    "{z}/{xy}",
    "{z}/{xz}{y}",
    "{z}/{x}/{y}"
};

std::vector<std::string> expand_url(const std::string& url) {
    struct ph { std::string inner; };
    std::vector<ph> phs;
    std::vector<std::string> segs;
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

    auto expand_group = [](const std::string& inner) -> std::vector<std::string> {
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
            vals.push_back("{" + inner + "}");
        }
        return vals;
    };

    std::vector<std::vector<std::string>> val_lists;
    for (auto& ph : phs) val_lists.push_back(expand_group(ph.inner));

    size_t total = 1;
    for (auto& vl : val_lists) total *= vl.size();
    std::vector<std::string> out;
    out.reserve(total);
    for (size_t c = 0; c < total; ++c) {
        std::string s = segs[0];
        size_t rem = c;
        for (size_t p = 0; p < val_lists.size(); ++p) {
            size_t sz = val_lists[p].size();
            size_t idx = rem % sz;
            rem /= sz;
            s += val_lists[p][idx];
            s += segs[p + 1];
        }
        out.push_back(s);
    }
    if (out.empty()) out.push_back(url);
    return out;
}

std::string get_dialect_url(const std::string& ori_url, int z, long x, long y) {
    std::string out = ori_url;
    auto repl = [](std::string& s, const std::string& from, const std::string& to) {
        size_t pos;
        while ((pos = s.find(from)) != std::string::npos) { s.replace(pos, from.size(), to); }
    };
    repl(out, "{z}", std::to_string(z));
    repl(out, "{x}", std::to_string(x));
    repl(out, "{y}", std::to_string(y));
    return out;
}

std::string get_file_path_name_no_suffix(const std::string& path_style, int z, long x, long y) {
    std::string out = path_style;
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

std::string get_image_file_suffix(int img_type, const std::string& ori_img_type) {
    if (img_type == 1) return "png";
    if (ori_img_type.empty()) return "png";
    return ori_img_type;
}

}
