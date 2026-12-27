peek_library(peek_viewer_media URI Peek.Viewers.Media DEPENDENCIES Peek.Blocks Peek.Session
  SOURCES AvFile.cpp AvFile.hpp Latest.hpp MediaDocument.cpp MediaDocument.hpp MediaFacts.cpp MediaFacts.hpp Mpv.cpp Mpv.hpp
    PictureMaker.cpp PictureMaker.hpp Player.cpp Player.hpp PictureItem.cpp PictureItem.hpp StillReader.cpp StillReader.hpp VideoItem.cpp VideoItem.hpp Waveform.cpp Waveform.hpp WaveformItem.cpp
    WaveformItem.hpp WaveformReader.cpp WaveformReader.hpp
  QML AudioCard.qml ControlBar.qml MediaView.qml Timeline.qml VolumeControl.qml
  LIBRARIES peek_ui peek_blocks PkgConfig::Mpv PkgConfig::FFmpeg)
