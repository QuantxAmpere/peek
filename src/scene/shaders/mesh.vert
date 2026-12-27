#version 440

layout(location = 0) in vec3 position;
layout(location = 1) in uint packedNormal;
layout(location = 2) in vec4 color;  // blue, green, red; no alpha: the model has none of its own

layout(location = 0) out vec3 world;
layout(location = 1) out vec3 normal;
layout(location = 2) out vec4 tint;
layout(location = 3) out vec3 corner;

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

vec3 unpackNormal(uint value) {
  vec2 folded = (vec2(float(value & 0xffffu), float(value >> 16)) - 32768.0) / 32767.0;
  vec3 result = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
  float under = max(-result.z, 0.0);
  result.xy -= under * vec2(result.x < 0.0 ? -1.0 : 1.0, result.y < 0.0 ? -1.0 : 1.0);
  return normalize(result);
}

void main() {
  world = position;
  normal = unpackNormal(packedNormal);
  tint = color.bgra;
  int which = gl_VertexIndex % 3;
  corner = vec3(which == 0, which == 1, which == 2);
  gl_Position = scene.matrix * vec4(position, 1.0);
}
