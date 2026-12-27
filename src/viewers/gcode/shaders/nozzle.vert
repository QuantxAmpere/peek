#version 440

// The tip of the printer: a cone with a cylinder on top. No buffers, everything follows from the index.

layout(location = 0) out vec3 world;
layout(location = 1) out vec3 normal;

layout(std140, binding = 0) uniform Scene {
  mat4 matrix;
  vec4 eye;
  vec4 key;
  vec4 dark;
  vec4 light;
  vec4 accent;
  vec4 line;
  vec4 center;
  vec4 ground;
  vec4 look;
  vec4 bed;
  vec4 drawn;
}
scene;

layout(std140, binding = 1) uniform Print {
  vec4 time;    // now, real seconds per second of the print, real seconds since it stopped, how much young lines glow
  vec4 layers;  // begin of the lowest one, begin of the upper one, how much darker those in between are
  vec4 show;    // bits of the types that are hidden, change between two palettes, travel moves
  vec4 nozzle;  // its place, and how visible it is
  vec4 hot;     // the color of plastic that is still warm
  vec4 view;    // the background, and the size of a pixel at a distance of 1
}
print;

const int kSides = 28;
// Radius and height of the rings, in the unit of the nozzle.
const vec2 kRings[4] = vec2[4](vec2(0.09, 0.0), vec2(0.55, 0.95), vec2(0.55, 1.7), vec2(0.0, 1.7));

void main() {
  int ring = gl_VertexIndex / (kSides * 6);
  int corner = gl_VertexIndex % 6;
  int side = gl_VertexIndex % (kSides * 6) / 6 + (corner == 1 || corner == 2 || corner == 4 ? 1 : 0);
  vec2 profile = kRings[ring + (corner == 2 || corner == 3 || corner == 4 ? 1 : 0)];
  float angle = float(side) / float(kSides) * 6.2831853;
  vec2 around = vec2(cos(angle), sin(angle));
  vec2 slope = kRings[ring + 1] - kRings[ring];
  normal = normalize(vec3(around * slope.y, -slope.x));
  float size = scene.center.w * 0.07;
  world = print.nozzle.xyz + vec3(around * profile.x, profile.y) * size;
  gl_Position = scene.matrix * vec4(world, 1.0);
}
