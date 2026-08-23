#include "grid_reader.hpp"
#include <fstream>
#include <sstream>
#include <ostream>
#include <stdexcept>
#include <iostream>
#include <charconv>
#include <sstream>

using namespace ASCIIGridReader;
static GridHeader ReadAsciiRasterHeader(std::ifstream& file){
    GridHeader header;
    std::string key;

    for (int i = 0; i < 6; ++i) {
        file >> key;
        if (key == "ncols")        file >> header.ncols;
        else if (key == "nrows")   file >> header.nrows;
        else if (key == "xllcorner") file >> header.xllcorner;
        else if (key == "yllcorner") file >> header.yllcorner;
        else if (key == "cellsize")  file >> header.cellsize;
        else if (key == "NODATA_value") file >> header.nodata;
        else throw std::runtime_error("Unexpected header key: " + key);
    }
    return header;
}


ElevationGrid ASCIIGridReader::ReadAsciiRasterGrid(const std::string& filePath)
{
    std::ifstream file(filePath);
    if(!file.is_open()){
        throw std::runtime_error("Could not open file " + filePath);
    }

    ElevationGrid grid;
    grid.header = ReadAsciiRasterHeader(file);

    grid.data.resize(grid.header.nrows * grid.header.ncols);
    
    int nodataCount = 0;

    //rest of the file are numbers and spaces so we can read the whole file into memory and then process.
    //cuts down a lot of the overhead from reading individual numbers or lines
    std::stringstream buffer;
    buffer << file.rdbuf(); // read the whole remaining file into memory at once
    std::string content = buffer.str();

    const char* ptr = content.data();
    const char* end = ptr + content.size();

    for (int row = 0; row < grid.header.nrows; ++row) {
        int32_t rowOffset = row * grid.header.ncols;
        for (int col = 0; col < grid.header.ncols; ++col) {
            while (ptr < end && std::isspace(*ptr)) ++ptr; // skip whitespace
            float value;
            auto result = std::from_chars(ptr, end, value);//convert char to value
            
            if (static_cast<int32_t>(value) == grid.header.nodata) {
                ++nodataCount;
                //clamp to 0.0 for now if we don't have data
                value = 0.0f;
            }
            ptr = result.ptr;//last unconverted char
            grid.data[rowOffset + col] = value;
        }
    }

    //verification of 0 nodata cells, ok to not handle in this case, but we've clamped just in case
    std::cout << "\nNODATA cells: " << nodataCount << " / " << (grid.header.nrows * grid.header.ncols);
    return grid;
}

// WGS84 ellipsoidal correction for meters-per-degree-latitude/longitude Micro-Constants
constexpr double AVG_LAT_LENGTH = 111132.92; //average latitude
constexpr double LON_AT_EQUATOR = 111412.84; //exact longitude at the equator
constexpr double LAT_CORRECTOR0 = 559.82;
constexpr double LON_CORRECTOR0 = 93.5;
constexpr double LAT_CORRECTOR1 = 1.175;
constexpr double LON_CORRECTOR1 = 0.118;
constexpr double LAT_CORRECTOR2 = 0.0023;
// constexpr double LON_CORRECTOR2 = 0.0001; //such a small change, not needed in calculations

//WGS84 ellipsoidal correction for meters-per-degree-latitude
//close approximations for meters per lat degree at this latitude
static double CalculateMetersPerDegreeLat(double latDegrees){
    double phi = latDegrees * DEG_TO_RAD;
    return AVG_LAT_LENGTH
    - LAT_CORRECTOR0 * std::cos(2.0 * phi)
    + LAT_CORRECTOR1 * std::cos(4.0 * phi)
    - LAT_CORRECTOR2 * std::cos(6.0 * phi);
}
// WGS84 ellipsoidal correction for meters-per-degree-longitude
static double CalculateMetersPerDegreeLon(double latDegrees){
    double phi = latDegrees * DEG_TO_RAD;
    return LON_AT_EQUATOR
    - LON_CORRECTOR0 * std::cos(3.0 * phi)
    + LON_CORRECTOR1 * std::cos(5.0 * phi);
}

TransformParams MakeTransformParams(double originLat, double originLon) {
    return TransformParams{
        originLat,
        originLon,
        CalculateMetersPerDegreeLat(originLat),
        CalculateMetersPerDegreeLon(originLat)
    };
}

point GeoToLocalCartesian(double lat, double lon, double elevation,
                           const TransformParams& params)
{
    double x = (lon - params.originLon) * params.metersPerDegreeLon;
    double y = (lat - params.originLat) * params.metersPerDegreeLat;
    double z = elevation;
    return point{x, y, z};
}

std::vector<point> ASCIIGridReader::TransformGridToCartesian(const ElevationGrid& grid, TransformParams& params){
    double centerLat = grid.header.yllcorner + ((grid.header.nrows - 1) * grid.header.cellsize) / 2.0;
    double centerLon = grid.header.xllcorner + ((grid.header.ncols - 1) * grid.header.cellsize) / 2.0;
    params = MakeTransformParams(centerLat, centerLon);
    std::vector<point> cartesianPoints(grid.data.size());

    //clamp to unreal max resolution
    for(int32_t row = 0; row < grid.header.nrows; row++){
        double latitude = grid.header.yllcorner + (grid.header.nrows - 1 - row) * grid.header.cellsize;
        int32_t rowOffset = row* grid.header.ncols;
        for(int32_t col = 0; col < grid.header.ncols; col++){
            double longitude = grid.header.xllcorner + col * grid.header.cellsize;
            float elevation = grid.data[rowOffset + col];

            cartesianPoints[rowOffset + col] = GeoToLocalCartesian(latitude, longitude, elevation, params);
        }
    }
    return cartesianPoints;
}

void ASCIIGridReader::WriteHeightMap(const ElevationGrid& grid, const std::string& path)
{
    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) {
        throw std::runtime_error("Could not open output file: " + path);
    }

    float minE = grid.data[0];
    float maxE = grid.data[0];
    for(float v : grid.data)
    {
        minE = std::min(minE, v);
        maxE = std::max(maxE, v);
    }
    float range = maxE - minE;
    for(float v : grid.data)
    {
        float norm = (v - minE) / range;
        uint16_t normHeight = static_cast<uint16_t>(norm * 65535.0f);
        out.write(reinterpret_cast<const char*>(&normHeight), sizeof(normHeight));
    }
}