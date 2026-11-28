import { lookAt, type Vec3 } from "./math.js";

export type OrbitCamera = {
  rotate(deltaX: number, deltaY: number): void;
  zoom(delta: number): void;
  getDistance(): number;
  getViewMatrix(): Float32Array;
};

export function createOrbitCamera(target: Vec3 = [0, 0, 0]): OrbitCamera {
  let azimuth = Math.PI / 4;
  let elevation = 0.46;
  let distance = 36.7;

  return {
    rotate(deltaX: number, deltaY: number) {
      const rotationSpeed = 0.005;
      azimuth -= deltaX * rotationSpeed;
      elevation += deltaY * rotationSpeed;

      elevation = clamp(elevation, 0.15, 1.45);
    },
    zoom(delta: number) {
      distance *= Math.exp(delta * 0.001);
      distance = clamp(distance, 5, 2000);
    },
    getDistance() {
      return distance;
    },
    getViewMatrix() {
      const horizontalDistance = Math.cos(elevation) * distance;
      const eye: Vec3 = [
        target[0] + Math.sin(azimuth) * horizontalDistance,
        target[1] + Math.sin(elevation) * distance,
        target[2] + Math.cos(azimuth) * horizontalDistance
      ];

      return lookAt(eye, target, [0, 1, 0]);
    }
  };
}

function clamp(value: number, min: number, max: number): number {
  return Math.max(min, Math.min(max, value));
}
