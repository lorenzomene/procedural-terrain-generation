export function createHash(seed: number): Uint8Array {
  const values = new Uint8Array(256);

  for (let i = 0; i < values.length; i++) {
    values[i] = i;
  }

  let state = seed >>> 0;
  const random = () => {
    state = (state * 1664525 + 1013904223) >>> 0;
    return state / 0xffffffff;
  };

  for (let i = values.length - 1; i > 0; i--) {
    const j = Math.floor(random() * (i + 1));
    const temp = values[i];
    values[i] = values[j];
    values[j] = temp;
  }

  const hash = new Uint8Array(512);
  for (let i = 0; i < hash.length; i++) {
    hash[i] = values[i & 255];
  }

  return hash;
}
