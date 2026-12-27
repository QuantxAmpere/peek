peek_library(peek_viewer_code URI Peek.Viewers.Code DEPENDENCIES Peek.Session Peek.Text
  SOURCES CodeDocument.cpp CodeDocument.hpp
  QML CodeView.qml
  RESOURCES warmup.cpp.txt
  LIBRARIES peek_ui peek_text)
