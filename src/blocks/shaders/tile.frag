#version 440

layout(location = 0) in vec2 at;
layout(location = 0) out vec4 color;

layout(std140, binding = 0) uniform buf {
  mat4 matrix;
  mat4 colors;
  float opacity;
};
layout(binding = 1) uniform sampler2D picture;

void main() {
  vec4 seen = texture(picture, at);
  // Colors are multiplied by their alpha in textures, but the matrix is made for those of the file.
  vec3 plain = seen.a > 0.0 ? seen.rgb / seen.a : vec3(0.0);
  plain = clamp((colors * vec4(plain, 1.0)).rgb, 0.0, 1.0);
  color = vec4(plain * seen.a, seen.a) * opacity;
}
