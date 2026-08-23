# Geo Terrain Tool

A C++ pipeline that converts real-world elevation data into Unreal Engine-ready terrain heightmaps — built to explore the intersection of geospatial data processing, applied geodesy math, and game engine content generation.

**Input:** SRTM elevation data (via [OpenTopography](https://opentopography.org))
**Output:** A validated, 16-bit raw heightmap imported into Unreal Engine 5 as a real landscape

![Mount Rainier landscape rendered in Unreal Engine](docs/rainier_render.png)

## Why this project

This started as prep for a role involving C++ development on geospatial and 3D modeling data. Rather than just reviewing concepts, I built an end-to-end pipeline covering the full path from raw geographic data to rendered 3D terrain — including the coordinate geometry, the systems-level engineering, and the performance work that comes with processing real data at scale.

## Pipeline overview

```
ASCII Grid (.asc)  →  Parse  →  Geo-to-Cartesian Transform  →  16-bit Heightmap (.r16)  →  Unreal Landscape
```

1. **Data acquisition** — SRTM GL1 elevation data pulled via OpenTopography's API, converted from GeoTIFF to ASCII Grid format using GDAL.
2. **Parsing** (`ReadAsciiRasterGrid`) — reads the grid header and elevation values into a flat, cache-friendly array.
3. **Coordinate transform** (`TransformGridToCartesian`) — converts geographic coordinates (latitude/longitude, in degrees) into a local Cartesian space (meters), centered on the dataset's midpoint.
4. **Heightmap writer** (`WriteHeightMap`) — normalizes elevation values into Unreal's expected 16-bit unsigned raw format.
5. **Unreal import** — the `.r16` file is imported directly as a Landscape.

## The math: geographic-to-Cartesian conversion

Elevation data is stored in geographic coordinates (degrees of latitude/longitude), but Unreal needs a flat, linear coordinate space (meters). Converting between them isn't a straight unit conversion, because degrees of longitude represent different physical distances depending on latitude — lines of longitude converge toward the poles.

**Approach: local tangent plane approximation.** For an area small enough that Earth's curvature is negligible, the surface can be treated as locally flat. This holds well for areas up to a few tens of kilometers — well within range for this project's ~15–22km test area.

**Meters-per-degree.** This project uses the WGS84 ellipsoidal correction formulas — a Fourier-series approximation of the true elliptic-integral arc lengths — computed once per dataset from its center latitude:

```cpp
metersPerDegreeLat = 111132.92 − 559.82·cos(2φ) + 1.175·cos(4φ) − 0.0023·cos(6φ)
metersPerDegreeLon = 111412.84 − 93.5·cos(3φ)  + 0.118·cos(5φ)
```

(Terms beyond this contribute on the order of a tenth of a millimeter — well below the precision of the source elevation data, so they're intentionally omitted.)

## Validation

Correctness was checked three independent ways before trusting the pipeline:

1. **Known landmark check** — Mount Rainier's summit (real-world elevation ~4,392m) came out at **4,384m** in the processed data, landing within ~79 meters of the dataset's geometric center — consistent with SRTM's known vertical accuracy and confirming the header parsing, row-order handling, and coordinate transform were all correct together.
2. **Visual validation** — a debug grayscale heightmap render showed a clean, radially-structured peak with realistic ridge/valley topology, with no signs of the flipped or transposed data that a row-ordering bug would produce.
3. **In-engine validation** — the final `.r16` import into Unreal produced a recognizable, correctly-proportioned mountain landscape.

## Performance investigation

Rather than optimizing by intuition, each pipeline stage was instrumented with timing, then measured across two dataset scales (~1M cells and ~134M cells, a ~130x difference) to validate real scaling behavior.

|   Stage   | 1M cells | 134M cells | Scaling             |
|-----------|----------|------------|---------------------|
| Parse     |   22ms   |   2,268ms  | ~103x (near-linear) |
| Transform |   11ms   |   1,037ms  | ~94x (near-linear)  |
| Write     |   20ms   |   2,086ms  | ~104x (near-linear) |

**Key findings:**
- **Parsing was the actual bottleneck (not the math).** Initial profiling showed parsing consuming ~76% of total runtime, while the coordinate transform — the part with real trigonometry — was under 10%. Switching from `std::istream::operator>>` to `std::from_chars` (reading the file into memory once, then parsing from a raw buffer) cut parsing time by roughly **4x**. This is a good reminder of why profiling matters more than intuition: the "math-heavy" step wasn't the expensive one.
- **An optimization that didn't matter, and why.** A flat, cache-friendly array showed negligible improvement over a nested-vector layout at ~1M cells (~4MB) — because the dataset fits comfortably in CPU cache at that size. The optimization is correct in principle, but its benefit only shows up once data exceeds cache size, illustrating that "theoretically sound" and "measurably worth it" aren't always the same thing at a given scale.
- **System-time overhead comes from real, identifiable sources, not just "the OS."** At the 134M-cell scale, System time briefly ran ~2x higher than User time. Investigation traced this to two separate, legitimate causes: (1) ~1.45 million minor page faults from first-touch memory mapping across ~3.5GB of freshly allocated memory, and (2) measurably higher write time when overwriting an existing output file versus creating a new one, likely filesystem block-reallocation overhead. Neither was a bug — both are structural costs of the operation at this scale, and confirming that (rather than assuming a bug) was the point of the investigation.

## Known limitations / next steps
- Geographic-to-Cartesian conversion uses a flat local-tangent-plane approximation; not suitable for areas spanning hundreds of kilometers without a full ellipsoidal (ECEF) model.
- No automated test suite yet — correctness was validated via known-value checks and visual inspection rather than unit tests.
- Terrain currently uses Unreal's default landscape material; no slope/elevation-based texturing yet.

## Build

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make
./geo_terrain_tool
```

Requires a C++17 compiler and CMake 3.16+.
