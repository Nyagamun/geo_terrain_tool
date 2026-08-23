#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <math.h>

namespace ASCIIGridReader{
    constexpr double METERS_PER_DEGREE_LATITUDE = 111320.0; //rough approximation conversion
    constexpr double DEG_TO_RAD = M_PI / 180.0;
    struct GridHeader{
        int32_t ncols    = 0;
        int32_t nrows    = 0;
        int32_t nodata   = -9999;
        double xllcorner = 0.0;
        double yllcorner = 0.0;
        double cellsize  = 0.0;    
    };

    struct point{
        double x, y, z;
    };

    struct ElevationGrid{
        GridHeader header;
        std::vector<float>data;
    };

    struct TransformParams {
        double originLat;
        double originLon;
        double metersPerDegreeLat;
        double metersPerDegreeLon;
    };
    
    ElevationGrid ReadAsciiRasterGrid(const std::string& filePath);
    std::vector<point> TransformGridToCartesian(const ElevationGrid& grid, TransformParams& params);
    void WriteHeightMap(const ElevationGrid& grid, const std::string& path);
}