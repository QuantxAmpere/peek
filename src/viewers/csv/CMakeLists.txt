peek_library(peek_viewer_csv URI Peek.Viewers.Csv DEPENDENCIES Peek.Session Peek.Text
  SOURCES CsvContent.cpp CsvContent.hpp CsvDocument.cpp CsvDocument.hpp CsvFile.cpp CsvFile.hpp
  QML CsvView.qml
  RESOURCES warmup.csv
  LIBRARIES peek_ui peek_text)
