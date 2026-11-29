#version 450 core

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(std430, binding = 1) readonly buffer Permutation {
  uint permutation[];
};

layout(std430, binding = 2) writeonly buffer Heights {
  float heights[];
};

uniform uint vertexCountPerSide;
uniform uint octaves;
uniform float worldSpacing;
uniform float noiseScale;
uniform float heightScale;

float fade(float value) {
  return value * value * value * (value * (value * 6.0 - 15.0) + 10.0);
}

float gradient(uint hash, float x, float y) {
  switch (hash & 7u) {
    case 0u: return x + y;
    case 1u: return -x + y;
    case 2u: return x - y;
    case 3u: return -x - y;
    case 4u: return x;
    case 5u: return -x;
    case 6u: return y;
    default: return -y;
  }
}

float perlin2(float x, float y) {
  float floorX = floor(x);
  float floorY = floor(y);
  uint xi = uint(floorX) & 255u;
  uint yi = uint(floorY) & 255u;
  float xf = x - floorX;
  float yf = y - floorY;

  uint topRight = permutation[permutation[xi + 1u] + yi + 1u];
  uint topLeft = permutation[permutation[xi] + yi + 1u];
  uint bottomRight = permutation[permutation[xi + 1u] + yi];
  uint bottomLeft = permutation[permutation[xi] + yi];
  float u = fade(xf);
  float v = fade(yf);
  float bottom = mix(gradient(bottomLeft, xf, yf), gradient(bottomRight, xf - 1.0, yf), u);
  float top = mix(gradient(topLeft, xf, yf - 1.0), gradient(topRight, xf - 1.0, yf - 1.0), u);
  return mix(bottom, top, v);
}

float fbm2(float x, float y) {
  float value = 0.0;
  float amplitude = 1.0;
  float frequency = 1.0;
  float maxAmplitude = 0.0;
  for (uint octave = 0u; octave < octaves; ++octave) {
    value += perlin2(x * frequency, y * frequency) * amplitude;
    maxAmplitude += amplitude;
    amplitude *= 0.5;
    frequency *= 2.0;
  }
  return value / maxAmplitude;
}

void main() {
  uvec2 id = gl_GlobalInvocationID.xy;
  if (id.x >= vertexCountPerSide || id.y >= vertexCountPerSide) {
    return;
  }

  float nx = float(id.x) * worldSpacing * noiseScale;
  float nz = float(id.y) * worldSpacing * noiseScale;
  float noise = fbm2(nx, nz);
  heights[id.y * vertexCountPerSide + id.x] = noise * heightScale;
}
