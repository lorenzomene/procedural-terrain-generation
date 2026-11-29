#pragma once

#include <vector>

namespace terrain {

std::vector<float> applyThermalErosion(const std::vector<float>& heightMap,
                                       int vertexCountPerSide,
                                       int iterations,
                                       double talus = 0.12,
                                       double strength = 0.1);

}
