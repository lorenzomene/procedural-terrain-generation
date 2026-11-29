cmake_minimum_required(VERSION 3.25)

project(terrain_generation_opengl LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(glfw3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

add_executable(terrain_opengl
  src/main.cpp
  src/camera.cpp
  src/noise.cpp
  src/erosion.cpp
  src/terrain.cpp
  src/renderer.cpp
  src/compute.cpp
  src/ui.cpp
)

target_include_directories(terrain_opengl PRIVATE include)
target_link_libraries(terrain_opengl PRIVATE glfw glad::glad OpenGL::GL)

if (WIN32)
  target_link_libraries(terrain_opengl PRIVATE user32)
endif()

if (MSVC)
  target_compile_options(terrain_opengl PRIVATE /W4 /permissive-)
else()
  target_compile_options(terrain_opengl PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_custom_command(TARGET terrain_opengl POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    "$<TARGET_FILE_DIR:terrain_opengl>/shaders"
)

option(TERRAIN_BUILD_BENCHMARK "Build the opt-in visible GPU benchmark" OFF)
if (TERRAIN_BUILD_BENCHMARK)
  add_executable(terrain_opengl_benchmark
    benchmarks/main.cpp
    src/camera.cpp
    src/noise.cpp
    src/erosion.cpp
    src/terrain.cpp
    src/renderer.cpp
    src/compute.cpp
  )
  target_include_directories(terrain_opengl_benchmark PRIVATE include)
  target_link_libraries(terrain_opengl_benchmark PRIVATE glfw glad::glad OpenGL::GL)
  if (MSVC)
    target_compile_options(terrain_opengl_benchmark PRIVATE /W4 /permissive-)
  else()
    target_compile_options(terrain_opengl_benchmark PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_custom_command(TARGET terrain_opengl_benchmark POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
      "$<TARGET_FILE_DIR:terrain_opengl_benchmark>/shaders"
  )
endif()
