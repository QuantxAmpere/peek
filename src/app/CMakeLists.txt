qt_add_executable(peek Application.cpp Application.hpp Bench.cpp Bench.hpp CommandLine.cpp CommandLine.hpp Daemon.cpp Daemon.hpp SanitizerOptions.cpp
  main.cpp)
target_link_libraries(peek PRIVATE peek_warnings peek_viewer_image peek_viewer_other
  peek_sessionplugin peek_shellplugin peek_themeplugin peek_blocksplugin peek_uiplugin peek_viewer_imageplugin peek_viewer_otherplugin)
target_compile_definitions(peek PRIVATE PEEK_VERSION="${PROJECT_VERSION}")
install(TARGETS peek)
