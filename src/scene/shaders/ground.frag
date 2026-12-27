#version 440

layout(location = 0) in vec2 place;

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
}
scene;

// Lines of a constant width on the screen. They fade before there are more of them than pixels.
float lines(vec2 at, float distance, float width) {
  vec2 inSteps = at / distance;
  vec2 perPixel = max(fwidth(inSteps), vec2(1e-6));
  vec2 away = abs(fract(inSteps - 0.5) - 0.5) / perPixel;
  vec2 each = (1.0 - smoothstep(width * 0.5, width * 0.5 + 1.0, away)) * (1.0 - smoothstep(0.08, 0.35, perPixel));
  return max(each.x, each.y);
}

void main() {
  float away = length(place - scene.center.xy) / scene.center.w;
  float strength = max(lines(place, scene.ground.y, 0.6) * 0.55, lines(place, scene.ground.y * 10.0, 1.6));
  strength *= exp(-away * away * 0.16) * (1.0 - smoothstep(5.0, 6.0, away));

  // A ring that runs outward while the model is being read.
  float ring = scene.ground.z < 0.0 ? 0.0 : exp(-abs(away - scene.ground.z * 4.0) * 5.0) * (1.0 - scene.ground.z);
  vec3 color = mix(scene.line.rgb, scene.accent.rgb, ring);
  float alpha = max(strength, ring * strength * 2.0) * scene.ground.w;
  result = vec4(color * alpha, alpha);
}
