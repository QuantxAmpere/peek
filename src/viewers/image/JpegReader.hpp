#pragma once

#include <QByteArray>
#include <QIODevice>
#include <QSize>
#include <array>
#include <csetjmp>
#include <cstdio>
// It needs size_t and FILE from above.
#include <jpeglib.h>

namespace peek {

// Decodes a JPEG row by row, which QImageReader cannot do: the first rows of a large photo are there within
// milliseconds.
class JpegReader {
 public:
  explicit JpegReader(QIODevice& device);
  ~JpegReader();
  Q_DISABLE_COPY_MOVE(JpegReader)

  // False if this is not a JPEG, or one with colors for printing; QImageReader knows those.
  bool readHeader();
  bool start();

  QSize size() const;

  QByteArray colorProfile();

  // Decodes the next row into 32 bits per pixel, blue first, opaque. False if the data makes no sense.
  bool readRow(uchar* row);

 private:
  struct Source : jpeg_source_mgr {
    QIODevice* device;
    std::array<JOCTET, 65536> buffer;
  };

  struct Errors : jpeg_error_mgr {
    std::jmp_buf jump;
  };

  template <typename Function>
  bool guarded(Function function);

  jpeg_decompress_struct jpeg_{};
  Source source_{};
  Errors errors_{};
};

}  // namespace peek
