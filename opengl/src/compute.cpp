#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/glad.h>

#include "compute.hpp"

#include "noise.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace terrain {
namespace {

constexpr GLuint kPermutationBinding = 1;
constexpr GLuint kFbmOutputBinding = 2;
constexpr GLuint kErosionInputBinding = 1;
constexpr GLuint kErosionOutputBinding = 2;
constexpr GLuint kWorkgroupSize = 8;

std::string readTextFile(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("Could not open compute shader: " + path.string());
  }
  std::ostringstream contents;
  contents << file.rdbuf();
  return contents.str();
}

GLuint compileShader(GLenum type, const std::string& source, const char* label) {
  const GLuint shader = glCreateShader(type);
  const char* sourceText = source.c_str();
  glShaderSource(shader, 1, &sourceText, nullptr);
  glCompileShader(shader);

  GLint success = GL_FALSE;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
  if (!success) {
    GLint logLength = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(static_cast<std::size_t>(logLength), '\0');
    glGetShaderInfoLog(shader, logLength, nullptr, log.data());
    glDeleteShader(shader);
    throw std::runtime_error(std::string("Failed to compile ") + label + ":\n" + log);
  }
  return shader;
}

GLuint createComputeProgram(const std::filesystem::path& path, const char* label) {
  const GLuint shader = compileShader(GL_COMPUTE_SHADER, readTextFile(path), label);
  const GLuint program = glCreateProgram();
  glAttachShader(program, shader);
  glLinkProgram(program);
  glDeleteShader(shader);

  GLint success = GL_FALSE;
  glGetProgramiv(program, GL_LINK_STATUS, &success);
  if (!success) {
    GLint logLength = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(static_cast<std::size_t>(logLength), '\0');
    glGetProgramInfoLog(program, logLength, nullptr, log.data());
    glDeleteProgram(program);
    throw std::runtime_error(std::string("Failed to link ") + label + ":\n" + log);
  }
  return program;
}

GLuint createStorageBuffer(GLsizeiptr size, const void* data = nullptr) {
  GLuint buffer = 0;
  glGenBuffers(1, &buffer);
  glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer);
  glBufferData(GL_SHADER_STORAGE_BUFFER, size, data, GL_DYNAMIC_COPY);
  glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
  return buffer;
}

void checkComputeLimits() {
  GLint maxWorkgroupCountX = 0;
  GLint maxWorkgroupCountY = 0;
  glGetIntegeri_v(GL_MAX_COMPUTE_WORK_GROUP_COUNT, 0, &maxWorkgroupCountX);
  glGetIntegeri_v(GL_MAX_COMPUTE_WORK_GROUP_COUNT, 1, &maxWorkgroupCountY);
  if (maxWorkgroupCountX < 1 || maxWorkgroupCountY < 1) {
    throw std::runtime_error("OpenGL compute workgroups are unavailable.");
  }
}

}

ComputeTerrainGenerator::ComputeTerrainGenerator(const std::filesystem::path& shaderDirectory) {
  checkComputeLimits();
  fbmProgram_ = createComputeProgram(shaderDirectory / "fbm.comp.glsl", "fBM compute shader");
  erosionProgram_ = createComputeProgram(shaderDirectory / "erosion.comp.glsl",
                                         "thermal erosion compute shader");

  fbmSideLocation_ = glGetUniformLocation(fbmProgram_, "vertexCountPerSide");
  fbmOctavesLocation_ = glGetUniformLocation(fbmProgram_, "octaves");
  fbmWorldSpacingLocation_ = glGetUniformLocation(fbmProgram_, "worldSpacing");
  fbmNoiseScaleLocation_ = glGetUniformLocation(fbmProgram_, "noiseScale");
  fbmHeightScaleLocation_ = glGetUniformLocation(fbmProgram_, "heightScale");
  erosionSideLocation_ = glGetUniformLocation(erosionProgram_, "vertexCountPerSide");
  erosionTalusLocation_ = glGetUniformLocation(erosionProgram_, "talus");
  erosionStrengthLocation_ = glGetUniformLocation(erosionProgram_, "strength");

  const HashTable hash = createHash(12345u);
  std::vector<std::uint32_t> permutation(hash.begin(), hash.end());
  glGenBuffers(1, &permutationBuffer_);
  glBindBuffer(GL_SHADER_STORAGE_BUFFER, permutationBuffer_);
  glBufferData(GL_SHADER_STORAGE_BUFFER,
               static_cast<GLsizeiptr>(permutation.size() * sizeof(std::uint32_t)),
               permutation.data(), GL_STATIC_DRAW);
  glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

ComputeTerrainGenerator::~ComputeTerrainGenerator() {
  if (permutationBuffer_ != 0) {
    glDeleteBuffers(1, &permutationBuffer_);
  }
  if (erosionProgram_ != 0) {
    glDeleteProgram(erosionProgram_);
  }
  if (fbmProgram_ != 0) {
    glDeleteProgram(fbmProgram_);
  }
}

GenerationResult ComputeTerrainGenerator::generate(const GenerationRequest& request) const {
  const auto generationStarted = std::chrono::steady_clock::now();
  const int side = request.gridSize + 1;
  const GLsizeiptr byteSize = static_cast<GLsizeiptr>(side) * side * sizeof(float);
  const GLuint workgroupCount = static_cast<GLuint>((side + kWorkgroupSize - 1) / kWorkgroupSize);
  GLuint heightBufferA = 0;
  GLuint heightBufferB = 0;

  try {
    heightBufferA = createStorageBuffer(byteSize);
    heightBufferB = createStorageBuffer(byteSize);

    const auto fbmStarted = std::chrono::steady_clock::now();
    glUseProgram(fbmProgram_);
    glUniform1ui(fbmSideLocation_, static_cast<GLuint>(side));
    glUniform1ui(fbmOctavesLocation_, static_cast<GLuint>(request.octaves));
    glUniform1f(fbmWorldSpacingLocation_, WORLD_SIZE / request.gridSize);
    glUniform1f(fbmNoiseScaleLocation_, 0.375f);
    glUniform1f(fbmHeightScaleLocation_, 3.2f);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kPermutationBinding, permutationBuffer_);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kFbmOutputBinding, heightBufferA);
    glDispatchCompute(workgroupCount, workgroupCount, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    glFinish();
    const double fbmMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - fbmStarted).count();

    const auto erosionStarted = std::chrono::steady_clock::now();
    glUseProgram(erosionProgram_);
    glUniform1ui(erosionSideLocation_, static_cast<GLuint>(side));
    glUniform1f(erosionTalusLocation_, THERMAL_EROSION_TALUS_SLOPE * (WORLD_SIZE / request.gridSize));
    glUniform1f(erosionStrengthLocation_, THERMAL_EROSION_STRENGTH);

    GLuint currentBuffer = heightBufferA;
    GLuint nextBuffer = heightBufferB;
    for (int iteration = 0; iteration < request.erosionIterations; ++iteration) {
      glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kErosionInputBinding, currentBuffer);
      glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kErosionOutputBinding, nextBuffer);
      glDispatchCompute(workgroupCount, workgroupCount, 1);
      glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
      std::swap(currentBuffer, nextBuffer);
    }

    std::vector<float> heightMap(static_cast<std::size_t>(side) * side);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, currentBuffer);
    glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, byteSize, heightMap.data());
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    glFinish();
    const double erosionMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - erosionStarted).count();

    GenerationResult result = finishTerrainGeneration(heightMap, request.gridSize, fbmMs, erosionMs);
    result.timings.generationMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - generationStarted).count();
    glUseProgram(0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kPermutationBinding, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kFbmOutputBinding, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kErosionInputBinding, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kErosionOutputBinding, 0);
    glDeleteBuffers(1, &heightBufferA);
    glDeleteBuffers(1, &heightBufferB);
    return result;
  } catch (...) {
    if (heightBufferA != 0) {
      glDeleteBuffers(1, &heightBufferA);
    }
    if (heightBufferB != 0) {
      glDeleteBuffers(1, &heightBufferB);
    }
    throw;
  }
}

}
