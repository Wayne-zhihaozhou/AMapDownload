#include <cmath>
#include <vector>
#include "geo.hpp"

const double pi = 3.14159265358979;
const double rm = 20037508.342789244;
const double wgs_a = 6378137.0;
const double wgs_ee = 0.00669437999014;

lng_lat_point::lng_lat_point() : lng(0.0), lat(0.0) {}
lng_lat_point::lng_lat_point(double lng, double lat) : lng(lng), lat(lat) {}

mercator_point::mercator_point() : x(0.0), y(0.0) {}
mercator_point::mercator_point(double x, double y) : x(x), y(y) {}

namespace geo_utils {

static bool out_of_china(double lng, double lat){ return !(lng>72.009 && lng<137.8365 && lat>0.8293 && lat<55.8154); }

static lng_lat_point wgs84_to_gcj02(const lng_lat_point& p){
    if (out_of_china(p.lng, p.lat)) return p;
    double lng = p.lng, lat = p.lat;
    double d_lat = sin(3.0*pi*lng/180.0)*cos(3.0*pi*lat/180.0)+0.3*cos(3.0*pi*lng/180.0)-0.1*sin(3.0*pi*lat/180.0)+0.2*cos(10.0*pi*lng/180.0)+0.2*cos(3.0*pi*lat/180.0)+1.5*(cos(20.0*pi*lng/180.0)-0.4*sin(10.0*pi*lng/180.0))/pi;
    double d_lng = cos(3.0*pi*lng/180.0)*sin(3.0*pi*lat/180.0)+0.3*sin(3.0*pi*lng/180.0)+0.2*cos(4.0*pi*lng/180.0)-0.15*sin(pi*lat/180.0*3.0)+0.25*cos(pi*(lng+lat)/180.0)+0.10*pi/180.0;
    double dd_a = 0.00669437999014, a = wgs_a;
    double m = sqrt(a/(1-dd_a*sin(lat*pi/180.0)*sin(lat*pi/180.0)));
    double n = a/sqrt(1-dd_a*sin(lat*pi/180.0)*sin(lat*pi/180.0));
    double t = tan(lat*pi/180.0);
    double dt = (d_lat - 3.0e-4)*(pi/180.0)/(a*(1-dd_a)/(1-dd_a*t*t)+n);
    double dl = (d_lng - 3.0e-4)/(cos(lat*pi/180.0)*(n/a));
    return lng_lat_point(lng+dl, lat+dt);
}

lng_lat_point gcj02_to_wgs84(const lng_lat_point& p){
    if (out_of_china(p.lng, p.lat)) return p;
    lng_lat_point wgs = p;
    for (int i = 0; i < 12; i++){
        lng_lat_point c = wgs84_to_gcj02(wgs);
        wgs.lng += (p.lng - c.lng);
        wgs.lat += (p.lat - c.lat);
    }
    return wgs;
}

mercator_point lng_lat2_mercator(const lng_lat_point& p){
    double x = wgs_a * p.lng * pi / 180.0;
    double y = wgs_a * log(tan((90.0 + p.lat) * pi / 360.0));
    return mercator_point(x, y);
}

tile get_tile(int z, long x, long y){
    long n = 1L << z;
    double x_min = (double)x / n * 2 * rm - rm;
    double x_max = (double)(x+1) / n * 2 * rm - rm;
    double y_top = rm - (double)y / n * 2 * rm;
    double y_bot = rm - (double)(y+1) / n * 2 * rm;
    return tile{x_min, y_bot, x_max, y_top};
}

static bool point_in_poly(const mercator_point& p, const std::vector<mercator_point>& path){
    if (path.size() < 3) return false;
    bool in = false;
    for (size_t i = 0, j = path.size()-1; i < path.size(); j = i++){
        const mercator_point& a = path[i];
        const mercator_point& b = path[j];
        if ((a.y > p.y) != (b.y > p.y)){
            double x = (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x;
            if (p.x < x) in = !in;
        }
    }
    return in;
}

bool is_map_polygon_in_tile(const tile& t, const map_polygon& poly){
    for (auto& mp : poly.path) if (mp.x < t.x_min || mp.x > t.x_max || mp.y < t.y_min || mp.y > t.y_max) return false;
    return !poly.path.empty();
}

bool is_tile_in_map_polygon(const tile& t, const map_polygon& poly){
    mercator_point corners[4] = {{t.x_min,t.y_min},{t.x_max,t.y_min},{t.x_max,t.y_max},{t.x_min,t.y_max}};
    for (auto& c : corners) if (point_in_poly(c, poly.path)) return true;
    return false;
}

}