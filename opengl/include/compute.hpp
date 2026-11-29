#pragma once

#include "terrain.hpp"

#include <filesystem>

namespace terrain {

class ComputeTerrainGenerator {
public:
  explicit ComputeTerrainGenerator(const std::filesystem::path& shaderDirectory);
  ~ComputeTerrainGenerator();

  ComputeTerrainGenerator(const ComputeTerrainGenerator&) = delete;
  ComputeTerrainGenerator& operator=(const ComputeTerrainGenerator&) = delete;

  GenerationResult generate(const GenerationRequest& request) const;

private:
  unsigned int fbmProgram_ = 0;
  unsigned int erosionProgram_ = 0;
  int fbmOctavesLocation_ = -1;
  int fbmSideLocation_ = -1;
  int fbmWorldSpacingLocation_ = -1;
  int fbmNoiseScaleLocation_ = -1;
  int fbmHeightScaleLocation_ = -1;
  int erosionSideLocation_ = -1;
  int erosionTalusLocation_ = -1;
  int erosionStrengthLocation_ = -1;
  unsigned int permutationBuffer_ = 0;
};

}
