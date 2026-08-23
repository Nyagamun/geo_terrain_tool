cmake_minimum_required(VERSION 3.16)

project(GeoTerrainTool VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(geo_terrain_tool
    src/main.cpp
    src/grid_reader.cpp
    src/coordinate_transform.cpp
    src/heightmap_writer.cpp
)

target_include_directories(geo_terrain_tool PRIVATE include)
