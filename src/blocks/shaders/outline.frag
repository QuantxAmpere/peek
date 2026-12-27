#version 440

layout(location = 0) in vec2 place;
layout(location = 1) in vec2 at;
layout(location = 2) in vec2 box;
layout(location = 3) in float turn;

layout(location = 0) out vec4 color;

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
  // How far inside of the box, with slightly round corners.
  const float radius = 2.0;
  vec2 fromCorner = abs(at - box * 0.5) - box * 0.5 + radius;
  float outside = length(max(fromCorner, 0.0)) + min(max(fromCorner.x, fromCorner.y), 0.0) - radius;
  float inside = clamp(0.5 - outside, 0.0, 1.0);
  float isEdge = clamp(outside + 1.5, 0.0, 1.0);
  color = mix(fill, edge, isEdge) * inside;

  // The light comes from the left and leaves on the right.
  if (sheen >= 0.0) {
    float distance = (place.x + place.y * 0.3) / width - (sheen * 1.8 - 0.4);
    color *= 1.0 + 0.8 * exp(-distance * distance * 40.0);
  }
  // One box after the other leaves.
  float start = turn * 0.6;
  color *= (1.0 - smoothstep(start, start + 0.4, progress)) * opacity;
}
