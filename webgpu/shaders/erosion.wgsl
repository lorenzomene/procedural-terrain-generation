struct Parameters {
  vertexCountPerSide: u32,
  padding: u32,
  talus: f32,
  strength: f32,
};

@group(0) @binding(0) var<uniform> parameters: Parameters;

@group(0) @binding(1) var<storage, read> currentHeights: array<f32>;

@group(0) @binding(2) var<storage, read_write> nextHeights: array<f32>;

@compute @workgroup_size(8, 8)
fn main(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= parameters.vertexCountPerSide || id.y >= parameters.vertexCountPerSide) {
    return;
  }

  let index = id.y * parameters.vertexCountPerSide + id.x;
  let currentHeight = currentHeights[index];
  let x = i32(id.x);
  let z = i32(id.y);
  let side = i32(parameters.vertexCountPerSide);
  var change = 0.0;

  for (var offsetZ: i32 = -1; offsetZ <= 1; offsetZ++) {
    for (var offsetX: i32 = -1; offsetX <= 1; offsetX++) {
      if (offsetX == 0 && offsetZ == 0) {
        continue;
      }

      let neighborX = x + offsetX;
      let neighborZ = z + offsetZ;
      if (neighborX < 0 || neighborX >= side || neighborZ < 0 || neighborZ >= side) {
        continue;
      }

      let neighborIndex = u32(neighborZ) * parameters.vertexCountPerSide + u32(neighborX);
      let difference = currentHeights[neighborIndex] - currentHeight;
      if (abs(difference) > parameters.talus) {
        let transfer = (abs(difference) - parameters.talus) * parameters.strength;
        if (difference > 0.0) {
          change += transfer;
        } else {
          change -= transfer;
        }
      }
    }
  }

  nextHeights[index] = currentHeight + change;
}
