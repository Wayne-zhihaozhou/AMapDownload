#pragma once
#include <vector>
#include <string>

enum RegionId {
    R_BEIJING,
    R_TIANJIN,
    R_HEBEI,
    R_SHANXI,
    R_INNER_MONGOLIA,
    R_LIAONING,
    R_JILIN,
    R_HEILONGJIANG,
    R_SHANGHAI,
    R_JIANGSU,
    R_ZHEJIANG,
    R_ANHUI,
    R_FUJIAN,
    R_JIANGXI,
    R_SHANDONG,
    R_HENAN,
    R_HUBEI,
    R_HUNAN,
    R_GUANGDONG,
    R_GUANGXI,
    R_HAINAN,
    R_CHONGQING,
    R_SICHUAN,
    R_GUIZHOU,
    R_TIBET,
    R_YUNNAN,
    R_SHAANXI,
    R_GANSU,
    R_QINGHAI,
    R_NINGXIA,
    R_XINJIANG,
    R_HONGKONG,
    R_MACAU,
    R_TAIWAN,

    R_HANGZHOU,
    R_SHANGHAI_CITY,
    R_GUANGZHOU,
    R_SHENZHEN,
    R_CHENGDU,
    R_WUHAN,
    R_NANJING,
    R_XIAN,
    R_CHANGSHA,
    R_ZHENGZHOU,
    R_JINAN,
    R_FUZHOU,
    R_NANCHANG,
    R_KUNMING,
    R_GUIYANG,
    R_NANNING,
    R_HAIKOU,
    R_SHIJIAZHUANG,
    R_TAIYUAN,
    R_SHENYANG,
    R_CHANGCHUN,
    R_HARBIN,
    R_DALIAN,
    R_QINGDAO,
    R_XIAMEN,
    R_NINGBO,

    R_COUNT
};

struct RegionEntry {
    RegionId id;
    const char* alias;
    const char* name;
    double minLng, minLat, maxLng, maxLat;
};

namespace region {
    const std::vector<RegionEntry>& all();
    const RegionEntry* findByName(const std::string& name);
}
