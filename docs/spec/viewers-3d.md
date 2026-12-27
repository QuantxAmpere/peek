# Viewers: 3D

## Meshes

`stl`; through `peek-worker` and assimp: `obj ply 3mf gltf glb fbx dae off amf`. All become the same **mesh**:

```cpp
struct Mesh {
  std::vector<Vertex> vertices;       // position (3 floats), normal (packed 10-10-10-2)
  std::vector<uint32_t> indices;      // empty for STL: three vertices per triangle
  std::vector<QVector3D> edges;       // pairs; STEP only
  std::vector<Part> parts;            // index range, color, name
  QVector3D low, high;
};
```

- STL: `mmap`. It is binary if the size is `84 + 50 * count`, whatever the first bytes say; otherwise ASCII with
  `std::from_chars`. Normals in the file are often wrong, so compute them. Over 1 million triangles split over the threads.
- Formats without a unit: millimeters. 3MF and glTF say theirs.
- The worker writes a **mesh file**: magic `PKMESH1\n`, sizes, then the arrays as they are in memory, each aligned to 16. The
  daemon maps it and checks sizes and index ranges once before using it.

### Drawing

`MeshItem` (`QQuickRhiItem`, 4 samples per pixel, `D32F`).

- Light: hemisphere from `background` and `text`, one key light that moves with the camera, a thin rim in `accent`. Both sides
  are lit. The model has a neutral color from the theme, unless it brings its own.
- Edges in `accent` for STEP. Wireframe (`w`) from barycentric coordinates in the fragment shader, constant width on the screen.
- Floor: grid with 10 mm lines, thicker every 100 mm, fading out with distance. The model stands on it.
- Camera: perspective, 35°, starts at three quarters from the front, fitted to the bounding sphere. Drag rotates like a
  turntable (Z is up, never upside down), `shift` or middle button pans, the wheel zooms toward the point under the pointer. After
  letting go it turns on and comes to rest within 400 ms. Double click or `f`: fit, animated.
- Overlay: size X × Y × Z in mm, triangles, volume and surface; "not closed" if the mesh has open edges (computed in a job, up to
  5 million triangles).
- 2 million triangles must turn at the full frame rate. Upload in chunks of 16 MB per frame; the reveal covers it.

Reveal: a plane rises through the model; below it the mesh is solid, in a band around it wireframe and bright. One uniform.

## STEP

Also `iges igs brep`. `peek-worker step` with OpenCASCADE (`STEPCAFControl_Reader` with colors, `IGESCAFControl_Reader`,
`BRepTools`). Silence its messages (`Message::DefaultMessenger()->ChangePrinters().Clear()`).

What the user sees, all of it real data:

1. **Points, within 150 ms.** The daemon itself scans the file for `CARTESIAN_POINT('',(x,y,z))` (a job, straight over the mapped
   bytes, no library) and shows them as a glowing cloud that grows while the scan runs; at most 200 000. The camera fits to
   them. In assemblies (`NEXT_ASSEMBLY_USAGE_OCCURRENCE`) the parts are not where they belong yet; that is fine.
2. **Edges.** After reading and converting (the slow part, 0.2 to 1 s and more) the worker sends the edges as lines. The points
   move to the nearest edge and fade. In the meantime a scan line sweeps through the cloud, driven by the worker's progress
   (`Message_ProgressIndicator`).
3. **Faces.** They are meshed on all cores (`BRepMesh_IncrementalMesh`, deflection 0.001 of the diagonal, angle 0.35, parallel), and
   arrive in groups, so the model closes face by face.

If the finished mesh is in the cache, it is shown like an STL.

Worker output on stdout, one line of JSON each: `{"progress": 0.4}`, `{"edges": [offset, count]}`,
`{"faces": [offset, count]}` for ranges of the output file that are complete, `{"done": true}` or `{"error": "…"}`. The daemon maps
the file and grows the mapping. When the worker ends without `done`, the error card says that the file could not be read.

Overlay in addition: number of parts and faces, and for cylinders under the pointer the diameter.

## G-code

`gcode gco g nc`, and the plates in `gcode.3mf`. This one should be **crazy cool**: it should feel like watching the printer.

### Parsing

A job over the mapped file, 100 MB per second or more, in one pass, publishing after each layer. The result is kept as separate
arrays: end position, width, height, type, layer, tool, speed, fan, extruded volume, time.

- Moves `G0 G1`, arcs `G2 G3` (`I J` or `R`, split with an error of 0.02 mm), `G90 G91 M82 M83 G92 G20 G21`, tools `T0…`, fan
  `M106 M107`, acceleration `M204`. Everything else is skipped. Lines with a missing or broken number are skipped, not fatal.
- A move that extrudes while it moves in X or Y is a line; everything else is travel (retraction and priming too).
- Layers: `;LAYER_CHANGE` (Orca, Prusa), `; CHANGE_LAYER` (Bambu), `;LAYER:` (Cura); without any, a new Z with extrusion.
- Width and height: `;WIDTH:` `;HEIGHT:`, Bambu `; LINE_WIDTH:` `; LAYER_HEIGHT:`; otherwise height from the Z of the layers and
  width from the extruded volume.
- Time per move: distance with acceleration, then scaled so that the total fits the slicer's own estimate
  (`; estimated printing time (normal mode) = 2h 51m 32s`, Bambu `; total estimated time:`, Cura `;TIME:`).
- Facts from comments: filament in g and m, cost, layers, slicer, thumbnails (`; thumbnail begin 300x300 …`, base64 PNG; shown
  until the first layers are there).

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

Instanced: one tube piece per line, a template of 8 vertices with a rhombic cross-section whose normals make it look round, 32 bytes
per instance (start, end, packed width, height, type, layer). Only the instances of the chosen layers are drawn, which is
one range of the buffer because they are in printing order. For more than 1.5 million visible lines while the camera moves, draw
flat ribbons instead; switch back when it stands.

- Lighting so that single lines can be seen: soft shine along the line, darker between lines.
- Colors (`c`): type (from `code[]`), speed, height, width, flow (mm³/s), fan, tool, time per layer. All but type and tool are a
  gradient with a legend and its real range. The change of colors fades.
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
