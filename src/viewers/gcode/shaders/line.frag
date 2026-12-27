#version 440

layout(location = 0) in vec3 world;
layout(location = 1) in vec3 normal;
layout(location = 2) flat in vec3 color;
layout(location = 3) in float heat;
layout(location = 4) flat in vec3 along;
layout(location = 5) flat in vec4 broad;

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
  // Lines that are smaller than a pixel would shimmer.
  vec3 n = normalize(mix(broad.xyz, normalize(normal), 0.25 + 0.75 * broad.w));
  vec3 view = normalize(scene.eye.xyz - world);
  float facing = max(dot(n, view), 0.0);
  float key = max(dot(n, scene.key.xyz), 0.0);
  // The valleys between the lines are dark, so that each of them can be seen.
  float amount = (0.34 + 0.2 * (0.5 + 0.5 * n.z) + 0.5 * key) * mix(0.45, 1.0, smoothstep(0.0, 0.75, facing));
  // Plastic shines along the line, like hair.
  float bend = dot(along, normalize(scene.key.xyz + view));
  float shine = pow(sqrt(max(1.0 - bend * bend, 0.0)), 60.0) * key * 0.22;
  vec3 lit = color * amount + scene.light.rgb * shine;

  // The light of the nozzle.
  vec3 toNozzle = print.nozzle.xyz - world;
  float away = dot(toNozzle, toNozzle);
  float reach = scene.center.w * 0.16;
  float glow = print.nozzle.w * exp(-away / (reach * reach)) * (0.35 + 0.65 * max(dot(n, normalize(toNozzle + vec3(0.0, 0.0, 1e-4))), 0.0));
  lit += print.hot.rgb * glow * 0.8 * (color + 0.15);

  // From nearly white over orange to its own color.
  vec3 warm = mix(lit, print.hot.rgb, smoothstep(0.02, 0.45, heat));
  result = vec4(mix(warm, mix(print.hot.rgb, scene.light.rgb, 0.85), smoothstep(0.6, 1.0, heat)), 1.0);
}
