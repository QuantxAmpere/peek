#version 440

layout(location = 0) in vec2 place;
layout(location = 1) in float glow;

layout(location = 0) out vec4 result;

layout(std140, binding = 0) uniform Scene {
  mat4 matrix;
  vec4 eye;
  vec4 key;  // where the light comes from
  vec4 dark;
  vec4 light;
  vec4 accent;
  vec4 line;
  vec4 center;  // of the model, and its radius
  vec4 ground;  // height, distance of the lines, sweep, opacity
  vec4 look;    // height of the reveal, its band, how much wireframe
  vec4 bed;     // left, front, right, back of a printer's bed, or all 0
  vec4 drawn;   // how much of the bed is there already
}
scene;

layout(std140, binding = 1) uniform Sketch {
  vec4 edges;  // width and height of the view, width of a line, opacity
  vec4 cloud;  // size of a point, opacity, how far they have settled
  vec4 scan;   // height, width of the band
}
sketch;

void main() {
  float inside = 1.0 - smoothstep(0.35, 1.0, length(place));
  result = vec4(scene.accent.rgb, 1.0) * inside * mix(0.6, 1.0, glow) * sketch.cloud.y;
}
