/* lvgl_converter.cpp
 * Fast C++ port of the reverse-engineered tiles-to-lvgl tool.
 *
 * Converts PNG map tiles found under numbered subfolders into LVGL binary images:
 *   [ uint32 LE header ][ RGB565 pixel data ]
 *
 * Header  : num = (((height << 11) | width) << 10) | 4;   written little-endian.
 * Pixel   : r5=R>>3, g6=G>>2, b5=B>>3; word=(r5<<11)|(g6<<5)|b5.
 *           Output is RGB565SWAP: word written big-endian (high byte first).
 *
 * Speed wins over the original C# build:
 *   - stb_image decodes PNGs straight into a buffer (no per-pixel GetPixel()).
 *   - packing runs in one tight, auto-vectorised loop over flat buffers.
 *   - workers run on std::thread with an atomic progress counter (no busy poll).
 */
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include <filesystem>
#include "png_decoder.h"

namespace fs = std::filesystem;

struct options {
    std::string folder_path;
    std::string output_path;
    bool        show_help     = false;
};

static const int       max_workers       = 16;

struct task_item { size_t start; size_t len; int ok = 0; };

/* ---- argument parsing -------------------------------------------------- */

static void print_usage(std::FILE *w)
{
    std::fprintf(w, "tiles-to-lvgl - convert PNG map tiles into LVGL binary images (.bin)\n\n");
    std::fprintf(w, "Usage:\n");
    std::fprintf(w, "  tiles-to-lvgl <inputFolder> [options]\n\n");
    std::fprintf(w, "Arguments:\n");
    std::fprintf(w, "  <inputFolder>    Folder containing numbered subfolders of PNG map tiles (required).\n\n");
    std::fprintf(w, "Options:\n");
    std::fprintf(w, "  --output <dir>   Write .bin files under this directory instead of next to\n");
    std::fprintf(w, "                   the source PNGs (relative folder structure is preserved).\n");
    std::fprintf(w, "                   -o is a short form of --output.\n");
    std::fprintf(w, "  -h, --help       Show this help and exit.\n\n");
    std::fprintf(w, "Exit codes: 0 = all converted, 1 = some errors, 2 = usage/argument error.\n");
}

static options parse_args(int argc, char **argv)
{
    options o;
    int positional_count = 0;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            o.show_help = true;
        } else if (a == "--output" || a == "-o") {
            if (i + 1 >= argc) throw std::runtime_error(std::string(a) + " requires a value.");
            o.output_path = argv[++i];
        } else if (!a.empty() && a[0] == '-') {
            /* Accept both single and double dash forms for friendliness. */
            std::string inner = a.substr(1);
            if (inner == "h" || inner == "help") { o.show_help = true; continue; }
            throw std::runtime_error("Unknown option: " + a);
        } else {
            if (positional_count == 0) { o.folder_path = a; ++positional_count; }
            else throw std::runtime_error("Unexpected argument: " + a);
        }
    }
    if (!o.show_help && positional_count == 0)
        throw std::runtime_error("Missing required <inputFolder> argument.");
    return o;
}

/* ---- tile collection --------------------------------------------------- */

/* A subfolder is traversed only when its name parses as an integer >= 0,
 * matching the original int.TryParse(name) && n >= 0 rule. */
static bool is_numeric_dir(const std::string &name)
{
    if (name.empty()) return false;
    const char *s = name.c_str();
    char *end = nullptr;
    long long v = std::strtoll(s, &end, 10);
    if (end != s + name.size()) return false;      /* must consume the whole name */
    return v >= 0 && v <= 2147483647LL;
}

static bool has_png_extension(const std::string &ext)
{
    /* ext includes the leading dot, e.g. ".png"; compare case-insensitively. */
    return ext.size() == 4 &&
           (ext[1] == 'p' || ext[1] == 'P') &&
           (ext[2] == 'n' || ext[2] == 'N') &&
           (ext[3] == 'g' || ext[3] == 'G');
}

static void collect_tiles(const fs::path &dir, std::vector<std::string> &out)
{
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::directory_entry &entry = *it;
        fs::file_status st = entry.status(ec);
        if (st.type() == fs::file_type::directory) {
            if (is_numeric_dir(entry.path().filename().string()))
                collect_tiles(entry.path(), out);
        } else if (st.type() == fs::file_type::regular) {
            if (has_png_extension(entry.path().extension().string()))
                out.push_back(entry.path().string());
        }
    }
}

/* ---- per-tile conversion ---------------------------------------------- */

static bool write_bin(const std::string &out_path, const unsigned char *data, size_t size)
{
    std::FILE *f = std::fopen(out_path.c_str(), "wb");
    if (!f) return false;
    bool ok = std::fwrite(data, 1, size, f) == size && std::fclose(f) == 0;
    if (!ok) std::remove(out_path.c_str());
    return ok;
}

static bool convert_one(const std::string &in_path, const options &opt)
{
    fs::path p(in_path);
    fs::path out_path;
    if (!opt.output_path.empty()) {
        fs::path rel = fs::relative(p, opt.folder_path);
        out_path = fs::path(opt.output_path) / rel.replace_extension(".bin");
    } else {
        out_path = p.parent_path() / (p.filename().stem().string() + ".bin");
    }

    int w = 0, h = 0;
    unsigned char *rgba = png_load_rgba(in_path.c_str(), &w, &h);
    if (!rgba) return false;

    const size_t px = (size_t)w * (size_t)h;
    std::vector<unsigned char> buf(4 + px * 2);
    unsigned char *out = buf.data();

    /* Header: little-endian uint32. */
    uint32_t num = ((uint32_t)h << 11) | (uint32_t)w;
    num = (num << 10) | 4u;
    out[0] = (unsigned char)(num & 0xFF);
    out[1] = (unsigned char)((num >> 8) & 0xFF);
    out[2] = (unsigned char)((num >> 16) & 0xFF);
    out[3] = (unsigned char)((num >> 24) & 0xFF);

    unsigned char *pix = out + 4;
    const unsigned char *src = rgba;
    for (size_t i = 0; i < px; ++i) {
        uint16_t word = ((src[0] >> 3) << 11) | ((src[1] >> 2) << 5) | (src[2] >> 3);
        /* RGB565SWAP: big-endian, high byte first. */
        pix[0] = (unsigned char)(word >> 8);
        pix[1] = (unsigned char)(word & 0xFF);
        pix += 2; src += 4;
    }
    png_free(rgba);

    if (!opt.output_path.empty()) {
        std::error_code ec;
        fs::create_directories(out_path.parent_path(), ec);
        if (ec) return false;
    }

    return write_bin(out_path.string(), out, buf.size());
}

/* ---- orchestration ----------------------------------------------------- */

static int convert_tiles(const std::vector<std::string> &files, const options &opt)
{
    const size_t n = files.size();
    int num_workers = (int)(n < (size_t)max_workers ? n : (size_t)max_workers);
    if (num_workers < 1) num_workers = 1;

    size_t per = n / (size_t)num_workers;
    size_t rem = n - per * (size_t)num_workers;

    std::vector<task_item> tasks(num_workers);
    for (int i = 0; i < num_workers; ++i) {
        tasks[i].start = i * per;
        tasks[i].len   = per + ((i == num_workers - 1) ? rem : 0);
    }

    std::atomic<size_t> done_count{0};

    auto worker = [&](task_item &t) {
        for (size_t i = 0; i < t.len; ++i) {
            if (convert_one(files[t.start + i], opt)) t.ok++;
            done_count.fetch_add(1, std::memory_order_relaxed);
        }
    };

    std::vector<std::thread> ths;
    ths.reserve(num_workers);
    for (int i = 0; i < num_workers; ++i) ths.emplace_back(worker, std::ref(tasks[i]));

    /* Live progress line, cleared when done. */
    std::thread monitor([&] {
        while (done_count.load(std::memory_order_relaxed) < n) {
            std::fprintf(stdout, "\r  Converting ... (%zu/%zu)", done_count.load(), n);
            std::fflush(stdout);
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        std::fprintf(stdout, "\n");
    });

    for (auto &t : ths) t.join();
    monitor.join();

    int ok = 0;
    for (const task_item &t : tasks) ok += t.ok;
    return ok;
}

/* ---- entry point ------------------------------------------------------- */

int main(int argc, char **argv)
{
    options opt;
    try {
        opt = parse_args(argc, argv);
    } catch (const std::exception &ex) {
        std::fprintf(stderr, "Error: %s\n\n", ex.what());
        print_usage(stderr);
        return 2;
    }

    if (opt.show_help) { print_usage(stdout); return 0; }

    std::error_code ec;
    if (!fs::exists(opt.folder_path, ec) || !fs::is_directory(opt.folder_path, ec)) {
        std::fprintf(stderr, "Error: Folder not found: %s\n", opt.folder_path.c_str());
        return 2;
    }

    std::vector<std::string> files;
    collect_tiles(opt.folder_path, files);
    if (files.empty()) {
        std::fprintf(stderr, "Error: No PNG map tiles found under '%s'.\n", opt.folder_path.c_str());
        return 1;
    }

    std::printf("LVGL map-tile converter\n");
    std::printf("  Folder      : %s\n", opt.folder_path.c_str());
    if (!opt.output_path.empty())
        std::printf("  Output dir  : %s\n", opt.output_path.c_str());
    std::printf("  Format      : RGB565SWAP\n");
    std::printf("  Tiles found : %zu\n\n", files.size());

    int ok = convert_tiles(files, opt);

    std::printf("\n");
    if (ok == (int)files.size()) {
        std::printf("Conversion completed. All %zu tiles converted.\n", files.size());
        return 0;
    }
    std::printf("Conversion completed. %d OK, %zu error(s).\n", ok, files.size() - (size_t)ok);
    return 1;
}
