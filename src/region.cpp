#include "region.hpp"
#include <algorithm>
#include <cctype>

#define REG(id, alias, name, mnL, mnT, mxL, mxT) { id, alias, name, mnL, mnT, mxL, mxT }

namespace region {

const std::vector<RegionEntry>& all() {
    static const RegionEntry kEntries[] = {
        REG(R_BEIJING,       "北京",       "beijing",      115.70, 39.40, 117.50, 41.10),
        REG(R_TIANJIN,       "天津",       "tianjin",      116.70, 38.50, 118.00, 40.20),
        REG(R_HEBEI,         "河北",       "hebei",        113.60, 36.20, 119.90, 42.60),
        REG(R_SHANXI,        "山西",       "shanxi",       110.20, 34.70, 114.80, 40.90),
        REG(R_INNER_MONGOLIA,"内蒙古",      "innermongolia", 97.20, 37.40, 126.10, 53.60),
        REG(R_LIAONING,      "辽宁",       "liaoning",     119.40, 38.70, 125.80, 44.30),
        REG(R_JILIN,         "吉林",       "jilin",        121.60, 36.90, 131.30, 46.30),
        REG(R_HEILONGJIANG,  "黑龙江",      "heilongjiang", 121.10, 42.30, 135.10, 48.60),
        REG(R_SHANGHAI,      "上海",       "shanghai",     120.85, 30.70, 122.00, 31.90),
        REG(R_JIANGSU,       "江苏",       "jiangsu",      116.40, 30.70, 122.00, 34.90),
        REG(R_ZHEJIANG,      "浙江",       "zhejiang",     118.10, 27.20, 123.00, 31.20),
        REG(R_ANHUI,         "安徽",       "anhui",        114.80, 29.40, 119.60, 34.40),
        REG(R_FUJIAN,        "福建",       "fujian",       115.50, 23.50, 120.70, 28.30),
        REG(R_JIANGXI,       "江西",       "jiangxi",      113.60, 24.50, 116.60, 30.10),
        REG(R_SHANDONG,      "山东",       "shandong",     114.80, 34.30, 122.70, 38.30),
        REG(R_HENAN,         "河南",       "henan",        110.60, 34.20, 116.70, 36.60),
        REG(R_HUBEI,         "湖北",       "hubei",        108.40, 29.00, 116.10, 33.30),
        REG(R_HUNAN,         "湖南",       "hunan",        108.60, 24.70, 114.30, 30.10),
        REG(R_GUANGDONG,     "广东",       "guangdong",    109.70, 20.20, 117.30, 25.50),
        REG(R_GUANGXI,       "广西",       "guangxi",      104.50, 20.90, 112.20, 26.10),
        REG(R_HAINAN,        "海南",       "hainan",       108.50, 18.20, 111.80, 20.20),
        REG(R_CHONGQING,     "重庆",       "chongqing",    105.90, 28.20, 110.10, 32.20),
        REG(R_SICHUAN,       "四川",       "sichuan",      97.40, 25.60, 108.60, 34.40),
        REG(R_GUIZHOU,       "贵州",       "guizhou",      103.60, 24.60, 109.90, 29.30),
        REG(R_TIBET,         "西藏",       "tibet",        78.40, 27.80, 98.00, 35.80),
        REG(R_YUNNAN,        "云南",       "yunnan",       97.50, 21.30, 106.20, 29.20),
        REG(R_SHAANXI,       "陕西",       "shaanxi",      105.50, 31.60, 111.40, 39.60),
        REG(R_GANSU,         "甘肃",       "gansu",        92.30, 36.10, 108.70, 42.90),
        REG(R_QINGHAI,       "青海",       "qinghai",      89.40, 31.60, 103.50, 37.50),
        REG(R_NINGXIA,       "宁夏",       "ningxia",      104.20, 37.20, 108.00, 39.60),
        REG(R_XINJIANG,      "新疆",       "xinjiang",     73.60, 36.80, 96.40, 43.30),
        REG(R_HONGKONG,      "香港",       "hongkong",     113.80, 22.20, 114.40, 22.60),
        REG(R_MACAU,         "澳门",       "macau",        113.50, 22.10, 113.60, 22.20),
        REG(R_TAIWAN,        "台湾",       "taiwan",       120.00, 21.90, 122.00, 25.30),

        REG(R_HANGZHOU,      "杭州",       "hangzhou",     118.76, 29.65, 120.73, 31.49),
        REG(R_SHANGHAI_CITY,"上海市",       "shanghaicity",120.85, 30.70, 122.00, 31.90),
        REG(R_GUANGZHOU,     "广州",       "guangzhou",    112.84, 22.34, 114.53, 23.96),
        REG(R_SHENZHEN,      "深圳",       "shenzhen",     113.78, 22.48, 114.63, 22.85),
        REG(R_CHENGDU,       "成都",       "chengdu",      102.58, 29.85, 104.95, 31.10),
        REG(R_WUHAN,         "武汉",       "wuhan",        113.83, 29.73, 115.48, 31.24),
        REG(R_NANJING,       "南京",       "nanjing",      116.45, 31.07, 119.06, 32.44),
        REG(R_XIAN,          "西安",       "xian",         107.82, 32.97, 110.28, 34.35),
        REG(R_CHANGSHA,      "长沙",       "changsha",     112.68, 27.84, 114.33, 28.53),
        REG(R_ZHENGZHOU,     "郑州",       "zhengzhou",    112.83, 34.24, 114.08, 34.96),
        REG(R_JINAN,         "济南",       "jinan",        116.29, 36.27, 117.35, 37.28),
        REG(R_FUZHOU,        "福州",       "fuzhou",       116.58, 25.74, 118.42, 26.37),
        REG(R_NANCHANG,      "南昌",       "nanchang",     115.29, 27.84, 116.64, 29.30),
        REG(R_KUNMING,       "昆明",       "kunming",      102.05, 24.34, 103.29, 25.52),
        REG(R_GUIYANG,       "贵阳",       "guiyang",      106.07, 26.15, 107.43, 27.32),
        REG(R_NANNING,       "南宁",       "nanning",      107.18, 21.89, 108.53, 23.33),
        REG(R_HAIKOU,        "海口",       "haikou",       109.71, 19.78, 110.63, 20.29),
        REG(R_SHIJIAZHUANG,  "石家庄",      "shijiazhuang", 114.18, 37.85, 115.38, 38.72),
        REG(R_TAIYUAN,       "太原",       "taiyuan",      111.47, 37.39, 112.83, 38.11),
        REG(R_SHENYANG,      "沈阳",       "shenyang",     121.36, 41.17, 123.69, 42.11),
        REG(R_CHANGCHUN,     "长春",       "changchun",    124.85, 43.35, 126.39, 44.50),
        REG(R_HARBIN,        "哈尔滨",      "harbin",       125.27, 44.23, 127.82, 46.60),
        REG(R_DALIAN,        "大连",       "dalian",       120.79, 38.54, 122.08, 39.71),
        REG(R_QINGDAO,       "青岛",       "qingdao",      119.06, 35.78, 120.73, 37.23),
        REG(R_XIAMEN,        "厦门",       "xiaomen",      117.38, 24.26, 118.37, 24.75),
        REG(R_NINGBO,        "宁波",       "ningbo",       120.86, 29.57, 122.18, 30.61),
    };
    static const std::vector<RegionEntry> v(std::begin(kEntries), std::end(kEntries));
    return v;
}

static std::string toLower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

const RegionEntry* findByName(const std::string& name) {
    std::string target = toLower(name);
    if (target.empty()) return nullptr;
    for (const auto& e : all()) {
        if (toLower(e.alias) == target || toLower(e.name) == target) return &e;
    }
    return nullptr;
}

}
