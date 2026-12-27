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
}
scene;

void main() {
  place = scene.center.xy + corner * scene.center.w * 6.0;
  gl_Position = scene.matrix * vec4(place, scene.ground.x, 1.0);
}
