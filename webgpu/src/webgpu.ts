import type { TerrainMesh } from "./terrain.js";

const FLOATS_PER_VERTEX = 7;
const BYTES_PER_FLOAT = 4;

export type WebGpuTerrainRenderer = {
  readonly device: GPUDevice;
  render(viewProjection: Float32Array): void;
  waitForSubmittedWork(): Promise<void>;
  setMesh(mesh: TerrainMesh): void;
  resize(): void;
};

export async function createWebGpuTerrainRenderer(
  canvas: HTMLCanvasElement
): Promise<WebGpuTerrainRenderer> {
  if (!navigator.gpu) {
    throw new Error("WebGPU is not available in this browser.");
  }

  const adapter = await navigator.gpu.requestAdapter();
  if (!adapter) {
    throw new Error("Could not get a WebGPU adapter.");
  }

  const device = await adapter.requestDevice();
  const context = canvas.getContext("webgpu");
  if (!context) {
    throw new Error("Could not create a WebGPU canvas context.");
  }

  const canvasFormat = navigator.gpu.getPreferredCanvasFormat();
  const depthTextureFormat: GPUTextureFormat = "depth24plus";

  context.configure({
    device,
    format: canvasFormat,
    alphaMode: "opaque"
  });

  const terrainShader = await loadShaderSource("./shaders/terrain.wgsl");

  let vertexBuffer: GPUBuffer | null = null;
  let indexBuffer: GPUBuffer | null = null;
  let indexCount = 0;
  const uniformBuffer = device.createBuffer({
    label: "camera uniform buffer",
    size: 16 * BYTES_PER_FLOAT,
    usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST
  });
  const bindGroupLayout = device.createBindGroupLayout({
    label: "terrain bind group layout",
    entries: [
      {
        binding: 0,
        visibility: GPUShaderStage.VERTEX,
        buffer: { type: "uniform" }
      }
    ]
  });
  const bindGroup = device.createBindGroup({
    label: "terrain bind group",
    layout: bindGroupLayout,
    entries: [{ binding: 0, resource: { buffer: uniformBuffer } }]
  });
  const pipeline = createPipeline(device, canvasFormat, depthTextureFormat, bindGroupLayout, terrainShader);
  let depthTexture = createDepthTexture(device, canvas, depthTextureFormat);

  return {
    device,
    render(viewProjection: Float32Array) {
      device.queue.writeBuffer(uniformBuffer, 0, new Float32Array(viewProjection));

      const commandEncoder = device.createCommandEncoder({ label: "terrain command encoder" });
      const pass = commandEncoder.beginRenderPass({
        label: "terrain render pass",
        colorAttachments: [
          {
            view: context.getCurrentTexture().createView(),
            clearValue: { r: 0.53, g: 0.67, b: 0.82, a: 1 },
            loadOp: "clear",
            storeOp: "store"
          }
        ],
        depthStencilAttachment: {
          view: depthTexture.createView(),
          depthClearValue: 1,
          depthLoadOp: "clear",
          depthStoreOp: "store"
        }
      });

      if (vertexBuffer && indexBuffer && indexCount > 0) {
        pass.setPipeline(pipeline);
        pass.setBindGroup(0, bindGroup);
        pass.setVertexBuffer(0, vertexBuffer);
        pass.setIndexBuffer(indexBuffer, "uint32");
        pass.drawIndexed(indexCount);
      }
      pass.end();

      device.queue.submit([commandEncoder.finish()]);
    },
    waitForSubmittedWork() {
      return device.queue.onSubmittedWorkDone();
    },
    setMesh(mesh: TerrainMesh) {
      vertexBuffer?.destroy();
      indexBuffer?.destroy();
      vertexBuffer = createBuffer(
        device,
        mesh.vertices,
        GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST,
        "terrain vertex buffer"
      );
      indexBuffer = createBuffer(
        device,
        mesh.indices,
        GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST,
        "terrain index buffer"
      );
      indexCount = mesh.indexCount;
    },
    resize() {
      depthTexture.destroy();
      depthTexture = createDepthTexture(device, canvas, depthTextureFormat);
    }
  };
}

function createBuffer(
  device: GPUDevice,
  data: Float32Array | Uint32Array,
  usage: GPUBufferUsageFlags,
  label: string
): GPUBuffer {
  const buffer = device.createBuffer({
    label,
    size: data.byteLength,
    usage,
    mappedAtCreation: true
  });

  const writeArray = data instanceof Float32Array
    ? new Float32Array(buffer.getMappedRange())
    : new Uint32Array(buffer.getMappedRange());

  writeArray.set(data as Float32Array & Uint32Array);
  buffer.unmap();

  return buffer;
}

function createPipeline(
  device: GPUDevice,
  canvasFormat: GPUTextureFormat,
  depthTextureFormat: GPUTextureFormat,
  bindGroupLayout: GPUBindGroupLayout,
  shaderSource: string
): GPURenderPipeline {
  return device.createRenderPipeline({
    label: "terrain render pipeline",
    layout: device.createPipelineLayout({
      bindGroupLayouts: [bindGroupLayout]
    }),
    vertex: {
      module: device.createShaderModule({ code: shaderSource }),
      entryPoint: "vertexMain",
      buffers: [
        {
          arrayStride: FLOATS_PER_VERTEX * BYTES_PER_FLOAT,
          attributes: [
            { shaderLocation: 0, offset: 0, format: "float32x3" },
            { shaderLocation: 1, offset: 3 * BYTES_PER_FLOAT, format: "float32x3" },
            { shaderLocation: 2, offset: 6 * BYTES_PER_FLOAT, format: "float32" }
          ]
        }
      ]
    },
    fragment: {
      module: device.createShaderModule({ code: shaderSource }),
      entryPoint: "fragmentMain",
      targets: [{ format: canvasFormat }]
    },
    primitive: {
      topology: "triangle-list",
      cullMode: "back"
    },
    depthStencil: {
      format: depthTextureFormat,
      depthWriteEnabled: true,
      depthCompare: "less"
    }
  });
}

async function loadShaderSource(path: string): Promise<string> {
  const response = await fetch(path);
  if (!response.ok) {
    throw new Error(`Could not load shader: ${path} (${response.status})`);
  }

  return response.text();
}

function createDepthTexture(
  device: GPUDevice,
  canvas: HTMLCanvasElement,
  format: GPUTextureFormat
): GPUTexture {
  return device.createTexture({
    label: "terrain depth texture",
    size: [canvas.width, canvas.height],
    format,
    usage: GPUTextureUsage.RENDER_ATTACHMENT
  });
}
