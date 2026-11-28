import { cross, normalizeVec3, type Vec3 } from "./math.js";

export type TerrainMesh = {
  vertices: Float32Array;
  indices: Uint32Array;
  indexCount: number;
};

export type TerrainGenerationRequest = {
  gridSize: number;
  octaves: number;
  erosionIterations: number;
};

export type TerrainGenerationTimings = {
  fbmMs: number;
  erosionMs: number;
  meshMs: number;
  calculationsMs: number;
  generationMs: number;
};

export type TerrainGenerationResult = {
  mesh: TerrainMesh;
  timings: TerrainGenerationTimings;
};

export type TerrainGenerator = {
  readonly mode: "sequential" | "parallel";
  generate(request: TerrainGenerationRequest): Promise<TerrainGenerationResult>;
};

const FLOATS_PER_VERTEX = 7;
export const WORLD_SIZE = 20;
export const THERMAL_EROSION_TALUS_SLOPE = 0.45;
export const THERMAL_EROSION_STRENGTH = 0.15;

export function finishTerrainGeneration(
  heightMap: Float32Array,
  gridSize: number,
  fbmMs: number,
  erosionMs: number,
  generationStartedAt: number
): TerrainGenerationResult {
  const vertexCountPerSide = gridSize + 1;

  const meshStartedAt = performance.now();
  const vertices = new Float32Array(vertexCountPerSide * vertexCountPerSide * FLOATS_PER_VERTEX);
  const indices = new Uint32Array(gridSize * gridSize * 6);
  const halfWorldSize = WORLD_SIZE / 2;

  for (let z = 0; z < vertexCountPerSide; z++) {
    for (let x = 0; x < vertexCountPerSide; x++) {
      const height = heightMap[z * vertexCountPerSide + x];
      const position: Vec3 = [
        (x / gridSize) * WORLD_SIZE - halfWorldSize,
        height,
        (z / gridSize) * WORLD_SIZE - halfWorldSize
      ];
      const normal = calculateNormal(heightMap, vertexCountPerSide, x, z, WORLD_SIZE / gridSize);
      const offset = (z * vertexCountPerSide + x) * FLOATS_PER_VERTEX;

      vertices[offset + 0] = position[0];
      vertices[offset + 1] = position[1];
      vertices[offset + 2] = position[2];
      vertices[offset + 3] = normal[0];
      vertices[offset + 4] = normal[1];
      vertices[offset + 5] = normal[2];
      vertices[offset + 6] = height;
    }
  }

  let indexOffset = 0;
  for (let z = 0; z < gridSize; z++) {
    for (let x = 0; x < gridSize; x++) {
      const topLeft = z * vertexCountPerSide + x;
      const topRight = topLeft + 1;
      const bottomLeft = (z + 1) * vertexCountPerSide + x;
      const bottomRight = bottomLeft + 1;

      indices[indexOffset++] = topLeft;
      indices[indexOffset++] = bottomLeft;
      indices[indexOffset++] = topRight;
      indices[indexOffset++] = topRight;
      indices[indexOffset++] = bottomLeft;
      indices[indexOffset++] = bottomRight;
    }
  }

  const meshMs = performance.now() - meshStartedAt;
  const calculationsMs = fbmMs + erosionMs + meshMs;
  const generationMs = performance.now() - generationStartedAt;

  return {
    mesh: {
      vertices,
      indices,
      indexCount: indices.length
    },
    timings: {
      fbmMs,
      erosionMs,
      meshMs,
      calculationsMs,
      generationMs
    }
  };
}

function calculateNormal(
  heightMap: Float32Array,
  vertexCountPerSide: number,
  x: number,
  z: number,
  spacing: number
): Vec3 {
  const left = sampleHeight(heightMap, vertexCountPerSide, x - 1, z);
  const right = sampleHeight(heightMap, vertexCountPerSide, x + 1, z);
  const down = sampleHeight(heightMap, vertexCountPerSide, x, z - 1);
  const up = sampleHeight(heightMap, vertexCountPerSide, x, z + 1);

  const tangentX: Vec3 = [spacing * 2, right - left, 0];
  const tangentZ: Vec3 = [0, up - down, spacing * 2];

  return normalizeVec3(cross(tangentZ, tangentX));
}

function sampleHeight(heightMap: Float32Array, vertexCountPerSide: number, x: number, z: number): number {
  const clampedX = Math.max(0, Math.min(vertexCountPerSide - 1, x));
  const clampedZ = Math.max(0, Math.min(vertexCountPerSide - 1, z));

  return heightMap[clampedZ * vertexCountPerSide + clampedX];
}
