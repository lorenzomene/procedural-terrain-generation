import { createOrbitCamera } from "./camera.js";
import { multiplyMatrices, perspective } from "./math.js";
import {
  type TerrainGenerationTimings,
  type TerrainGenerator
} from "./terrain.js";
import { sequentialTerrainGenerator } from "./sequential/terrain.js";
import { createWebGpuTerrainGenerator } from "./parallel-terrain.js";
import { createWebGpuTerrainRenderer } from "./webgpu.js";

const canvas = document.querySelector<HTMLCanvasElement>("#terrain");
const status = document.querySelector<HTMLDivElement>("#status");
const fps = document.querySelector<HTMLDivElement>("#fps");
const fbmTiming = document.querySelector<HTMLSpanElement>("#timing-fbm");
const erosionTiming = document.querySelector<HTMLSpanElement>("#timing-erosion");
const meshTiming = document.querySelector<HTMLSpanElement>("#timing-mesh");
const calculationsTiming = document.querySelector<HTMLSpanElement>("#timing-calculations");
const generationTiming = document.querySelector<HTMLSpanElement>("#timing-generation");
const totalTiming = document.querySelector<HTMLSpanElement>("#timing-total");
const generateButton = document.querySelector<HTMLButtonElement>("#generate");
const terrainResolutionSelect = document.querySelector<HTMLSelectElement>("#terrain-resolution");
const octavesInput = document.querySelector<HTMLInputElement>("#octaves");
const erosionIterationsInput = document.querySelector<HTMLSelectElement>("#erosion-iterations");
const generatorModeInput = document.querySelector<HTMLSelectElement>("#generator-mode");

if (
  !canvas ||
  !status ||
  !fps ||
  !fbmTiming ||
  !erosionTiming ||
  !meshTiming ||
  !calculationsTiming ||
  !generationTiming ||
  !totalTiming ||
  !generateButton ||
  !terrainResolutionSelect ||
  !octavesInput ||
  !erosionIterationsInput ||
  !generatorModeInput
) {
  throw new Error("Missing terrain UI element.");
}

const terrainCanvas = canvas;
const statusMessage = status;
const fpsMessage = fps;
const fbmTimingMessage = fbmTiming;
const erosionTimingMessage = erosionTiming;
const meshTimingMessage = meshTiming;
const calculationsTimingMessage = calculationsTiming;
const generationTimingMessage = generationTiming;
const totalTimingMessage = totalTiming;
const terrainGenerateButton = generateButton;
const terrainResolutionControl = terrainResolutionSelect;
const terrainOctavesControl = octavesInput;
const terrainErosionIterationsControl = erosionIterationsInput;
const terrainGeneratorModeControl = generatorModeInput;

async function main(): Promise<void> {
  const renderer = await createWebGpuTerrainRenderer(terrainCanvas);
  const terrainGenerators: Record<string, TerrainGenerator> = {
    sequential: sequentialTerrainGenerator
  };
  let startupStatus = "Pronto. Clique em Gerar para criar o terreno.";
  try {
    terrainGenerators.parallel = await createWebGpuTerrainGenerator(renderer.device);
  } catch (error: unknown) {
    console.error(error);
    const parallelOption = terrainGeneratorModeControl.querySelector<HTMLOptionElement>('option[value="parallel"]');
    if (parallelOption) {
      parallelOption.disabled = true;
    }
    startupStatus = "Backend compute indisponivel; o gerador sequencial continua pronto para uso.";
  }
  const camera = createOrbitCamera();
  let lastFpsUpdate = 0;
  let frameCount = 0;
  let resolveNextTerrainRender: (() => void) | null = null;
  let rejectNextTerrainRender: ((reason?: unknown) => void) | null = null;

  const waitForNextTerrainRender = (): Promise<void> => new Promise((resolve, reject) => {
    resolveNextTerrainRender = resolve;
    rejectNextTerrainRender = reject;
  });

  let isDragging = false;
  let previousPointerX = 0;
  let previousPointerY = 0;

  terrainCanvas.addEventListener("pointerdown", (event) => {
    isDragging = true;
    previousPointerX = event.clientX;
    previousPointerY = event.clientY;
    terrainCanvas.setPointerCapture(event.pointerId);
  });

  terrainCanvas.addEventListener("pointermove", (event) => {
    if (!isDragging) {
      return;
    }

    camera.rotate(event.clientX - previousPointerX, event.clientY - previousPointerY);
    previousPointerX = event.clientX;
    previousPointerY = event.clientY;
  });

  const stopDragging = (event: PointerEvent) => {
    isDragging = false;
    if (terrainCanvas.hasPointerCapture(event.pointerId)) {
      terrainCanvas.releasePointerCapture(event.pointerId);
    }
  };

  terrainCanvas.addEventListener("pointerup", stopDragging);
  terrainCanvas.addEventListener("pointercancel", stopDragging);
  terrainCanvas.addEventListener("wheel", (event) => {
    event.preventDefault();
    camera.zoom(event.deltaY);
  }, { passive: false });

  const generate = async () => {
    const totalStartedAt = performance.now();
    const resolution = Number(terrainResolutionControl.value);
    const octaves = Math.max(2, Math.min(8, Math.trunc(Number(terrainOctavesControl.value))));
    const erosionIterations = Math.max(0, Math.min(100, Math.trunc(Number(terrainErosionIterationsControl.value))));
    const terrainGenerator = terrainGenerators[terrainGeneratorModeControl.value];
    if (!terrainGenerator) {
      throw new Error("Backend de geracao desconhecido.");
    }
    const backendDescription = terrainGenerator.mode === "parallel"
      ? "fBM e erosao paralelos na GPU"
      : "fBM e erosao sequenciais na CPU";
    terrainGenerateButton.disabled = true;
    terrainResolutionControl.disabled = true;
    terrainOctavesControl.disabled = true;
    terrainErosionIterationsControl.disabled = true;
    terrainGeneratorModeControl.disabled = true;
    resetTimingMessages();
    terrainOctavesControl.value = String(octaves);
    terrainErosionIterationsControl.value = String(erosionIterations);
    statusMessage.textContent = `Gerando ${resolution}x${resolution} celulas: ${backendDescription}...`;

    try {
      await waitForAnimationFrame();
      const result = await terrainGenerator.generate({
        gridSize: resolution,
        octaves,
        erosionIterations
      });

      updateCalculationTimingMessages(result.timings);
      renderer.setMesh(result.mesh);

      await waitForNextTerrainRender();
      const totalMs = performance.now() - totalStartedAt;
      totalTimingMessage.textContent = formatDuration(totalMs);
      statusMessage.textContent = `Terreno ${resolution}x${resolution} gerado com ${backendDescription}, ${octaves} oitavas e ${erosionIterations} iteracoes de erosao.`;
    } catch (error: unknown) {
      console.error(error);
      statusMessage.textContent = error instanceof Error
        ? error.message
        : "Falha ao gerar ou renderizar o terreno.";
    } finally {
      terrainGenerateButton.disabled = false;
      terrainResolutionControl.disabled = false;
      terrainOctavesControl.disabled = false;
      terrainErosionIterationsControl.disabled = false;
      terrainGeneratorModeControl.disabled = false;
    }
  };

  const resize = () => {
    const devicePixelRatio = window.devicePixelRatio || 1;
    terrainCanvas.width = Math.max(1, Math.floor(terrainCanvas.clientWidth * devicePixelRatio));
    terrainCanvas.height = Math.max(1, Math.floor(terrainCanvas.clientHeight * devicePixelRatio));
    renderer.resize();
  };

  const frame = (timeMs: number) => {
    frameCount++;
    if (timeMs - lastFpsUpdate >= 500) {
      const elapsed = timeMs - lastFpsUpdate;
      const currentFps = (frameCount * 1000) / elapsed;
      fpsMessage.textContent = `FPS: ${currentFps.toFixed(0)}`;
      frameCount = 0;
      lastFpsUpdate = timeMs;
    }

    const aspect = terrainCanvas.width / terrainCanvas.height;
    const farPlane = Math.max(100, camera.getDistance() * 2);
    const projection = perspective((55 * Math.PI) / 180, aspect, 0.1, farPlane);

    const view = camera.getViewMatrix();
    const viewProjection = multiplyMatrices(projection, view);

    renderer.render(viewProjection);
    if (resolveNextTerrainRender) {
      const resolve = resolveNextTerrainRender;
      const reject = rejectNextTerrainRender;
      resolveNextTerrainRender = null;
      rejectNextTerrainRender = null;
      renderer.waitForSubmittedWork().then(resolve, reject);
    }
    requestAnimationFrame(frame);
  };

  resize();
  window.addEventListener("resize", resize);
  terrainGenerateButton.addEventListener("click", () => {
    void generate();
  });
  statusMessage.textContent = startupStatus;
  requestAnimationFrame(frame);
}

main().catch((error: unknown) => {
  console.error(error);
  statusMessage.textContent = error instanceof Error ? error.message : "Unexpected error while starting WebGPU.";
});

function waitForAnimationFrame(): Promise<void> {
  return new Promise((resolve) => window.requestAnimationFrame(() => resolve()));
}

function resetTimingMessages(): void {
  fbmTimingMessage.textContent = "--";
  erosionTimingMessage.textContent = "--";
  meshTimingMessage.textContent = "--";
  calculationsTimingMessage.textContent = "--";
  generationTimingMessage.textContent = "--";
  totalTimingMessage.textContent = "--";
}

function updateCalculationTimingMessages(timings: TerrainGenerationTimings): void {
  fbmTimingMessage.textContent = formatDuration(timings.fbmMs);
  erosionTimingMessage.textContent = formatDuration(timings.erosionMs);
  meshTimingMessage.textContent = formatDuration(timings.meshMs);
  calculationsTimingMessage.textContent = formatDuration(timings.calculationsMs);
  generationTimingMessage.textContent = formatDuration(timings.generationMs);
}

function formatDuration(milliseconds: number): string {
  if (milliseconds < 1000) {
    return `${milliseconds.toFixed(2)} ms`;
  }

  return `${(milliseconds / 1000).toFixed(2)} s`;
}
