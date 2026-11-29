#version 450 core

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(std430, binding = 1) readonly buffer CurrentHeights {
  float currentHeights[];
};

layout(std430, binding = 2) writeonly buffer NextHeights {
  float nextHeights[];
};

uniform uint vertexCountPerSide;
uniform float talus;
uniform float strength;

void main() {
  uvec2 id = gl_GlobalInvocationID.xy;
  if (id.x >= vertexCountPerSide || id.y >= vertexCountPerSide) {
    return;
  }

  uint index = id.y * vertexCountPerSide + id.x;
  float currentHeight = currentHeights[index];
  int x = int(id.x);
  int z = int(id.y);
  int side = int(vertexCountPerSide);
  float change = 0.0;

  for (int offsetZ = -1; offsetZ <= 1; ++offsetZ) {
    for (int offsetX = -1; offsetX <= 1; ++offsetX) {
      if (offsetX == 0 && offsetZ == 0) {
        continue;
      }

      int neighborX = x + offsetX;
      int neighborZ = z + offsetZ;
      if (neighborX < 0 || neighborX >= side || neighborZ < 0 || neighborZ >= side) {
        continue;
      }

      uint neighborIndex = uint(neighborZ) * vertexCountPerSide + uint(neighborX);
      float difference = currentHeights[neighborIndex] - currentHeight;
      if (abs(difference) > talus) {
        float transfer = (abs(difference) - talus) * strength;
        change += difference > 0.0 ? transfer : -transfer;
      }
    }
  }

  nextHeights[index] = currentHeight + change;
}
