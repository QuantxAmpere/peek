peek_library(peek_viewer_markdown URI Peek.Viewers.Markdown DEPENDENCIES Peek.Blocks Peek.Session Peek.Text
  SOURCES MarkdownBlock.hpp MarkdownBuilder.cpp MarkdownBuilder.hpp MarkdownDocument.cpp MarkdownDocument.hpp MarkdownHtml.cpp
    MarkdownHtml.hpp MarkdownLayouter.cpp MarkdownLayouter.hpp MarkdownParser.cpp MarkdownParser.hpp MarkdownSource.cpp MarkdownSource.hpp
    TextLayouter.cpp TextLayouter.hpp
  QML MarkdownView.qml
  RESOURCES warmup.md
  LIBRARIES peek_ui peek_text PkgConfig::Md4c)
