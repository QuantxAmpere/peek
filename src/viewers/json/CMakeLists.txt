peek_library(peek_viewer_json URI Peek.Viewers.Json DEPENDENCIES Peek.Session Peek.Text
  SOURCES JsonContent.cpp JsonContent.hpp JsonDocument.cpp JsonDocument.hpp JsonRows.cpp JsonRows.hpp JsonTree.cpp JsonTree.hpp
  QML JsonView.qml
  RESOURCES warmup.json
  LIBRARIES peek_ui peek_text yyjson::yyjson)
