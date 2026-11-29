#pragma once

#include <array>
#include <cmath>

namespace terrain {

struct Vec3 {
  double x;
  double y;
  double z;
};

using Mat4 = std::array<float, 16>;

inline Vec3 subtract(Vec3 a, Vec3 b) {
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y,
          a.z * b.x - a.x * b.z,
          a.x * b.y - a.y * b.x};
}

inline double dot(Vec3 a, Vec3 b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 normalize(Vec3 value) {
  const double length = std::sqrt(dot(value, value));
  if (length == 0.0) {
    return {0.0, 1.0, 0.0};
  }
  return {value.x / length, value.y / length, value.z / length};
}

inline Mat4 perspective(double fovyRadians, double aspect, double nearPlane, double farPlane) {
  const double f = 1.0 / std::tan(fovyRadians / 2.0);
  const double rangeInv = 1.0 / (nearPlane - farPlane);
  return {static_cast<float>(f / aspect), 0.0f, 0.0f, 0.0f,
          0.0f, static_cast<float>(f), 0.0f, 0.0f,
          0.0f, 0.0f, static_cast<float>((nearPlane + farPlane) * rangeInv), -1.0f,
          0.0f, 0.0f, static_cast<float>(nearPlane * farPlane * rangeInv * 2.0), 0.0f};
}

inline Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
  const Vec3 zAxis = normalize(subtract(eye, target));
  const Vec3 xAxis = normalize(cross(up, zAxis));
  const Vec3 yAxis = cross(zAxis, xAxis);
  return {static_cast<float>(xAxis.x), static_cast<float>(yAxis.x), static_cast<float>(zAxis.x), 0.0f,
          static_cast<float>(xAxis.y), static_cast<float>(yAxis.y), static_cast<float>(zAxis.y), 0.0f,
          static_cast<float>(xAxis.z), static_cast<float>(yAxis.z), static_cast<float>(zAxis.z), 0.0f,
          static_cast<float>(-dot(xAxis, eye)), static_cast<float>(-dot(yAxis, eye)),
          static_cast<float>(-dot(zAxis, eye)), 1.0f};
}

inline Mat4 multiply(const Mat4& a, const Mat4& b) {
  Mat4 out{};
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      double value = 0.0;
      for (int k = 0; k < 4; ++k) {
        value += static_cast<double>(a[k * 4 + row]) * b[column * 4 + k];
      }
      out[column * 4 + row] = static_cast<float>(value);
    }
  }
  return out;
}

}
