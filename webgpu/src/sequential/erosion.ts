export function applyThermalErosion(
  heightMap: Float32Array,
  vertexCountPerSide: number,
  iterations: number,
  talus = 0.12,
  strength = 0.1
): Float32Array {
  let current: Float32Array<ArrayBufferLike> = new Float32Array(heightMap);
  let next: Float32Array<ArrayBufferLike> = new Float32Array(heightMap.length);

  for (let iteration = 0; iteration < iterations; iteration++) {
    for (let z = 0; z < vertexCountPerSide; z++) {
      for (let x = 0; x < vertexCountPerSide; x++) {
        const index = z * vertexCountPerSide + x;
        const currentHeight = current[index];
        let change = 0;

        for (let offsetZ = -1; offsetZ <= 1; offsetZ++) {
          for (let offsetX = -1; offsetX <= 1; offsetX++) {
            if (offsetX === 0 && offsetZ === 0) {
              continue;
            }

            const neighborX = x + offsetX;
            const neighborZ = z + offsetZ;
            if (
              neighborX < 0 ||
              neighborX >= vertexCountPerSide ||
              neighborZ < 0 ||
              neighborZ >= vertexCountPerSide
            ) {
              continue;
            }

            const neighborIndex = neighborZ * vertexCountPerSide + neighborX;
            const difference = current[neighborIndex] - currentHeight;

            if (Math.abs(difference) > talus) {
              const transfer = (Math.abs(difference) - talus) * strength;
              change += difference > 0 ? transfer : -transfer;
            }
          }
        }

        next[index] = currentHeight + change;
      }
    }

    const previous = current;
    current = next;
    next = previous;
  }

  return current;
}
