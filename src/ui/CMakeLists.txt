set_source_files_properties(ToolTips.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
peek_library(peek_ui URI Peek.Ui DEPENDENCIES Peek.Blocks
  SOURCES EntryHeader.cpp EntryHeader.hpp EntryRows.cpp EntryRows.hpp FileIcon.cpp FileIcon.hpp FileIcons.cpp FileIcons.hpp IconTheme.cpp IconTheme.hpp LucideIconProvider.cpp
    LucideIconProvider.hpp SettingsSingleton.cpp SettingsSingleton.hpp TextSize.cpp TextSize.hpp TextSizes.cpp TextSizes.hpp
  QML Chips.qml Choice.qml Details.qml EntriesView.qml ErrorNote.qml FocusRing.qml Header.qml Icon.qml IconButton.qml Label.qml Main.qml MessageLine.qml ResizeEdges.qml RowsView.qml ScrollArea.qml
    ScrollBar.qml SettingsDialog.qml Slider.qml Stepper.qml Steps.qml Switch.qml TextButton.qml TextField.qml Toolbar.qml ToolTip.qml ToolTipBox.qml ToolTips.qml Viewer.qml
  LIBRARIES peek_shell peek_theme peek_blocks Qt6::Quick)

file(GLOB icons RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS icons/*.svg)
qt_add_resources(peek_ui peek_icons PREFIX / FILES ${icons})
