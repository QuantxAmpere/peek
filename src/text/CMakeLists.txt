peek_library(peek_text URI Peek.Text DEPENDENCIES Peek.Blocks Peek.Ui
  SOURCES CodeStyle.cpp CodeStyle.hpp Grammar.cpp Grammar.hpp Highlighter.cpp Highlighter.hpp Languages.cpp Languages.hpp
    LineText.cpp LineText.hpp LineWrap.cpp LineWrap.hpp LuaPattern.cpp LuaPattern.hpp TableContent.cpp TableContent.hpp TableHeader.cpp TableHeader.hpp TextContent.cpp TextContent.hpp
    TextFile.cpp TextFile.hpp
  QML LongText.qml TableView.qml TextView.qml
  LIBRARIES peek_ui peek_blocks PkgConfig::TreeSitter)
target_link_libraries(peek_text PRIVATE ${CMAKE_DL_LIBS})
qt_add_resources(peek_text peek_text_languages PREFIX /peek/text FILES languages.json)
