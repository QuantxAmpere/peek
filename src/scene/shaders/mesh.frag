#version 440

layout(location = 0) in vec3 world;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 tint;
layout(location = 3) in vec3 corner;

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

// How much of this pixel is an edge of a triangle. Where the triangles are only a few pixels large, their edges would cover
// everything, so they fade.
float edge() {
  vec3 perPixel = fwidth(corner);
  vec3 near = smoothstep(vec3(0.5), vec3(1.5), corner / max(perPixel, vec3(1e-6)));
  float size = 1.0 / max(max(perPixel.x, perPixel.y), max(perPixel.z, 1e-6));
  return (1.0 - min(near.x, min(near.y, near.z))) * smoothstep(1.5, 8.0, size);
}

void main() {
  // The plane that rises through the model: only edges above it, and a glow right below.
  float over = (world.z - scene.look.x) / scene.look.y;
  float edges = edge();
  if (over > 1.0 || (over > 0.0 && edges < 0.35)) discard;

  vec3 view = normalize(scene.eye.xyz - world);
  vec3 n = normalize(normal);
  if (dot(n, view) < 0.0) n = -n;
  float sky = 0.5 + 0.5 * n.z;
  float key = max(dot(n, scene.key.xyz), 0.0);
  float shine = pow(max(dot(n, normalize(scene.key.xyz + view)), 0.0), 32.0);
  float amount = 0.16 + 0.24 * sky + 0.5 * key;

  vec3 own = tint.rgb * (0.35 + 0.85 * amount);
  vec3 neutral = mix(scene.dark.rgb, scene.light.rgb, amount);
  vec3 color = mix(neutral, own, tint.a);
  color = mix(color, scene.light.rgb, shine * 0.18);
  color = mix(color, scene.accent.rgb, pow(1.0 - max(dot(n, view), 0.0), 4.0) * 0.45);

  color = mix(color, scene.dark.rgb, edges * scene.look.z * 0.75);
  color = mix(color, scene.accent.rgb, over > 0.0 ? 1.0 - over * 0.5 : exp(over * 3.0) * step(-6.0, over));
  result = vec4(color, 1.0);
}
