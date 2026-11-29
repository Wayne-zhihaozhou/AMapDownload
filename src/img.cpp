#include "img.hpp"
#include <windows.h>
#include <gdiplus.h>
#include <cstring>
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")

// Image read/write via GDI+ (Windows native). Supports PNG/JPEG/BMP. Tiles handled as 8-bit RGBA.

namespace img {
using namespace Gdiplus;

static ULONG_PTR g_gdiplusToken = 0;
static bool g_gdiplusInited = false;

static void ensureGdiplus() {
    if (g_gdiplusInited) return;
    static GdiplusStartupInput gsi;
    memset(&gsi, 0, sizeof(gsi));
    gsi.GdiplusVersion = 1;
    GdiplusStartup(&g_gdiplusToken, &gsi, nullptr);
    g_gdiplusInited = true;
}

static std::wstring ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int cnt = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (cnt <= 1) return std::wstring();
    std::wstring r(cnt, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &r[0], cnt);
    return r;
}

static void toRgba(Gdiplus::Image* img, RgbaImage& im) {
    int w = img->GetWidth();
    int h = img->GetHeight();
    if (w <= 0 || h <= 0) return;
    im.w = w; im.h = h;
    im.px.resize((size_t)w * h * 4);
    Bitmap bmp(w, h, 4 * w, PixelFormat32bppARGB, nullptr);
    Graphics graphics(&bmp);
    graphics.SetInterpolationMode(InterpolationModeHighQuality);
    graphics.DrawImage(img, 0, 0, w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            Color c;
            bmp.GetPixel(x, y, &c);
            size_t idx = ((size_t)y * w + x) * 4;
            im.px[idx+0] = c.GetR();
            im.px[idx+1] = c.GetG();
            im.px[idx+2] = c.GetB();
            im.px[idx+3] = c.GetA();
        }
    }
    im.ok = true;
}

RgbaImage readTile(const std::string& path) {
    ensureGdiplus();
    RgbaImage im;
    Gdiplus::Image* img = Gdiplus::Image::FromFile(ToWide(path).c_str());
    if (!img) return im;
    toRgba(img, im);
    delete img;
    return im;
}

static IStream* memToIStream(const std::vector<uint8_t>& data) {
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, (size_t)data.size());
    if (!hmem) return nullptr;
    void* p = GlobalLock(hmem);
    if (!p) { GlobalFree(hmem); return nullptr; }
    memcpy(p, data.data(), data.size());
    GlobalUnlock(hmem);
    IStream* stm = nullptr;
    CreateStreamOnHGlobal(hmem, TRUE, &stm);
    return stm;
}

RgbaImage readTileMem(const std::vector<uint8_t>& data) {
    ensureGdiplus();
    RgbaImage im;
    if (data.empty()) return im;
    IStream* stm = memToIStream(data);
    if (!stm) return im;
    Gdiplus::Image* img = Gdiplus::Image::FromStream(stm);
    stm->Release();
    if (!img) return im;
    toRgba(img, im);
    delete img;
    return im;
}

static bool writeGdiplus(const RgbaImage& im, const std::string& path, const std::string& format, float jpgQuality) {
    (void)jpgQuality;
    ensureGdiplus();
    int w = im.w, h = im.h;
    if (w <= 0 || h <= 0) return false;
    Bitmap bmp(w, h, 4 * w, PixelFormat32bppARGB, nullptr);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t s = ((size_t)y * w + x) * 4;
            Color c(im.px[s+3], im.px[s+0], im.px[s+1], im.px[s+2]); // A,R,G,B
            bmp.GetPixel(x, y, &c);
        }
    }
    std::wstring wpath = ToWide(path);
    const GUID* guid;
    if (format == "jpg" || format == "jpeg") guid = &ImageFormatJPEG;
    else if (format == "bmp") guid = &ImageFormatBMP;
    else guid = &ImageFormatPNG;
    return bmp.Save(wpath.c_str(), guid, nullptr) == Ok;
}

bool writeImage(const RgbaImage& im, const std::string& path, const std::string& format, float jpgQuality) {
    return writeGdiplus(im, path, format, jpgQuality);
}

bool saveRaw(const std::vector<uint8_t>& data, const std::string& path) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    size_t n = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), f);
    fclose(f);
    return n == data.size();
}
}
