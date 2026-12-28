#version 440

// A line from one point to another, as wide on the screen wherever it is.
layout(location = 0) in vec3 from;
layout(location = 1) in vec3 to;

layout(location = 0) out float height;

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

layout(std140, binding = 1) uniform Sketch {
  vec4 edges;  // width and height of the view, width of a line, opacity
  vec4 cloud;  // size of a point, opacity, how far they have settled
  vec4 scan;   // height, width of the band
}
sketch;

// A little nearer than the surface that the edge belongs to.
vec4 project(vec3 point) { return scene.matrix * vec4(mix(point, scene.eye.xyz, 0.0012), 1.0); }

void main() {
  height = from.z;
  vec4 a = project(from);
  vec4 b = project(to);
  // What is behind the eye has no place on the screen.
  float nearest = scene.center.w * 1e-4;
  if (a.w < nearest && b.w < nearest) {
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
    return;
  }
  if (a.w < nearest) a = mix(a, b, (nearest - a.w) / (b.w - a.w));
  if (b.w < nearest) b = mix(b, a, (nearest - b.w) / (a.w - b.w));

  vec2 along = (b.xy / b.w - a.xy / a.w) * sketch.edges.xy;
  float size = length(along);
  along = size > 1e-4 ? along / size : vec2(1.0, 0.0);
  vec2 across = vec2(-along.y, along.x);
  bool isEnd = (gl_VertexIndex & 2) != 0;
  float side = (gl_VertexIndex & 1) != 0 ? 1.0 : -1.0;
  vec4 at = isEnd ? b : a;
  // Half a pixel longer, so that there are no gaps where two of them meet.
  vec2 offset = across * side * sketch.edges.z * 0.5 + along * (isEnd ? 0.5 : -0.5);
  at.xy += offset * 2.0 / sketch.edges.xy * at.w;
  gl_Position = at;
  height = isEnd ? to.z : from.z;
}
