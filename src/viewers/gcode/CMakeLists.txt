peek_library(peek_viewer_gcode URI Peek.Viewers.Gcode DEPENDENCIES Peek.Session Peek.Scene Peek.Ui
  SOURCES GcodeColors.cpp GcodeColors.hpp GcodeComments.cpp GcodeDocument.cpp GcodeDocument.hpp GcodeFile.cpp GcodeFile.hpp GcodeItem.cpp GcodeItem.hpp GcodeModel.hpp
    GcodeNumbers.hpp GcodeParser.cpp GcodeParser.hpp GcodePlayer.cpp GcodePlayer.hpp GcodeRenderer.cpp GcodeRenderer.hpp GcodeSketch.cpp GcodeSketch.hpp LineTypes.cpp LineTypes.hpp
  QML GcodeView.qml LayerSlider.qml Legend.qml PrintBar.qml TypeList.qml
  RESOURCES warmup.gcode
  LIBRARIES peek_ui peek_scene peek_theme PkgConfig::Archive)

qt_add_shaders(peek_viewer_gcode peek_gcode_shaders PRECOMPILE OPTIMIZED GLSL "300es,150" PREFIX /peek/gcode
  FILES shaders/glow.vert shaders/glow.frag shaders/line.vert shaders/line.frag shaders/nozzle.vert shaders/nozzle.frag shaders/travel.vert shaders/travel.frag)
