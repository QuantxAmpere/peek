#version 440

layout(location = 0) in vec3 world;
layout(location = 1) in vec3 normal;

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
  vec3 n = normalize(normal);
  vec3 view = normalize(scene.eye.xyz - world);
  if (dot(n, view) < 0.0) n = -n;
  float amount = 0.2 + 0.25 * (0.5 + 0.5 * n.z) + 0.4 * max(dot(n, scene.key.xyz), 0.0);
  vec3 color = mix(scene.dark.rgb, scene.light.rgb, amount);
  color += scene.light.rgb * pow(max(dot(n, normalize(scene.key.xyz + view)), 0.0), 50.0) * 0.5;
  // Hot at the tip.
  float height = (world.z - print.nozzle.z) / (scene.center.w * 0.07);
  color = mix(color, print.hot.rgb, exp(-height * 5.0) * 0.8);
  float alpha = print.nozzle.w;
  result = vec4(color * alpha, alpha);
}
