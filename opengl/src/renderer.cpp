#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/glad.h>

#include "renderer.hpp"

#include <fstream>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>

namespace terrain {
namespace {

std::string readTextFile(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("Could not open shader: " + path.string());
  }
  std::ostringstream contents;
  contents << file.rdbuf();
  return contents.str();
}

unsigned int compileShader(unsigned int type, const std::string& source, const char* label) {
  const unsigned int shader = glCreateShader(type);
  const char* sourceText = source.c_str();
  glShaderSource(shader, 1, &sourceText, nullptr);
  glCompileShader(shader);

  int success = GL_FALSE;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
  if (!success) {
    int logLength = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(static_cast<std::size_t>(logLength), '\0');
    glGetShaderInfoLog(shader, logLength, nullptr, log.data());
    glDeleteShader(shader);
    throw std::runtime_error(std::string("Failed to compile ") + label + ":\n" + log);
  }
  return shader;
}

unsigned int createProgram(const std::filesystem::path& shaderDirectory) {
  const std::string vertexSource = readTextFile(shaderDirectory / "terrain.vert.glsl");
  const std::string fragmentSource = readTextFile(shaderDirectory / "terrain.frag.glsl");
  const unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource, "vertex shader");
  const unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource, "fragment shader");
  const unsigned int program = glCreateProgram();
  glAttachShader(program, vertexShader);
  glAttachShader(program, fragmentShader);
  glLinkProgram(program);
  glDeleteShader(vertexShader);
  glDeleteShader(fragmentShader);

  int success = GL_FALSE;
  glGetProgramiv(program, GL_LINK_STATUS, &success);
  if (!success) {
    int logLength = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(static_cast<std::size_t>(logLength), '\0');
    glGetProgramInfoLog(program, logLength, nullptr, log.data());
    glDeleteProgram(program);
    throw std::runtime_error("Failed to link terrain shader program:\n" + log);
  }
  return program;
}

}

TerrainRenderer::TerrainRenderer(const std::filesystem::path& shaderDirectory)
    : program_(createProgram(shaderDirectory)) {
  viewProjectionLocation_ = glGetUniformLocation(program_, "viewProjection");
  glGenVertexArrays(1, &vertexArray_);
  glGenBuffers(1, &vertexBuffer_);
  glGenBuffers(1, &indexBuffer_);

  glBindVertexArray(vertexArray_);
  glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                        reinterpret_cast<const void*>(offsetof(Vertex, position)));
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                        reinterpret_cast<const void*>(offsetof(Vertex, normal)));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                        reinterpret_cast<const void*>(offsetof(Vertex, height)));
  glEnableVertexAttribArray(2);
  glBindVertexArray(0);
}

TerrainRenderer::~TerrainRenderer() {
  if (indexBuffer_ != 0) {
    glDeleteBuffers(1, &indexBuffer_);
  }
  if (vertexBuffer_ != 0) {
    glDeleteBuffers(1, &vertexBuffer_);
  }
  if (vertexArray_ != 0) {
    glDeleteVertexArrays(1, &vertexArray_);
  }
  if (program_ != 0) {
    glDeleteProgram(program_);
  }
}

void TerrainRenderer::setMesh(const Mesh& mesh) {
  glBindVertexArray(vertexArray_);
  glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(Vertex)),
               mesh.vertices.data(), GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(std::uint32_t)),
               mesh.indices.data(), GL_STATIC_DRAW);
  glBindVertexArray(0);
  indexCount_ = static_cast<int>(mesh.indices.size());
}

void TerrainRenderer::render(const Mat4& viewProjection, int framebufferWidth,
                             int framebufferHeight) const {
  glViewport(0, 0, framebufferWidth, framebufferHeight);
  glClearColor(0.53f, 0.67f, 0.82f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glUseProgram(program_);
  glUniformMatrix4fv(viewProjectionLocation_, 1, GL_FALSE, viewProjection.data());
  glBindVertexArray(vertexArray_);
  glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);
}

}
