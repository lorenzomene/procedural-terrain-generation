#pragma once

#include "math.hpp"
#include "terrain.hpp"

#include <filesystem>

namespace terrain {

class TerrainRenderer {
public:
  explicit TerrainRenderer(const std::filesystem::path& shaderDirectory);
  ~TerrainRenderer();

  TerrainRenderer(const TerrainRenderer&) = delete;
  TerrainRenderer& operator=(const TerrainRenderer&) = delete;

  void setMesh(const Mesh& mesh);
  void render(const Mat4& viewProjection, int framebufferWidth, int framebufferHeight) const;

private:
  unsigned int program_ = 0;
  unsigned int vertexArray_ = 0;
  unsigned int vertexBuffer_ = 0;
  unsigned int indexBuffer_ = 0;
  int indexCount_ = 0;
  int viewProjectionLocation_ = -1;
};

}
