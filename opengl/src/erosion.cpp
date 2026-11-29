#include "erosion.hpp"

#include <algorithm>
#include <cmath>

namespace terrain {

std::vector<float> applyThermalErosion(const std::vector<float>& heightMap,
                                       int vertexCountPerSide,
                                       int iterations,
                                       double talus,
                                       double strength) {
  std::vector<float> current = heightMap;
  std::vector<float> next(heightMap.size());

  for (int iteration = 0; iteration < iterations; ++iteration) {
    for (int z = 0; z < vertexCountPerSide; ++z) {
      for (int x = 0; x < vertexCountPerSide; ++x) {
        const int index = z * vertexCountPerSide + x;
        const double currentHeight = current[static_cast<std::size_t>(index)];
        double change = 0.0;

        for (int offsetZ = -1; offsetZ <= 1; ++offsetZ) {
          for (int offsetX = -1; offsetX <= 1; ++offsetX) {
            if (offsetX == 0 && offsetZ == 0) {
              continue;
            }

            const int neighborX = x + offsetX;
            const int neighborZ = z + offsetZ;
            if (neighborX < 0 || neighborX >= vertexCountPerSide ||
                neighborZ < 0 || neighborZ >= vertexCountPerSide) {
              continue;
            }

            const int neighborIndex = neighborZ * vertexCountPerSide + neighborX;
            const double difference = current[static_cast<std::size_t>(neighborIndex)] - currentHeight;
            if (std::abs(difference) > talus) {
              const double transfer = (std::abs(difference) - talus) * strength;
              change += difference > 0.0 ? transfer : -transfer;
            }
          }
        }

        next[static_cast<std::size_t>(index)] = static_cast<float>(currentHeight + change);
      }
    }
    std::swap(current, next);
  }

  return current;
}

}
