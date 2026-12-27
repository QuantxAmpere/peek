#version 440

layout(location = 0) in vec2 position;
layout(location = 1) in vec2 inBox;
layout(location = 2) in vec2 size;
layout(location = 3) in float order;

layout(location = 0) out vec2 place;
layout(location = 1) out vec2 at;
layout(location = 2) out vec2 box;
layout(location = 3) out float turn;

layout(std140, binding = 0) uniform buf {
  mat4 matrix;
  vec4 fill;
  vec4 edge;
  float opacity;
  float sheen;
  float progress;
  float width;
};

void main() {
  place = position;
  at = inBox;
  box = size;
  turn = order;
  gl_Position = matrix * vec4(position, 0.0, 1.0);
}
