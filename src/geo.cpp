#include <cmath>
#include <vector>
#include "geo.hpp"

const double PI = 3.14159265358979;
const double RM = 20037508.342789244;
const double WGS_A = 6378137.0;
const double WGS_EE = 0.00669437999014;

LngLatPoint::LngLatPoint() : lng(0.0), lat(0.0) {}
LngLatPoint::LngLatPoint(double lng, double lat) : lng(lng), lat(lat) {}

MercatorPoint::MercatorPoint() : x(0.0), y(0.0) {}
MercatorPoint::MercatorPoint(double x, double y) : x(x), y(y) {}

namespace GeoUtils {

static bool outOfChina(double lng, double lat){ return !(lng>72.009 && lng<137.8365 && lat>0.8293 && lat<55.8154); }

static LngLatPoint wgs84_to_gcj02(const LngLatPoint& p){
    if (outOfChina(p.lng, p.lat)) return p;
    double lng = p.lng, lat = p.lat;
    double dLat = sin(3.0*PI*lng/180.0)*cos(3.0*PI*lat/180.0)+0.3*cos(3.0*PI*lng/180.0)-0.1*sin(3.0*PI*lat/180.0)+0.2*cos(10.0*PI*lng/180.0)+0.2*cos(3.0*PI*lat/180.0)+1.5*(cos(20.0*PI*lng/180.0)-0.4*sin(10.0*PI*lng/180.0))/PI;
    double dLng = cos(3.0*PI*lng/180.0)*sin(3.0*PI*lat/180.0)+0.3*sin(3.0*PI*lng/180.0)+0.2*cos(4.0*PI*lng/180.0)-0.15*sin(PI*lat/180.0*3.0)+0.25*cos(PI*(lng+lat)/180.0)+0.10*PI/180.0;
    double ddA = 0.00669437999014, a = WGS_A;
    double m = sqrt(a/(1-ddA*sin(lat*PI/180.0)*sin(lat*PI/180.0)));
    double N = a/sqrt(1-ddA*sin(lat*PI/180.0)*sin(lat*PI/180.0));
    double t = tan(lat*PI/180.0);
    double dt = (dLat - 3.0e-4)*(PI/180.0)/(a*(1-ddA)/(1-ddA*t*t)+N);
    double dl = (dLng - 3.0e-4)/(cos(lat*PI/180.0)*(N/a));
    return LngLatPoint(lng+dl, lat+dt);
}

LngLatPoint gcj02_To_wgs84(const LngLatPoint& p){
    if (outOfChina(p.lng, p.lat)) return p;
    LngLatPoint wgs = p;
    for (int i = 0; i < 12; i++){
        LngLatPoint c = wgs84_to_gcj02(wgs);
        wgs.lng += (p.lng - c.lng);
        wgs.lat += (p.lat - c.lat);
    }
    return wgs;
}

MercatorPoint LngLat2Mercator(const LngLatPoint& p){
    double x = WGS_A * p.lng * PI / 180.0;
    double y = WGS_A * log(tan((90.0 + p.lat) * PI / 360.0));
    return MercatorPoint(x, y);
}

Tile getTile(int z, long x, long y){
    long n = 1L << z;
    double xMin = (double)x / n * 2 * RM - RM;
    double xMax = (double)(x+1) / n * 2 * RM - RM;
    double yTop = RM - (double)y / n * 2 * RM;
    double yBot = RM - (double)(y+1) / n * 2 * RM;
    return Tile{xMin, yBot, xMax, yTop};
}

static bool pointInPoly(const MercatorPoint& p, const std::vector<MercatorPoint>& path){
    if (path.size() < 3) return false;
    bool in = false;
    for (size_t i = 0, j = path.size()-1; i < path.size(); j = i++){
        const MercatorPoint& a = path[i];
        const MercatorPoint& b = path[j];
        if ((a.y > p.y) != (b.y > p.y)){
            double x = (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x;
            if (p.x < x) in = !in;
        }
    }
    return in;
}

bool isMapPolygonInTile(const Tile& t, const MapPolygon& poly){
    for (auto& mp : poly.path) if (mp.x < t.xMin || mp.x > t.xMax || mp.y < t.yMin || mp.y > t.yMax) return false;
    return !poly.path.empty();
}

bool isTileInMapPolygon(const Tile& t, const MapPolygon& poly){
    MercatorPoint corners[4] = {{t.xMin,t.yMin},{t.xMax,t.yMin},{t.xMax,t.yMax},{t.xMin,t.yMax}};
    for (auto& c : corners) if (pointInPoly(c, poly.path)) return true;
    return false;
}

} // namespace GeoUtils