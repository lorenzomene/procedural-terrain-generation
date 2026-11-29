#version 450 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in float height;

uniform mat4 viewProjection;

out vec3 vertexNormal;
out float vertexHeight;

void main() {
  gl_Position = viewProjection * vec4(position, 1.0);
  vertexNormal = normal;
  vertexHeight = height;
}
