peek_library(peek_shell URI Peek.Shell DEPENDENCIES Peek.Session
  SOURCES Compositor.cpp Compositor.hpp HyprlandCompositor.cpp HyprlandCompositor.hpp KeyMap.cpp KeyMap.hpp Launcher.cpp
    Launcher.hpp PreviewState.cpp PreviewState.hpp PreviewWindow.cpp PreviewWindow.hpp
  LIBRARIES peek_session Qt6::Quick)
