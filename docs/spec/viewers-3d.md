# Viewers: 3D

What they share is in `src/mesh` (the data, without anything that shows it; `peek-worker` uses it too) and `src/scene` (camera,
ground, light, mouse and keys).

## Meshes

`stl`; through `peek-worker`: `3mf` with our own reader, and `obj ply gltf glb fbx dae off amf` with assimp. All become the same
**mesh**:

```cpp
struct Mesh {
  std::shared_ptr<const void> memory;    // what the spans point to: arrays, or a mapped file
  std::span<const MeshVertex> vertices;  // three for every triangle: position (3 floats), normal (32 bits)
  std::span<const QRgb> colors;          // one for every vertex, or none at all
  std::span<const QVector3D> edges;      // pairs; STEP only
  std::span<const MeshEdge> curves;      // STEP only: which pairs are one edge, its length, and the diameter of a circle
  std::span<const MeshFace> faces;       // STEP only: which triangles belong to it, and the diameter of a cylinder
  Bounds bounds;
  double surface, volume;
  bool isClosed;
  int64_t parts;
};
```

No indices: with three corners of its own for every triangle, the shader can draw the wireframe without help.

- STL: read in parts on up to 8 threads. Not mapped into memory, because a program that exports the file again would crash peek. It
  is binary if the size is `84 + 50 * count`, whatever the first bytes say; otherwise ASCII with `std::from_chars`. Normals in the
  file are often wrong, so compute them.
- `MeshMeasure` adds up bounds, surface and volume. It finds open edges without a table: every edge has a random-looking number
  that depends on its two ends, and all of them together are 0 with XOR if each edge occurs an even number of times.
- 3MF: `ThreeMfReader`, because assimp does not know objects in files of their own, which OrcaSlicer and Bambu Studio write. The
  colors of the filaments are used, parts that only change settings (modifiers, support blockers) are left out.
- Formats without a unit: millimeters. 3MF, AMF, glTF, FBX and Collada say theirs; the last three have Y up and are turned.
- Colors of vertices and materials are used. Textures only give each corner its color; real textures would be a next step.
- The worker writes a **mesh file**: magic `PKMESH3\n`, sizes, then the arrays as they are in memory, each aligned to 16. The
  daemon maps it and checks the sizes before using it. It stays in the cache. For STEP, several such blocks are appended to one
  stream file while the work goes on, and the finished mesh is written at the end.

### Drawing

`MeshItem` (`QQuickRhiItem`, 4 samples per pixel).

- Light: hemisphere, one key light that moves with the camera, a thin rim in `accent`. Every shade of a model without colors lies
  between `background` and `text`. Both sides are lit.
- Edges in `accent` for STEP. Wireframe (`w`) from barycentric coordinates in the fragment shader, constant width on the screen; it
  fades where triangles are only a few pixels large.
- Ground: grid with 10 mm lines, thicker every 100 mm, fading out with distance; for small and large models 1 mm, 100 mm and so
  on, which a label says. The model stands on it.
- Camera (`OrbitCamera`): perspective, 35°, starts at three quarters from the front, so near that the box around the model just
  fits. Drag rotates like a turntable (Z is up, never upside down), `shift` or middle button pans, the wheel zooms toward the
  point under the pointer. After letting go it turns on and comes to rest within 400 ms. Double click or `f`: fit; `0`: back to
  the beginning, both animated.
- Overlay: size X × Y × Z in mm, volume, surface, triangles, parts; "Not closed" instead of the volume if the mesh has open edges.
- 2 million triangles must turn at the full frame rate. Upload in chunks of 8 MB per frame; the reveal covers it.

Reveal: a plane rises through the model; below it the mesh is solid, in a band around it wireframe and bright. One uniform.
While something large is being converted, a ring runs outward over the ground again and again.

## STEP

Also `iges igs brep`. `peek-worker step` with OpenCASCADE (`STEPCAFControl_Reader` with colors, `IGESCAFControl_Reader`,
`BRepTools`). Silence its messages (`Message::DefaultMessenger()->ChangePrinters().Clear()`).

What the user sees, all of it real data:

1. **Points, within 150 ms.** The daemon itself scans the file for `CARTESIAN_POINT('',(x,y,z))` (a job, straight over the mapped
   bytes, no library) and shows them as a glowing cloud that grows while the scan runs; at most 200 000. The camera fits to
   them, without the outermost 2 %: helper points of the construction can be far away. In assemblies (`NEXT_ASSEMBLY_USAGE_OCCURRENCE`) the parts are not where they belong yet; that is fine.
2. **Edges.** After reading and converting (the slow part, 0.2 to 1 s and more) the worker sends the edges as lines. The points
   move to the nearest edge and fade. In the meantime a scan line sweeps through the cloud, driven by the worker's progress
   (`Message_ProgressIndicator`).
3. **Faces.** They are meshed on all cores (`BRepMesh_IncrementalMesh`, deflection 0.001 of the diagonal, angle 0.35, parallel), and
   arrive in groups, so the model closes face by face.

It looks the same on every opening: points, then edges, then faces, each from the beginning, also if all of it is there already,
because it was preloaded, is still loaded, or is in the cache. For a model from the cache, the file is scanned for its points for at
most 50 ms. IGES and BREP have no points to scan and start with the edges. The faces never come before the edges are drawn.

With `stepAnimation` = `plane` in the settings, a CAD model looks like an STL instead: the ring on the ground until all of it is
converted, then the plane rises, and edges are only seen below it. A change in the dialog plays the new one at once.

Worker output on stdout, one line of JSON each: `{"progress": 0.4}`, `{"edges": [offset, size]}`,
`{"faces": [offset, size]}` for blocks of the stream file that are complete, `{"done": true}` or `{"error": "…"}`. The daemon maps
each block. When the worker ends without `done`, the error card says that the file could not be read.

Overlay in addition: number of parts and faces, and for what is under the pointer a label (`MeshProbe`): the length of
an edge that can be seen and is within 6 pixels, with the diameter if it is round; otherwise the diameter of a cylinder. Lengths come
from the curves in the file. Without edges on the screen, only faces count. Meshes have no edges, only triangles, so no lengths either.
`e` hides and shows the edges.

## G-code

`gcode gco g nc`, and the plates in `gcode.3mf`. This one should be **crazy cool**: it should feel like watching the printer.

### Parsing

A job over the whole file in memory (not mapped, because a slicer that writes it again would crash us), 200 MB per second, in one
pass, publishing about every 30 ms. The result is a list of chunks with some thousand lines each, which go to the graphics card as they
are: `GcodeLine` (both ends, width, height, start, duration) is what the shader reads, `GcodeLineFacts` (type, tool, fan, speed, flow,
layer) is what the colors are made of, travel moves are separate. Where the print is going to be, and so the camera, comes from 64
samples of the file before it is read.

- Moves `G0 G1`, arcs `G2 G3` (`I J` or `R`, split with an error of 0.02 mm), `G90 G91 M82 M83 G92 G20 G21`, tools `T0…`, fan
  `M106 M107`, acceleration `M204`. Everything else is skipped. Lines with a missing or broken number are skipped, not fatal.
- A move that extrudes while it moves in X or Y is a line; everything else is travel (retraction and priming too).
- Layers: `;LAYER_CHANGE` (Orca, Prusa), `; CHANGE_LAYER` (Bambu), `;LAYER:` (Cura); without any, a new Z with extrusion.
- Width and height: `;WIDTH:` `;HEIGHT:`, Bambu `; LINE_WIDTH:` `; LAYER_HEIGHT:`; otherwise height from the Z of the layers and
  width from the extruded volume.
- Time per move: distance with acceleration, then scaled so that the total fits the slicer's own estimate
  (`; estimated printing time (normal mode) = 2h 51m 32s`, Bambu `; total estimated time:`, Cura `;TIME:`). Ours is 3 % off for
  OrcaSlicer.
- Facts from comments: filament in g and m, cost, slicer, bed, colors of the filaments. Thumbnails are not used: the first layers
  are there before a picture could be decoded.
- Without any plastic it is for a mill or a laser: then every `G1 G2 G3` is a line.

Types, one list for all slicers:

| Type | Orca, Bambu (`;TYPE:`, `; FEATURE:`) | Prusa | Cura |
|---|---|---|---|
| Outer wall | `Outer wall` | `External perimeter` | `WALL-OUTER` |
| Inner wall | `Inner wall` | `Perimeter` | `WALL-INNER` |
| Overhang | `Overhang wall` | `Overhang perimeter` | |
| Sparse infill | `Sparse infill` | `Internal infill` | `FILL` |
| Solid infill | `Internal solid infill`, `Bottom surface` | `Solid infill` | `SKIN` |
| Top | `Top surface`, `Ironing` | `Top solid infill`, `Ironing` | |
| Bridge | `Bridge`, `Internal Bridge` | `Bridge infill` | |
| Gap | `Gap infill` | `Gap fill` | |
| Support | `Support`, `Support interface`, `Support transition` | `Support material`, `Support material interface` | `SUPPORT`, `SUPPORT-INTERFACE` |
| Skirt, brim, tower | `Skirt`, `Brim`, `Prime tower` | `Skirt/Brim`, `Wipe tower` | `SKIRT`, `PRIME-TOWER` |
| Other | `Custom`, anything else | `Custom` | |

"Other" (the purge line, for example) does not count for fitting the camera.

### Drawing

Instanced, 36 bytes per line. A line has a rhombic cross-section whose normals make it look round. Of its sides only the two that
face the eye are drawn, and the nearer end: 7 vertices, picked in the vertex shader. Chunks that are out of view are skipped, and in the
others only the range between the lowest layer and now is drawn, because lines are in printing order.

For more than 1.5 million lines there is a sketch: the same chunks with short lines joined that go almost straight on. A chunk is drawn
from it while anything moves, and always when the difference is smaller than a pixel.

- Lighting so that single lines can be seen: soft shine along the line, darker between lines. Lines smaller than a pixel are lit like
  a smooth surface, otherwise they shimmer.
- All of it on `codeBackground`, because the colors come from `code[]`.
- Colors (`c`): type (from `code[]`), speed, height, width, flow (mm³/s), fan, tool, time per layer. All but type and tool are a
  gradient with a legend and its real range. The change of colors fades: each line has its old and its new place in a palette of 256
  colors, computed by a job, and the shader mixes the two.
- Layers: a vertical slider on the right with two handles. Layers above the upper one are gone, layers below the current one
  dimmed to 55 %. The label shows layer, height and time.
- Moves: a slider at the bottom for the moves in the top layer. The nozzle, a small cone, sits at the end.
- Side panel: total time, filament, layers, and a bar for each type with time and share; a click hides the type.
- Travel moves as thin lines, off at first.

### Simulation

`s` prints the part. Speeds so that the whole print takes about 30 seconds, with 1x, 10x, 60x, and "30 s" to choose from.

- The nozzle moves along the real path at the real relative speeds. The line just laid glows from white through orange to its own
  color, cooling down over 1.5 seconds of real time. A soft light at the nozzle falls on the lines around it.
- Dragging a slider while it plays moves the print there.
- All of it is a function of one time uniform and the time of each move, nothing is computed per frame on the CPU.

On opening, the part builds itself in 1.2 seconds from the bed up with the same effect, while the rest is still being parsed.
