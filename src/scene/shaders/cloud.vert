#version 440

// A round point that goes from one place to another.
layout(location = 0) in vec3 from;
layout(location = 1) in vec3 to;

layout(location = 0) out vec2 place;  // in the point, -1 to 1
layout(location = 1) out float glow;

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
  place = vec2((gl_VertexIndex & 1) != 0 ? 1.0 : -1.0, (gl_VertexIndex & 2) != 0 ? 1.0 : -1.0);
  // Not all of them start at the same moment.
  float delay = fract(dot(from, vec3(0.1031, 0.1130, 0.1377)) * 7.0) * 0.35;
  float way = smoothstep(delay, delay + 0.65, sketch.cloud.z);
  vec3 world = mix(from, to, way);
  float away = abs(world.z - sketch.scan.x) / sketch.scan.y;
  glow = exp(-away * away * 2.0);
  gl_Position = scene.matrix * vec4(world, 1.0);
  gl_Position.xy += place * sketch.cloud.x * (1.0 + glow) / sketch.edges.xy * gl_Position.w;
}
