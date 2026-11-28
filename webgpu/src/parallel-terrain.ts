import { createHash } from "./perlin-permutation.js";
import {
  finishTerrainGeneration,
  THERMAL_EROSION_STRENGTH,
  THERMAL_EROSION_TALUS_SLOPE,
  WORLD_SIZE,
  type TerrainGenerationRequest,
  type TerrainGenerator
} from "./terrain.js";

const HASH_LENGTH = 512;
const WORKGROUP_SIZE = 8;

export async function createWebGpuTerrainGenerator(
  device: GPUDevice
): Promise<TerrainGenerator> {
  const [fbmShaderSource, erosionShaderSource] = await Promise.all([
    loadShaderSource("./shaders/fbm.wgsl"),
    loadShaderSource("./shaders/erosion.wgsl")
  ]);
  const bindGroupLayout = createComputeBindGroupLayout(device);
  const pipelineLayout = device.createPipelineLayout({ bindGroupLayouts: [bindGroupLayout] });
  const fbmPipeline = device.createComputePipeline({
    label: "fBM compute pipeline",
    layout: pipelineLayout,
    compute: {
      module: device.createShaderModule({ label: "fBM compute shader", code: fbmShaderSource }),
      entryPoint: "main"
    }
  });
  const erosionPipeline = device.createComputePipeline({
    label: "thermal erosion compute pipeline",
    layout: pipelineLayout,
    compute: {
      module: device.createShaderModule({ label: "thermal erosion compute shader", code: erosionShaderSource }),
      entryPoint: "main"
    }
  });
  const hashBuffer = createHashBuffer(device);

  return {
    mode: "parallel",
    async generate(request) {
      const generationStartedAt = performance.now();
      const result = await generateHeightMap(
        device,
        fbmPipeline,
        erosionPipeline,
        bindGroupLayout,
        hashBuffer,
        request
      );

      return finishTerrainGeneration(
        result.heightMap,
        request.gridSize,
        result.fbmMs,
        result.erosionMs,
        generationStartedAt
      );
    }
  };
}

async function generateHeightMap(
  device: GPUDevice,
  fbmPipeline: GPUComputePipeline,
  erosionPipeline: GPUComputePipeline,
  bindGroupLayout: GPUBindGroupLayout,
  hashBuffer: GPUBuffer,
  request: TerrainGenerationRequest
): Promise<{ heightMap: Float32Array; fbmMs: number; erosionMs: number }> {
  const vertexCountPerSide = request.gridSize + 1;
  const outputByteLength = vertexCountPerSide * vertexCountPerSide * Float32Array.BYTES_PER_ELEMENT;
  const fbmParametersBuffer = createFbmParametersBuffer(device, request, vertexCountPerSide);
  const erosionParametersBuffer = createErosionParametersBuffer(device, request.gridSize, vertexCountPerSide);
  const heightBufferA = createHeightBuffer(device, outputByteLength, "heightmap buffer A");
  const heightBufferB = createHeightBuffer(device, outputByteLength, "heightmap buffer B");
  const readbackBuffer = device.createBuffer({
    label: "eroded heightmap readback buffer",
    size: outputByteLength,
    usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ
  });

  try {
    const fbmBindGroup = device.createBindGroup({
      label: "fBM compute bind group",
      layout: bindGroupLayout,
      entries: [
        { binding: 0, resource: { buffer: fbmParametersBuffer } },
        { binding: 1, resource: { buffer: hashBuffer } },
        { binding: 2, resource: { buffer: heightBufferA } }
      ]
    });
    const workgroupCount = Math.ceil(vertexCountPerSide / WORKGROUP_SIZE);

    const fbmStartedAt = performance.now();
    const fbmEncoder = device.createCommandEncoder({ label: "fBM compute command encoder" });
    const fbmPass = fbmEncoder.beginComputePass({ label: "fBM compute pass" });
    fbmPass.setPipeline(fbmPipeline);
    fbmPass.setBindGroup(0, fbmBindGroup);
    fbmPass.dispatchWorkgroups(workgroupCount, workgroupCount);
    fbmPass.end();
    device.queue.submit([fbmEncoder.finish()]);
    await device.queue.onSubmittedWorkDone();
    const fbmMs = performance.now() - fbmStartedAt;

    const erosionStartedAt = performance.now();
    const erosionBindGroupAB = createErosionBindGroup(
      device,
      bindGroupLayout,
      erosionParametersBuffer,
      heightBufferA,
      heightBufferB,
      "erosion A to B bind group"
    );
    const erosionBindGroupBA = createErosionBindGroup(
      device,
      bindGroupLayout,
      erosionParametersBuffer,
      heightBufferB,
      heightBufferA,
      "erosion B to A bind group"
    );
    const erosionEncoder = device.createCommandEncoder({ label: "thermal erosion command encoder" });

    for (let iteration = 0; iteration < request.erosionIterations; iteration++) {
      const erosionPass = erosionEncoder.beginComputePass({
        label: `thermal erosion iteration ${iteration + 1}`
      });
      erosionPass.setPipeline(erosionPipeline);
      erosionPass.setBindGroup(0, iteration % 2 === 0 ? erosionBindGroupAB : erosionBindGroupBA);
      erosionPass.dispatchWorkgroups(workgroupCount, workgroupCount);
      erosionPass.end();
    }

    const finalHeightBuffer = request.erosionIterations % 2 === 0 ? heightBufferA : heightBufferB;
    erosionEncoder.copyBufferToBuffer(finalHeightBuffer, 0, readbackBuffer, 0, outputByteLength);
    device.queue.submit([erosionEncoder.finish()]);
    await readbackBuffer.mapAsync(GPUMapMode.READ);
    const heightMap = new Float32Array(readbackBuffer.getMappedRange()).slice();
    readbackBuffer.unmap();
    const erosionMs = performance.now() - erosionStartedAt;

    return { heightMap, fbmMs, erosionMs };
  } finally {
    fbmParametersBuffer.destroy();
    erosionParametersBuffer.destroy();
    heightBufferA.destroy();
    heightBufferB.destroy();
    readbackBuffer.destroy();
  }
}

function createComputeBindGroupLayout(device: GPUDevice): GPUBindGroupLayout {
  return device.createBindGroupLayout({
    label: "terrain compute bind group layout",
    entries: [
      { binding: 0, visibility: GPUShaderStage.COMPUTE, buffer: { type: "uniform" } },
      { binding: 1, visibility: GPUShaderStage.COMPUTE, buffer: { type: "read-only-storage" } },
      { binding: 2, visibility: GPUShaderStage.COMPUTE, buffer: { type: "storage" } }
    ]
  });
}

function createHeightBuffer(device: GPUDevice, size: number, label: string): GPUBuffer {
  return device.createBuffer({
    label,
    size,
    usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_SRC
  });
}

function createErosionBindGroup(
  device: GPUDevice,
  layout: GPUBindGroupLayout,
  parametersBuffer: GPUBuffer,
  sourceBuffer: GPUBuffer,
  destinationBuffer: GPUBuffer,
  label: string
): GPUBindGroup {
  return device.createBindGroup({
    label,
    layout,
    entries: [
      { binding: 0, resource: { buffer: parametersBuffer } },
      { binding: 1, resource: { buffer: sourceBuffer } },
      { binding: 2, resource: { buffer: destinationBuffer } }
    ]
  });
}

function createHashBuffer(device: GPUDevice): GPUBuffer {
  const hashValues = new Uint32Array(HASH_LENGTH);
  hashValues.set(createHash(12345));
  const buffer = device.createBuffer({
    label: "Perlin hash storage buffer",
    size: hashValues.byteLength,
    usage: GPUBufferUsage.STORAGE,
    mappedAtCreation: true
  });
  new Uint32Array(buffer.getMappedRange()).set(hashValues);
  buffer.unmap();
  return buffer;
}

function createFbmParametersBuffer(
  device: GPUDevice,
  request: TerrainGenerationRequest,
  vertexCountPerSide: number
): GPUBuffer {
  const values = new ArrayBuffer(32);
  const integers = new Uint32Array(values, 0, 4);
  integers[0] = request.gridSize;
  integers[1] = vertexCountPerSide;
  integers[2] = request.octaves;
  const floats = new Float32Array(values, 16, 4);
  floats[0] = WORLD_SIZE / request.gridSize;
  floats[1] = 0.375;
  floats[2] = 3.2;
  return createUniformBuffer(device, values, "fBM parameters uniform buffer");
}

function createErosionParametersBuffer(
  device: GPUDevice,
  gridSize: number,
  vertexCountPerSide: number
): GPUBuffer {
  const values = new ArrayBuffer(16);
  new Uint32Array(values, 0, 1)[0] = vertexCountPerSide;
  const floats = new Float32Array(values, 8, 2);
  floats[0] = THERMAL_EROSION_TALUS_SLOPE * (WORLD_SIZE / gridSize);
  floats[1] = THERMAL_EROSION_STRENGTH;
  return createUniformBuffer(device, values, "thermal erosion parameters uniform buffer");
}

function createUniformBuffer(device: GPUDevice, values: ArrayBuffer, label: string): GPUBuffer {
  const buffer = device.createBuffer({
    label,
    size: values.byteLength,
    usage: GPUBufferUsage.UNIFORM,
    mappedAtCreation: true
  });
  new Uint8Array(buffer.getMappedRange()).set(new Uint8Array(values));
  buffer.unmap();
  return buffer;
}

async function loadShaderSource(path: string): Promise<string> {
  const response = await fetch(path);
  if (!response.ok) {
    throw new Error(`Nao foi possivel carregar o compute shader: ${path} (${response.status})`);
  }
  return response.text();
}
