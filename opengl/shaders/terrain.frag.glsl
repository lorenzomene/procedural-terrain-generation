#version 450 core

in vec3 vertexNormal;
in float vertexHeight;

out vec4 color;

void main() {
  vec3 lightDirection = normalize(vec3(0.35, 0.8, 0.45));
  float diffuse = max(dot(normalize(vertexNormal), lightDirection), 0.0);
  float shade = 0.35 + diffuse * 0.65;

  vec3 low = vec3(0.12);
  vec3 mid = vec3(0.38);
  vec3 high = vec3(0.70);
  vec3 snow = vec3(0.96);
  float height01 = clamp((vertexHeight + 2.2) / 5.0, 0.0, 1.0);
  vec3 baseA = mix(low, mid, smoothstep(0.15, 0.55, height01));
  vec3 baseB = mix(baseA, high, smoothstep(0.5, 0.78, height01));
  vec3 baseColor = mix(baseB, snow, smoothstep(0.78, 1.0, height01));

  color = vec4(baseColor * shade, 1.0);
}
