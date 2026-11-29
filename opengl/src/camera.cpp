#include "camera.hpp"

#include <cmath>

namespace terrain {

void OrbitCamera::rotate(double deltaX, double deltaY) {
  azimuth_ -= deltaX * 0.005;
  elevation_ = clamp(elevation_ + deltaY * 0.005, 0.15, 1.45);
}

void OrbitCamera::zoom(double delta) {
  distance_ = clamp(distance_ * std::exp(delta * 0.001), 5.0, 2000.0);
}

Mat4 OrbitCamera::viewMatrix() const {
  const double horizontalDistance = std::cos(elevation_) * distance_;
  const Vec3 eye{target_.x + std::sin(azimuth_) * horizontalDistance,
                 target_.y + std::sin(elevation_) * distance_,
                 target_.z + std::cos(azimuth_) * horizontalDistance};
  return lookAt(eye, target_, {0.0, 1.0, 0.0});
}

double OrbitCamera::clamp(double value, double minimum, double maximum) {
  return value < minimum ? minimum : (value > maximum ? maximum : value);
}

}
