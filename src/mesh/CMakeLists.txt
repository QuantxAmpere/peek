# Meshes without anything that shows them; peek-worker uses it as well.
peek_library(peek_mesh
  SOURCES Bounds.hpp Mesh.cpp Mesh.hpp MeshFile.cpp MeshFile.hpp MeshMeasure.cpp MeshMeasure.hpp MeshProbe.cpp MeshProbe.hpp StlReader.cpp StlReader.hpp
  LIBRARIES peek_core Qt6::Gui)
