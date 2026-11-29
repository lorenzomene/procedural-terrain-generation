#pragma once

#include <cstdint>
#include <vector>

namespace terrain {

constexpr float WORLD_SIZE = 20.0f;
constexpr float THERMAL_EROSION_TALUS_SLOPE = 0.45f;
constexpr float THERMAL_EROSION_STRENGTH = 0.15f;

struct GenerationRequest {
  int gridSize = 100;
  int octaves = 5;
  int erosionIterations = 5;
};

enum class GenerationBackend {
  Sequential,
  Compute
};

struct Vertex {
  float position[3];
  float normal[3];
  float height;
};

static_assert(sizeof(Vertex) == sizeof(float) * 7, "Vertex must be tightly packed");

struct Mesh {
  std::vector<Vertex> vertices;
  std::vector<std::uint32_t> indices;
};

struct Timings {
  double fbmMs = 0.0;
  double erosionMs = 0.0;
  double meshMs = 0.0;
  double calculationsMs = 0.0;
  double generationMs = 0.0;
};

struct GenerationResult {
  Mesh mesh;
  Timings timings;
};

GenerationResult generateTerrain(const GenerationRequest& request);
GenerationResult finishTerrainGeneration(const std::vector<float>& heightMap,
                                         int gridSize,
                                         double fbmMs,
                                         double erosionMs);

}
