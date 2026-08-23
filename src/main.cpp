#include <format>
#include <iostream>
#include <fstream>
#include <chrono>
#include "grid_reader.hpp"


//function that checks max elevation (and where that falls in our Cartesian grid with 0,0 as center)
//we can easily check if this max elevation is close to real elevation, and if the peak is near 0,0
void SanityCheckElevation(const ASCIIGridReader::ElevationGrid& grid, const std::vector<ASCIIGridReader::point>& cartesianGrid){

    // Find max elevation and its location — should be near the summit, near (0,0)
    float maxElev = 0;
    int maxRow = 0, maxCol = 0;
    for (int32_t r = 0; r < grid.header.nrows; ++r) {
        for (int32_t c = 0; c < grid.header.ncols; ++c) {
            float elevation = grid.data[r * grid.header.ncols + c];
            if (elevation > maxElev) {
                maxElev = elevation;
                maxRow = r; maxCol = c;
            }
        }
    }

    ASCIIGridReader::point pt = cartesianGrid[maxRow * grid.header.ncols + maxCol];
    std::cout << "\nMax elevation: " << maxElev << "m at cartesian ("
            << pt.x << ", "
            << pt.y << ")\n";
}

//write PGM greyscale file with the heightmap. Good for quick validation before import to unreal
void WriteDebugPGM(const ASCIIGridReader::ElevationGrid& grid, const std::string& path) {
    std::ofstream out(path, std::ios::binary);
    out << "P5\n" << grid.header.ncols << " " << grid.header.nrows << "\n255\n";

    float minE = grid.data[0], maxE = grid.data[0];
    for (float v : grid.data) {
        minE = std::min(minE, v);
        maxE = std::max(maxE, v);
    }

    for (float v : grid.data) {
        unsigned char pixel = static_cast<unsigned char>(255 * (v - minE) / (maxE - minE));
        out.put(pixel);
    }
}

int main(){
    using Clock = std::chrono::high_resolution_clock;
    auto t0 = Clock::now();
    ASCIIGridReader::ElevationGrid grid = ASCIIGridReader::ReadAsciiRasterGrid("./elevationSmall.asc");
    auto t1 = Clock::now();

    ASCIIGridReader::TransformParams params;
    auto cartGrid = ASCIIGridReader::TransformGridToCartesian(grid, params);
    auto t2 = Clock::now();

#define SKIP_METRICS
#ifndef SKIP_METRICS
    std::cout << '\n' << std::format("Header Info: Cols={}, Rows={}, nodata={}, xllcorner={}, yllcorner={}, cellsize={}", grid.header.ncols, grid.header.nrows, grid.header.nodata, grid.header.xllcorner, grid.header.yllcorner, grid.header.cellsize);
    SanityCheckElevation(grid, cartGrid);
    WriteDebugPGM(grid, "../output/greyscalemapPeak.pgm");
    double widthDegrees  = grid.header.ncols * grid.header.cellsize;
    double heightDegrees = grid.header.nrows * grid.header.cellsize;
    
    double widthMeters = widthDegrees * params.metersPerDegreeLon;
    double heightMeters = heightDegrees * params.metersPerDegreeLat;
    std::cout << '\n' << std::format("Height:{}, Width:{}, Area:{}", heightMeters, widthMeters, heightMeters*widthMeters);
    
#endif

    ASCIIGridReader::WriteHeightMap(grid, "../output/MtRainerPeak.r16");
    auto t3 = Clock::now();

    auto ms = [](auto start, auto end) {
        return std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.0;
    };

    std::cout << "\nParse:     " << ms(t0, t1) << " ms\n";
    std::cout << "Transform: " << ms(t1, t2) << " ms\n";
    std::cout << "Write:     " << ms(t2, t3) << " ms\n";
    std::cout << "Total:     " << ms(t0, t3) << " ms\n";
    return 0;
}