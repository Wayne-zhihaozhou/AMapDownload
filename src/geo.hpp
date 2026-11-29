#pragma once
#include <vector>
struct LngLatPoint { double lng, lat; LngLatPoint(); LngLatPoint(double lng, double lat); };
struct MercatorPoint { double x, y; MercatorPoint(); MercatorPoint(double x, double y); };
struct Tile { double xMin, yMin, xMax, yMax; };
struct MapPolygon { std::vector<MercatorPoint> path; };
namespace GeoUtils { LngLatPoint gcj02_To_wgs84(const LngLatPoint& p); MercatorPoint LngLat2Mercator(const LngLatPoint& p); Tile getTile(int z, long x, long y); bool isTileInMapPolygon(const Tile& t, const MapPolygon& poly); bool isMapPolygonInTile(const Tile& t, const MapPolygon& poly); }