#include "noise.hpp"

#include <algorithm>
#include <cmath>

namespace terrain {
namespace {

double smoothstep(double value) {
  return value * value * value * (value * (value * 6.0 - 15.0) + 10.0);
}

double lerp(double a, double b, double t) {
  return a + (b - a) * t;
}

double gradient(std::uint8_t hash, double x, double y) {
  switch (hash & 7u) {
  case 0:
    return x + y;
  case 1:
    return -x + y;
  case 2:
    return x - y;
  case 3:
    return -x - y;
  case 4:
    return x;
  case 5:
    return -x;
  case 6:
    return y;
  default:
    return -y;
  }
}

}

HashTable createHash(std::uint32_t seed) {
  std::array<std::uint8_t, 256> values{};
  for (std::size_t i = 0; i < values.size(); ++i) {
    values[i] = static_cast<std::uint8_t>(i);
  }

  std::uint32_t state = seed;
  const auto random = [&state]() {
    state = state * 1664525u + 1013904223u;
    return static_cast<double>(state) / 4294967295.0;
  };

  for (int i = 255; i > 0; --i) {
    const int j = static_cast<int>(std::floor(random() * static_cast<double>(i + 1)));
    std::swap(values[static_cast<std::size_t>(i)], values[static_cast<std::size_t>(j)]);
  }

  HashTable hash{};
  for (std::size_t i = 0; i < hash.size(); ++i) {
    hash[i] = values[i & 255u];
  }
  return hash;
}

double perlin2(double x, double y, const HashTable& hash) {
  const double floorX = std::floor(x);
  const double floorY = std::floor(y);
  const int xi = static_cast<int>(floorX) & 255;
  const int yi = static_cast<int>(floorY) & 255;
  const double xf = x - floorX;
  const double yf = y - floorY;

  const auto lookup = [&hash](int xIndex, int yIndex) {
    return hash[static_cast<std::size_t>(hash[static_cast<std::size_t>(xIndex)] + yIndex)];
  };

  const std::uint8_t topRight = lookup(xi + 1, yi + 1);
  const std::uint8_t topLeft = lookup(xi, yi + 1);
  const std::uint8_t bottomRight = lookup(xi + 1, yi);
  const std::uint8_t bottomLeft = lookup(xi, yi);
  const double u = smoothstep(xf);
  const double v = smoothstep(yf);
  const double bottom = lerp(gradient(bottomLeft, xf, yf),
                             gradient(bottomRight, xf - 1.0, yf), u);
  const double top = lerp(gradient(topLeft, xf, yf - 1.0),
                          gradient(topRight, xf - 1.0, yf - 1.0), u);
  return lerp(bottom, top, v);
}

double fbm2(double x, double y, const HashTable& hash, int octaves,
            double lacunarity, double persistence) {
  double value = 0.0;
  double amplitude = 1.0;
  double frequency = 1.0;
  double maxAmplitude = 0.0;

  for (int octave = 0; octave < octaves; ++octave) {
    value += perlin2(x * frequency, y * frequency, hash) * amplitude;
    maxAmplitude += amplitude;
    amplitude *= persistence;
    frequency *= lacunarity;
  }

  return value / maxAmplitude;
}

}
