function smoothstep(t: number): number {
  return t * t * t * (t * (t * 6 - 15) + 10);
}

function lerp(a: number, b: number, t: number): number {
  return a + (b - a) * t;
}

type Vec2 = [number, number];

function chooseGradientDirection(hash: number): Vec2 {
  switch (hash & 7) {
    case 0:
      return [1, 1];
    case 1:
      return [-1, 1];
    case 2:
      return [1, -1];
    case 3:
      return [-1, -1];
    case 4:
      return [1, 0];
    case 5:
      return [-1, 0];
    case 6:
      return [0, 1];
    default:
      return [0, -1];
  }
}

function dot(a: Vec2, b: Vec2): number {
  return a[0] * b[0] + a[1] * b[1];
}

function gradient(hash: number, x: number, y: number): number {
  const direction = chooseGradientDirection(hash);

  const distance: Vec2 = [x, y];

  return dot(direction, distance);
}

export function perlin2(x: number, y: number, hash: Uint8Array): number {
  const xi = Math.floor(x) & 255;
  const yi = Math.floor(y) & 255;

  const xf = x - Math.floor(x);
  const yf = y - Math.floor(y);

  const topRight = hash[hash[xi + 1] + yi + 1];
  const topLeft = hash[hash[xi] + yi + 1];
  const bottomRight = hash[hash[xi + 1] + yi];
  const bottomLeft = hash[hash[xi] + yi];

  const u = smoothstep(xf);
  const v = smoothstep(yf);

  const bottom = lerp(
    gradient(bottomLeft, xf, yf),
    gradient(bottomRight, xf - 1, yf),
    u
  );

  const top = lerp(
    gradient(topLeft, xf, yf - 1),
    gradient(topRight, xf - 1, yf - 1),
    u
  );

  return lerp(bottom, top, v);
}

export function fbm2(
  x: number,
  y: number,
  hash: Uint8Array,
  octaves = 5,
  lacunarity = 2,
  persistence = 0.5
): number {
  let value = 0;
  let amplitude = 1;
  let frequency = 1;
  let maxAmplitude = 0;

  for (let octave = 0; octave < octaves; octave++) {
    value += perlin2(x * frequency, y * frequency, hash) * amplitude;
    maxAmplitude += amplitude;
    amplitude *= persistence;
    frequency *= lacunarity;
  }

  return value / maxAmplitude;
}
