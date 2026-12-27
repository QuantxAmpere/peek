#version 440

layout(location = 0) in vec2 corner;  // -1 to 1

layout(location = 0) out vec2 place;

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

void main() {
  place = scene.center.xy + corner * scene.center.w * 6.0;
  if (scene.bed.z > scene.bed.x) {
    vec2 margin = (scene.bed.zw - scene.bed.xy) * 0.02;
    place = mix(scene.bed.xy - margin, scene.bed.zw + margin, corner * 0.5 + 0.5);
  }
  gl_Position = scene.matrix * vec4(place, scene.ground.x, 1.0);
}
