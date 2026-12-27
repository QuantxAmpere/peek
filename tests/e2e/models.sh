#!/usr/bin/env bash
# viewers: mesh
# Models that can be turned.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

python3 - "$files" <<'PY'
import struct, sys
folder = sys.argv[1]
points = [(0, 0, 0), (40, 0, 0), (0, 30, 0), (0, 0, 20)]
faces = [(0, 2, 1), (0, 1, 3), (1, 2, 3), (0, 3, 2)]
with open(f"{folder}/a.stl", "wb") as f:
    f.write(b"solid".ljust(80) + struct.pack("<I", 4))
    for face in faces:
        f.write(struct.pack("<12fH", 0, 0, 0, *(x for i in face for x in points[i]), 0))
with open(f"{folder}/b.obj", "w") as f:
    f.writelines("v %d %d %d\n" % p for p in points)
    f.writelines("f %d %d %d\n" % tuple(i + 1 for i in face) for face in faces)
with open(f"{folder}/c.ply", "w") as f:
    f.write("ply\nformat ascii 1.0\nelement vertex 4\nproperty float x\nelement face")
PY
start_daemon
start_thunar

press Home space
expect_file "Space opens an STL file" a.stl
expect "as a model" '.viewer == "mesh" and .stage == "ready"'
sleep 0.8
shot models-stl
press Right
expect "the arrow keys turn it" '.scroll[0] > -57'
mouse "move 1200 900" down "drag 1400 800 200" up
expect "and so does the mouse" '.scroll[0] < -70'
press plus plus plus
expect "plus goes closer" '.zoom > 1.3'
press w
sleep 0.3
shot models-wires
press 0
expect "0 goes back" '.zoom > 0.99 and .zoom < 1.01 and .scroll == [-58, 26]'

press p
expect_file "p goes on" b.obj
expect "to a model that the worker converts" '.viewer == "mesh" and .stage == "ready"'
[ "$(find "$XDG_CACHE_HOME/peek/mesh" -type f | wc -l)" = 1 ] || fail "it is not in the cache"
press p
expect_file "p goes on" c.ply
expect "to a broken one" '.error != null'
press Escape
expect_closed "Escape closes"
