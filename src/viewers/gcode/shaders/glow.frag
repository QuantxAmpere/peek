#version 440

layout(location = 0) in vec2 at;

layout(location = 0) out vec4 result;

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
  float away = dot(at, at);
  float strength = (exp(-away * 5.0) * 0.4 + exp(-away * 60.0) * 0.9) * (1.0 - smoothstep(0.7, 1.0, away));
  result = vec4(print.hot.rgb * strength * print.nozzle.w, 0.0);
}
