struct Parameters {
  gridSize: u32,
  vertexCountPerSide: u32,
  octaves: u32,
  padding0: u32,
  worldSpacing: f32,
  noiseScale: f32,
  heightScale: f32,
  padding1: f32,
};


@group(0) @binding(0) var<uniform> parameters: Parameters;

@group(0) @binding(1) var<storage, read> permutation: array<u32>;

@group(0) @binding(2) var<storage, read_write> heights: array<f32>;

fn fade(value: f32) -> f32 {
  return value * value * value * (value * (value * 6.0 - 15.0) + 10.0);
}

fn gradient(hash: u32, x: f32, y: f32) -> f32 {
  switch (hash & 7u) {
    case 0u: { return x + y; }
    case 1u: { return -x + y; }
    case 2u: { return x - y; }
    case 3u: { return -x - y; }
    case 4u: { return x; }
    case 5u: { return -x; }
    case 6u: { return y; }
    default: { return -y; }
  }
}

fn perlin2(x: f32, y: f32) -> f32 {
  let floorX = floor(x);
  let floorY = floor(y);
  let xi = u32(floorX) & 255u;
  let yi = u32(floorY) & 255u;
  let xf = x - floorX;
  let yf = y - floorY;

  let topRight = permutation[permutation[xi + 1u] + yi + 1u];
  let topLeft = permutation[permutation[xi] + yi + 1u];
  let bottomRight = permutation[permutation[xi + 1u] + yi];
  let bottomLeft = permutation[permutation[xi] + yi];
  let u = fade(xf);
  let v = fade(yf);
  let bottom = mix(gradient(bottomLeft, xf, yf), gradient(bottomRight, xf - 1.0, yf), u);

  let top = mix(gradient(topLeft, xf, yf - 1.0), gradient(topRight, xf - 1.0, yf - 1.0), u);

  return mix(bottom, top, v);
}

fn fbm2(x: f32, y: f32) -> f32 {
  var value = 0.0;
  var amplitude = 1.0;
  var frequency = 1.0;
  var maxAmplitude = 0.0;

  for (var octave = 0u; octave < parameters.octaves; octave++) {
    value += perlin2(x * frequency, y * frequency) * amplitude;
    maxAmplitude += amplitude;
    amplitude *= 0.5;
    frequency *= 2.0;
  }

  return value / maxAmplitude;
}

@compute @workgroup_size(8, 8)
fn main(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= parameters.vertexCountPerSide || id.y >= parameters.vertexCountPerSide) {
    return;
  }

  let nx = f32(id.x) * parameters.worldSpacing * parameters.noiseScale;
  let nz = f32(id.y) * parameters.worldSpacing * parameters.noiseScale;
  let noise = fbm2(nx, nz);
  heights[id.y * parameters.vertexCountPerSide + id.x] = noise * parameters.heightScale;
}
