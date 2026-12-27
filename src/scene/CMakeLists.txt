# Views of 3D models.

peek_library(peek_scene URI Peek.Scene DEPENDENCIES Peek.Theme
  SOURCES Ground.cpp Ground.hpp MeshItem.cpp MeshItem.hpp MeshRenderer.cpp MeshRenderer.hpp MeshSource.hpp OrbitCamera.cpp OrbitCamera.hpp Scene.cpp Scene.hpp SceneItem.cpp SceneItem.hpp
  QML SceneControls.qml SceneKeys.qml
  LIBRARIES peek_mesh peek_blocks Qt6::Quick Qt6::GuiPrivate)

qt_add_shaders(peek_scene peek_scene_shaders PRECOMPILE OPTIMIZED GLSL "300es,150" PREFIX /peek/scene
  FILES shaders/ground.vert shaders/ground.frag shaders/mesh.vert shaders/mesh.frag)
