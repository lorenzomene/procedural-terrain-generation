#ifndef NOMINMAX
#define NOMINMAX
#endif
#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <glad/glad.h>

#include "camera.hpp"
#include "compute.hpp"
#include "math.hpp"
#include "renderer.hpp"
#include "terrain.hpp"
#include "ui.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

struct Options {
  terrain::GenerationRequest request;
  bool headless = false;
  bool headlessCompute = false;
};

int parseInteger(const char* value, const char* name) {
  char* end = nullptr;
  const long parsed = std::strtol(value, &end, 10);
  if (end == value || *end != '\0') {
    throw std::runtime_error(std::string("Invalid value for ") + name + ": " + value);
  }
  return static_cast<int>(parsed);
}

Options parseOptions(int argc, char** argv) {
  Options options;
  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    if (argument == "--headless") {
      options.headless = true;
    } else if (argument == "--headless-compute") {
      options.headlessCompute = true;
    } else if (argument == "--grid-size" && i + 1 < argc) {
      options.request.gridSize = parseInteger(argv[++i], "--grid-size");
    } else if (argument == "--octaves" && i + 1 < argc) {
      options.request.octaves = parseInteger(argv[++i], "--octaves");
    } else if (argument == "--erosion-iterations" && i + 1 < argc) {
      options.request.erosionIterations = parseInteger(argv[++i], "--erosion-iterations");
    } else {
      throw std::runtime_error(
          "Usage: terrain_opengl [--grid-size N] [--octaves N] "
          "[--erosion-iterations N] [--headless | --headless-compute]");
    }
  }

  if (options.request.gridSize < 2 || options.request.gridSize > 2048) {
    throw std::runtime_error("--grid-size must be between 2 and 2048.");
  }
  if (options.request.octaves < 2 || options.request.octaves > 8) {
    throw std::runtime_error("--octaves must be between 2 and 8.");
  }
  if (options.request.erosionIterations < 0 || options.request.erosionIterations > 100) {
    throw std::runtime_error("--erosion-iterations must be between 0 and 100.");
  }
  return options;
}

std::string formatMilliseconds(double milliseconds) {
  std::ostringstream output;
  output << std::fixed << std::setprecision(milliseconds < 1000.0 ? 2 : 1);
  if (milliseconds < 1000.0) {
    output << milliseconds << " ms";
  } else {
    output << milliseconds / 1000.0 << " s";
  }
  return output.str();
}

void printTimings(const terrain::GenerationResult& result, const Options& options) {
  const terrain::Timings& timings = result.timings;
  std::cout << "Generated " << options.request.gridSize << "x"
            << options.request.gridSize << " cells, " << options.request.octaves
            << " octaves, " << options.request.erosionIterations
            << " erosion iterations\n"
            << "  fBM:          " << formatMilliseconds(timings.fbmMs) << "\n"
            << "  erosion:      " << formatMilliseconds(timings.erosionMs) << "\n"
            << "  mesh:         " << formatMilliseconds(timings.meshMs) << "\n"
            << "  calculations: " << formatMilliseconds(timings.calculationsMs) << "\n"
            << "  generation:   " << formatMilliseconds(timings.generationMs) << "\n";
}

struct ApplicationState {
  terrain::OrbitCamera camera;
  bool dragging = false;
  double previousPointerX = 0.0;
  double previousPointerY = 0.0;
};

void pointerButtonCallback(GLFWwindow* window, int button, int action, int ) {
  auto* state = static_cast<ApplicationState*>(glfwGetWindowUserPointer(window));
  if (button == GLFW_MOUSE_BUTTON_LEFT) {
    state->dragging = action == GLFW_PRESS;
    if (state->dragging) {
      glfwGetCursorPos(window, &state->previousPointerX, &state->previousPointerY);
    }
  }
}

void cursorPositionCallback(GLFWwindow* window, double x, double y) {
  auto* state = static_cast<ApplicationState*>(glfwGetWindowUserPointer(window));
  if (!state->dragging) {
    return;
  }
  state->camera.rotate(x - state->previousPointerX, y - state->previousPointerY);
  state->previousPointerX = x;
  state->previousPointerY = y;
}

void scrollCallback(GLFWwindow* window, double , double yOffset) {
  auto* state = static_cast<ApplicationState*>(glfwGetWindowUserPointer(window));
  state->camera.zoom(-yOffset * 40.0);
}

void errorCallback(int , const char* description) {
  std::cerr << "GLFW error: " << description << "\n";
}

std::filesystem::path executableDirectory(const char* executablePath) {
  return std::filesystem::absolute(std::filesystem::path(executablePath)).parent_path();
}

int run(const Options& options, const char* executablePath) {
  if (options.headlessCompute) {
    glfwSetErrorCallback(errorCallback);
    if (!glfwInit()) {
      throw std::runtime_error("Could not initialize GLFW.");
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(1, 1, "Terrain OpenGL compute test", nullptr, nullptr);
    if (!window) {
      glfwTerminate();
      throw std::runtime_error("Could not create a hidden OpenGL 4.5 context.");
    }
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
      glfwDestroyWindow(window);
      glfwTerminate();
      throw std::runtime_error("Could not load OpenGL functions.");
    }

    const std::filesystem::path shaderDirectory = executableDirectory(executablePath) / "shaders";
    terrain::ComputeTerrainGenerator computeGenerator(shaderDirectory);
    const terrain::GenerationResult result = computeGenerator.generate(options.request);
    printTimings(result, options);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
  }

  terrain::GenerationResult result = terrain::generateTerrain(options.request);
  printTimings(result, options);
  if (options.headless) {
    return 0;
  }

  glfwSetErrorCallback(errorCallback);
  if (!glfwInit()) {
    throw std::runtime_error("Could not initialize GLFW.");
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
  GLFWwindow* window = glfwCreateWindow(1280, 720, "Terrain OpenGL 4.5", nullptr, nullptr);
  if (!window) {
    glfwTerminate();
    throw std::runtime_error("Could not create an OpenGL 4.5 context. Update your GPU driver.");
  }
  glfwMakeContextCurrent(window);
  if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
    glfwDestroyWindow(window);
    glfwTerminate();
    throw std::runtime_error("Could not load OpenGL functions.");
  }

  std::cout << "OpenGL: " << reinterpret_cast<const char*>(glGetString(GL_VERSION)) << "\n"
            << "Controls: drag with left mouse to orbit, scroll to zoom, Esc to quit.\n";

  const std::filesystem::path shaderDirectory = executableDirectory(executablePath) / "shaders";
  terrain::TerrainRenderer renderer(shaderDirectory);
  renderer.setMesh(result.mesh);
  std::unique_ptr<terrain::ComputeTerrainGenerator> computeGenerator;
  try {
    computeGenerator = std::make_unique<terrain::ComputeTerrainGenerator>(shaderDirectory);
    std::cout << "OpenGL compute backend: available\n";
  } catch (const std::exception& error) {
    std::cerr << "OpenGL compute backend unavailable: " << error.what() << "\n";
  }

  terrain::NativeUi ui(window, options.request);
  ui.setComputeAvailable(computeGenerator != nullptr);
  ui.setGenerationResult(terrain::GenerationBackend::Sequential, options.request, result);
  if (!computeGenerator) {
    ui.setStatus(L"GPU compute unavailable; CPU sequential backend is ready.");
  }
  ApplicationState state;
  terrain::GenerationRequest currentRequest = options.request;
  terrain::GenerationBackend currentBackend = terrain::GenerationBackend::Sequential;
  glfwSetWindowUserPointer(window, &state);
  glfwSetMouseButtonCallback(window, pointerButtonCallback);
  glfwSetCursorPosCallback(window, cursorPositionCallback);
  glfwSetScrollCallback(window, scrollCallback);
  glfwSwapInterval(1);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);

  auto lastFpsUpdate = std::chrono::steady_clock::now();
  int frameCount = 0;
  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();

    if (ui.consumeGenerateRequest()) {
      ui.setGenerating(true);
      try {
        const terrain::GenerationBackend backend = ui.readBackend();
        const terrain::GenerationRequest request = ui.readRequest();
        ui.setStatus(backend == terrain::GenerationBackend::Compute
                         ? L"Generating terrain with OpenGL compute shaders..."
                         : L"Generating terrain on the CPU...");
        terrain::GenerationResult generated = backend == terrain::GenerationBackend::Compute
                                                  ? computeGenerator->generate(request)
                                                  : terrain::generateTerrain(request);
        renderer.setMesh(generated.mesh);
        ui.setGenerationResult(backend, request, generated);
        currentRequest = request;
        currentBackend = backend;
      } catch (const std::exception& error) {
        const std::string message = std::string("Generation failed: ") + error.what();
        ui.setStatus(std::wstring(message.begin(), message.end()));
      }
      ui.setGenerating(false);
    }

    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
      glfwSetWindowShouldClose(window, GLFW_TRUE);
    }

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    if (framebufferWidth > 0 && framebufferHeight > 0) {
      const double aspect = static_cast<double>(framebufferWidth) / framebufferHeight;
      const double farPlane = std::max(100.0, state.camera.distance() * 2.0);
      const terrain::Mat4 projection = terrain::perspective(
          55.0 * 3.14159265358979323846 / 180.0, aspect, 0.1, farPlane);
      const terrain::Mat4 viewProjection = terrain::multiply(projection, state.camera.viewMatrix());
      renderer.render(viewProjection, framebufferWidth, framebufferHeight);
    }
    glfwSwapBuffers(window);

    ++frameCount;
    const auto now = std::chrono::steady_clock::now();
    const double elapsed = std::chrono::duration<double>(now - lastFpsUpdate).count();
    if (elapsed >= 0.5) {
      const int fps = static_cast<int>(frameCount / elapsed);
      std::ostringstream title;
      title << "Terrain OpenGL 4.5 | "
            << (currentBackend == terrain::GenerationBackend::Compute
                    ? "GPU compute"
                    : "CPU sequential")
            << " | " << fps << " FPS | " << currentRequest.gridSize << "x"
            << currentRequest.gridSize;
      glfwSetWindowTitle(window, title.str().c_str());
      frameCount = 0;
      lastFpsUpdate = now;
    }
  }

  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}

}

int main(int argc, char** argv) {
  try {
    return run(parseOptions(argc, argv), argv[0]);
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }
}
