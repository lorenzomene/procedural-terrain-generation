#pragma once

#include "math.hpp"

namespace terrain {

class OrbitCamera {
public:
  explicit OrbitCamera(Vec3 target = {0.0, 0.0, 0.0}) : target_(target) {}

  void rotate(double deltaX, double deltaY);
  void zoom(double delta);
  double distance() const { return distance_; }
  Mat4 viewMatrix() const;

private:
  static double clamp(double value, double minimum, double maximum);

  Vec3 target_;
  double azimuth_ = 3.14159265358979323846 / 4.0;
  double elevation_ = 0.46;
  double distance_ = 36.7;
};

}
