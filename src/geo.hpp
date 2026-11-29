#pragma once
#include <vector>
struct lng_lat_point { double lng, lat; lng_lat_point(); lng_lat_point(double lng, double lat); };
struct mercator_point { double x, y; mercator_point(); mercator_point(double x, double y); };
struct tile { double x_min, y_min, x_max, y_max; };
struct map_polygon { std::vector<mercator_point> path; };
namespace geo_utils { lng_lat_point gcj02_to_wgs84(const lng_lat_point& p); mercator_point lng_lat2_mercator(const lng_lat_point& p); tile get_tile(int z, long x, long y); bool is_tile_in_map_polygon(const tile& t, const map_polygon& poly); bool is_map_polygon_in_tile(const tile& t, const map_polygon& poly); }