import { createHash } from "../perlin-permutation.js";
import {
  finishTerrainGeneration,
  THERMAL_EROSION_STRENGTH,
  THERMAL_EROSION_TALUS_SLOPE,
  WORLD_SIZE,
  type TerrainGenerationResult,
  type TerrainGenerator,
  type TerrainMesh
} from "../terrain.js";
import { applyThermalErosion } from "./erosion.js";
import { fbm2 } from "./noise.js";

export const sequentialTerrainGenerator: TerrainGenerator = {
  mode: "sequential",
  async generate(request) {
    return generateTerrainWithTimings(
      request.gridSize,
      request.octaves,
      request.erosionIterations
    );
  }
};

export function generateTerrain(gridSize = 100, octaves = 5, erosionIterations = 5): TerrainMesh {
  return generateTerrainWithTimings(gridSize, octaves, erosionIterations).mesh;
}

export function generateTerrainWithTimings(
  gridSize = 100,
  octaves = 5,
  erosionIterations = 5
): TerrainGenerationResult {
  const generationStartedAt = performance.now();
  const vertexCountPerSide = gridSize + 1;
  const fbmStartedAt = performance.now();
  const heightMap = generateHeightMap(vertexCountPerSide, gridSize, octaves);
  const fbmMs = performance.now() - fbmStartedAt;

  const talusHeight = THERMAL_EROSION_TALUS_SLOPE * (WORLD_SIZE / gridSize);
  const erosionStartedAt = performance.now();
  const erodedHeightMap = applyThermalErosion(
    heightMap,
    vertexCountPerSide,
    erosionIterations,
    talusHeight,
    THERMAL_EROSION_STRENGTH
  );
  const erosionMs = performance.now() - erosionStartedAt;

  return finishTerrainGeneration(
    erodedHeightMap,
    gridSize,
    fbmMs,
    erosionMs,
    generationStartedAt
  );
}

function generateHeightMap(
  vertexCountPerSide: number,
  gridSize: number,
  octaves: number
): Float32Array {
  const hash = createHash(12345);
  const heights = new Float32Array(vertexCountPerSide * vertexCountPerSide);
  const noiseScale = 0.375;
  const heightScale = 3.2;
  const worldSpacing = WORLD_SIZE / gridSize;

  for (let z = 0; z < vertexCountPerSide; z++) {
    for (let x = 0; x < vertexCountPerSide; x++) {
      const nx = x * worldSpacing * noiseScale;
      const nz = z * worldSpacing * noiseScale;
      const noise = fbm2(nx, nz, hash, octaves);

      heights[z * vertexCountPerSide + x] = noise * heightScale;
    }
  }

  return heights;
}
