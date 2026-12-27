peek_library(peek_ipc
  SOURCES Client.cpp Client.hpp Protocol.cpp Protocol.hpp Server.cpp Server.hpp
  LIBRARIES peek_core Qt6::Network)
