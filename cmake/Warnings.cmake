# Link every target of this project to peek_warnings (PRIVATE).
add_library(peek_warnings INTERFACE)
target_compile_options(peek_warnings INTERFACE
  -Wall -Wextra -Wpedantic -Wshadow -Wold-style-cast -Wcast-align -Wcast-qual -Wnon-virtual-dtor -Woverloaded-virtual
  -Wimplicit-fallthrough -Wextra-semi -Wdouble-promotion -Wformat=2 -Wunused -Wmissing-declarations)
target_compile_definitions(peek_warnings INTERFACE
  QT_NO_KEYWORDS QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII QT_NO_URL_CAST_FROM_STRING QT_USE_QSTRINGBUILDER
  QT_NO_NARROWING_CONVERSIONS_IN_CONNECT)

option(PEEK_WERROR "Treat warnings as errors" OFF)
if(PEEK_WERROR)
  target_compile_options(peek_warnings INTERFACE -Werror)
endif()
