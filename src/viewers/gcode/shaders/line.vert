#version 440

// One line of plastic. Of its four sides only the two that can be seen are drawn, and the end that is nearer.

layout(location = 0) in vec3 from;
layout(location = 1) in vec3 to;
layout(location = 2) in vec2 size;  // whole numbers, in 1/1000 mm
layout(location = 3) in vec2 time;  // begin and duration
layout(location = 4) in vec4 look;

layout(location = 0) out vec3 world;
layout(location = 1) out vec3 normal;
layout(location = 2) flat out vec3 color;
layout(location = 3) out float heat;
layout(location = 4) flat out vec3 along;
layout(location = 5) flat out vec4 broad;  // the way that the line faces as a whole, and how well it can be told from the next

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

layout(binding = 2) uniform sampler2D palettes;

void main() {
  float elapsed = print.time.x - time.x;
  uint type = uint(look.r * 255.0 + 0.5);
  bool isHidden = elapsed <= 0.0 || time.x < print.layers.x || ((uint(print.show.x) >> type) & 1u) != 0u;
  float done = clamp(elapsed / max(time.y, 1e-6), 0.0, 1.0);
  vec3 end = mix(from, to, done);
  vec3 way = end - from;
  float len = length(way);
  if (isHidden || len < 1e-6) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    world = normal = color = along = vec3(0.0);
    broad = vec4(0.0);
    heat = 0.0;
    return;
  }
  vec3 dir = way / len;
  vec3 side = abs(dir.z) > 0.999 ? vec3(1.0, 0.0, 0.0) : normalize(vec3(dir.y, -dir.x, 0.0));
  vec3 up = cross(side, dir);
  // Lines overlap at their ends, so that corners are round and closed. Far away they never get thinner than a pixel.
  float pixel = distance(scene.eye.xyz, from) * print.view.w;
  float width = max(size.x * 0.0005, pixel * 0.5);
  float height = max(size.y * 0.0005, pixel * 0.35);
  float over = min(width, len) * 0.4;
  vec3 a = from - dir * over;
  vec3 b = end + dir * (done < 1.0 ? 0.0 : over);

  vec3 toEye = scene.eye.xyz - (a + b) * 0.5;
  side = dot(toEye, side) < 0.0 ? -side : side;
  up = dot(toEye, up) < 0.0 ? -up : up;
  // Around it: three corners belong to the two sides that face the eye, and the fourth to the end.
  bool isSteep = dot(toEye, side) * height > dot(toEye, up) * width;
  int which = gl_VertexIndex & 3;
  bool isFar = gl_VertexIndex >= 4;
  vec3 out0 = isSteep ? -up : -side;
  vec3 out1 = isSteep ? side : up;
  vec3 out2 = isSteep ? up : side;
  normal = which == 0 ? out0 : which == 1 ? out1 : which == 2 ? out2 : -out1;
  bool isAlongSide = isSteep == (which == 1 || which == 3);
  vec3 center = (dot(scene.eye.xyz - (a + b) * 0.5, dir) > 0.0) == isFar ? a : b;
  world = center + normal * (isAlongSide ? width : height);
  along = dir;
  vec3 seen = side * dot(toEye, side) * height + up * dot(toEye, up) * width;
  broad = vec4(normalize(seen + dir * 1e-6), smoothstep(0.6, 2.4, size.y * 0.001 / pixel));

  vec3 before = texelFetch(palettes, ivec2(int(look.g * 255.0 + 0.5), 0), 0).rgb;
  vec3 now = texelFetch(palettes, ivec2(int(look.b * 255.0 + 0.5), 1), 0).rgb;
  color = mix(before, now, print.show.y);
  if (time.x < print.layers.y) color = mix(color, print.view.rgb, print.layers.z);

  // How long ago this was laid, in real seconds.
  float laid = center == a ? time.x : time.x + time.y * done;
  float age = max(print.time.x - laid, 0.0) * print.time.y + print.time.z;
  heat = print.time.w * exp(-age * 3.0);
  gl_Position = scene.matrix * vec4(world, 1.0);
}
