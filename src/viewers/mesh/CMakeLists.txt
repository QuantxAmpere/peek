peek_library(peek_viewer_mesh URI Peek.Viewers.Mesh DEPENDENCIES Peek.Session Peek.Scene Peek.Ui
  SOURCES MeshDocument.cpp MeshDocument.hpp
  QML MeshView.qml
  RESOURCES warmup.stl
  LIBRARIES peek_ui peek_scene)
