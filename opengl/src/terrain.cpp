#include "terrain.hpp"

#include "erosion.hpp"
#include "noise.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace terrain {
namespace {

using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point start) {
  return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

struct Vec3 {
  double x;
  double y;
  double z;
};

Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y,
          a.z * b.x - a.x * b.z,
          a.x * b.y - a.y * b.x};
}

Vec3 normalize(Vec3 value) {
  const double length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
  if (length == 0.0) {
    return {0.0, 1.0, 0.0};
  }
  return {value.x / length, value.y / length, value.z / length};
}

float sampleHeight(const std::vector<float>& heightMap, int side, int x, int z) {
  const int clampedX = std::max(0, std::min(side - 1, x));
  const int clampedZ = std::max(0, std::min(side - 1, z));
  return heightMap[static_cast<std::size_t>(clampedZ * side + clampedX)];
}

Vec3 calculateNormal(const std::vector<float>& heightMap, int side, int x, int z, double spacing) {
  const double left = sampleHeight(heightMap, side, x - 1, z);
  const double right = sampleHeight(heightMap, side, x + 1, z);
  const double down = sampleHeight(heightMap, side, x, z - 1);
  const double up = sampleHeight(heightMap, side, x, z + 1);
  const Vec3 tangentX{spacing * 2.0, right - left, 0.0};
  const Vec3 tangentZ{0.0, up - down, spacing * 2.0};
  return normalize(cross(tangentZ, tangentX));
}

std::vector<float> generateHeightMap(int side, int gridSize, int octaves) {
  const auto hash = createHash(12345u);
  std::vector<float> heights(static_cast<std::size_t>(side * side));
  constexpr double noiseScale = 0.375;
  constexpr double heightScale = 3.2;
  const double worldSpacing = static_cast<double>(WORLD_SIZE) / gridSize;

  for (int z = 0; z < side; ++z) {
    for (int x = 0; x < side; ++x) {
      const double nx = x * worldSpacing * noiseScale;
      const double nz = z * worldSpacing * noiseScale;
      const double noise = fbm2(nx, nz, hash, octaves);
      heights[static_cast<std::size_t>(z * side + x)] = static_cast<float>(noise * heightScale);
    }
  }
  return heights;
}

Mesh buildMesh(const std::vector<float>& heightMap, int gridSize) {
  const int side = gridSize + 1;
  const double spacing = static_cast<double>(WORLD_SIZE) / gridSize;
  const double halfWorldSize = static_cast<double>(WORLD_SIZE) / 2.0;
  Mesh mesh;
  mesh.vertices.resize(static_cast<std::size_t>(side * side));
  mesh.indices.resize(static_cast<std::size_t>(gridSize * gridSize * 6));

  for (int z = 0; z < side; ++z) {
    for (int x = 0; x < side; ++x) {
      const std::size_t vertexIndex = static_cast<std::size_t>(z * side + x);
      const float height = heightMap[vertexIndex];
      const Vec3 normal = calculateNormal(heightMap, side, x, z, spacing);
      Vertex& vertex = mesh.vertices[vertexIndex];
      vertex.position[0] = static_cast<float>(x * spacing - halfWorldSize);
      vertex.position[1] = height;
      vertex.position[2] = static_cast<float>(z * spacing - halfWorldSize);
      vertex.normal[0] = static_cast<float>(normal.x);
      vertex.normal[1] = static_cast<float>(normal.y);
      vertex.normal[2] = static_cast<float>(normal.z);
      vertex.height = height;
    }
  }

  std::size_t indexOffset = 0;
  for (int z = 0; z < gridSize; ++z) {
    for (int x = 0; x < gridSize; ++x) {
      const std::uint32_t topLeft = static_cast<std::uint32_t>(z * side + x);
      const std::uint32_t topRight = topLeft + 1;
      const std::uint32_t bottomLeft = static_cast<std::uint32_t>((z + 1) * side + x);
      const std::uint32_t bottomRight = bottomLeft + 1;
      mesh.indices[indexOffset++] = topLeft;
      mesh.indices[indexOffset++] = bottomLeft;
      mesh.indices[indexOffset++] = topRight;
      mesh.indices[indexOffset++] = topRight;
      mesh.indices[indexOffset++] = bottomLeft;
      mesh.indices[indexOffset++] = bottomRight;
    }
  }
  return mesh;
}

}

GenerationResult finishTerrainGeneration(const std::vector<float>& heightMap,
                                         int gridSize,
                                         double fbmMs,
                                         double erosionMs) {
  const auto meshStarted = Clock::now();
  Mesh mesh = buildMesh(heightMap, gridSize);
  const double meshMs = millisecondsSince(meshStarted);
  return {std::move(mesh), {fbmMs, erosionMs, meshMs, fbmMs + erosionMs + meshMs,
                            fbmMs + erosionMs + meshMs}};
}

GenerationResult generateTerrain(const GenerationRequest& request) {
  const auto generationStarted = Clock::now();
  const int side = request.gridSize + 1;

  const auto fbmStarted = Clock::now();
  const std::vector<float> heightMap = generateHeightMap(side, request.gridSize, request.octaves);
  const double fbmMs = millisecondsSince(fbmStarted);

  const double talus = THERMAL_EROSION_TALUS_SLOPE * (static_cast<double>(WORLD_SIZE) / request.gridSize);
  const auto erosionStarted = Clock::now();
  const std::vector<float> erodedHeightMap = applyThermalErosion(
      heightMap, side, request.erosionIterations, talus, THERMAL_EROSION_STRENGTH);
  const double erosionMs = millisecondsSince(erosionStarted);

  GenerationResult result = finishTerrainGeneration(
      erodedHeightMap, request.gridSize, fbmMs, erosionMs);
  result.timings.generationMs = millisecondsSince(generationStarted);
  return result;
}

}
