peek_library(peek_viewer_image URI Peek.Viewers.Image DEPENDENCIES Peek.Blocks Peek.Session
  SOURCES CameraFacts.cpp CameraFacts.hpp CancellableFile.hpp FramePlayer.cpp FramePlayer.hpp ImageDocument.cpp
    ImageDocument.hpp ImageFormat.cpp ImageFormat.hpp ImageLoader.cpp ImageLoader.hpp ImageSource.cpp ImageSource.hpp
    JpegReader.cpp JpegReader.hpp PictureSource.hpp PixelPyramid.cpp PixelPyramid.hpp SvgSource.cpp SvgSource.hpp Thumbnail.cpp
    Thumbnail.hpp
  QML ImageView.qml
  RESOURCES warmup.png
  LIBRARIES peek_ui peek_blocks PkgConfig::Rsvg PkgConfig::Exiv2 PkgConfig::Jpeg)
