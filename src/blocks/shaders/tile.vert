#version 440

layout(location = 0) in vec2 position;
layout(location = 1) in vec2 inTexture;

layout(location = 0) out vec2 at;

layout(std140, binding = 0) uniform buf {
  mat4 matrix;
  mat4 colors;
  float opacity;
};

void main() {
  at = inTexture;
  gl_Position = matrix * vec4(position, 0.0, 1.0);
}
