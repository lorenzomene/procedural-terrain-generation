struct Uniforms {
  viewProjection: mat4x4f,
};

struct VertexInput {
  @location(0) position: vec3f,
  @location(1) normal: vec3f,
  @location(2) height: f32,
};

struct VertexOutput {
  @builtin(position) clipPosition: vec4f,
  @location(0) normal: vec3f,
  @location(1) height: f32,
};

@group(0) @binding(0) var<uniform> uniforms: Uniforms;


@vertex
fn vertexMain(input: VertexInput) -> VertexOutput {
  var output: VertexOutput;
  output.clipPosition = uniforms.viewProjection * vec4f(input.position, 1.0);
  output.normal = input.normal;
  output.height = input.height;
  return output;
}

@fragment
fn fragmentMain(input: VertexOutput) -> @location(0) vec4f {
  let lightDirection = normalize(vec3f(0.35, 0.8, 0.45));
  let diffuse = max(dot(normalize(input.normal), lightDirection), 0.0);
  let shade = 0.35 + diffuse * 0.65;


  let low = vec3f(0.12, 0.12, 0.12);
  let mid = vec3f(0.38, 0.38, 0.38);
  let high = vec3f(0.70, 0.70, 0.70);
  let snow = vec3f(0.96, 0.96, 0.96);

  let height01 = clamp((input.height + 2.2) / 5.0, 0.0, 1.0);
  let baseA = mix(low, mid, smoothstep(0.15, 0.55, height01));
  let baseB = mix(baseA, high, smoothstep(0.5, 0.78, height01));
  let baseColor = mix(baseB, snow, smoothstep(0.78, 1.0, height01));

  return vec4f(baseColor * shade, 1.0);
}
