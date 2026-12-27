peek_library(peek_session URI Peek.Session
  SOURCES Document.cpp Document.hpp DocumentStore.cpp DocumentStore.hpp Session.cpp Session.hpp ViewerRegistry.cpp
    ViewerRegistry.hpp WarmUp.cpp WarmUp.hpp
  LIBRARIES peek_core peek_ipc Qt6::Qml)
