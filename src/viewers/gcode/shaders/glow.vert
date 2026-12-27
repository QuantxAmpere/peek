#version 440

// A soft light around the tip, always turned to the eye.

layout(location = 0) out vec2 at;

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

void main() {
  at = vec2((gl_VertexIndex & 1) * 2 - 1, (gl_VertexIndex >> 1) * 2 - 1);
  vec3 ahead = normalize(scene.eye.xyz - print.nozzle.xyz);
  vec3 side = normalize(cross(vec3(0.0, 0.0, 1.0), ahead));
  vec3 up = cross(ahead, side);
  float size = scene.center.w * 0.22;
  gl_Position = scene.matrix * vec4(print.nozzle.xyz + (side * at.x + up * at.y) * size, 1.0);
}
