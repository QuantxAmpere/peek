#include "viewers/image/JpegReader.hpp"

#include <algorithm>
#include <cstdlib>
#include <memory>

namespace peek {
namespace {

struct Free {
  void operator()(JOCTET* data) const {
    std::free(data);  // NOLINT(cppcoreguidelines-no-malloc): libjpeg took it from malloc()
  }
};

}  // namespace

JpegReader::JpegReader(QIODevice& device) {
  jpeg_.err = jpeg_std_error(&errors_);
  // libjpeg expects that this never returns. Nothing in between has a destructor.
  errors_.error_exit = [](j_common_ptr jpeg) { std::longjmp(static_cast<Errors*>(jpeg->err)->jump, 1); };
  errors_.output_message = [](j_common_ptr) {};
  jpeg_create_decompress(&jpeg_);

  source_.device = &device;
  source_.init_source = [](j_decompress_ptr) {};
  source_.term_source = [](j_decompress_ptr) {};
  source_.resync_to_restart = jpeg_resync_to_restart;
  source_.fill_input_buffer = [](j_decompress_ptr jpeg) -> boolean {
    auto* source = static_cast<Source*>(jpeg->src);
    auto* bytes = reinterpret_cast<char*>(source->buffer.data());
    qint64 count = source->device->read(bytes, static_cast<qint64>(source->buffer.size()));
    if (count <= 0) {
      // The file is cut off: an end marker, so that what is there gets shown.
      source->buffer[0] = 0xff;
      source->buffer[1] = JPEG_EOI;
      count = 2;
    }
    source->next_input_byte = source->buffer.data();
    source->bytes_in_buffer = static_cast<std::size_t>(count);
    return TRUE;
  };
  source_.skip_input_data = [](j_decompress_ptr jpeg, long count) {
    auto* source = static_cast<Source*>(jpeg->src);
    const auto wanted = static_cast<std::size_t>(std::max(0L, count));
    const std::size_t here = std::min(wanted, source->bytes_in_buffer);
    source->next_input_byte += here;
    source->bytes_in_buffer -= here;
    if (wanted > here) source->device->skip(static_cast<qint64>(wanted - here));
  };
  jpeg_.src = &source_;
}

JpegReader::~JpegReader() {
  jpeg_destroy_decompress(&jpeg_);
}

template <typename Function>
bool JpegReader::guarded(Function function) {
  // NOLINTNEXTLINE(cert-err52-cpp,modernize-avoid-setjmp-longjmp): the only way that libjpeg has to report
  // errors
  if (setjmp(errors_.jump) != 0) return false;
  function();
  return true;
}

bool JpegReader::readHeader() {
  const bool isRead = guarded([this] {
    jpeg_save_markers(&jpeg_, JPEG_APP0 + 2, 0xffff);  // color profiles
    jpeg_read_header(&jpeg_, TRUE);
  });
  return isRead && (jpeg_.num_components == 1 || jpeg_.num_components == 3);
}

bool JpegReader::start() {
  return guarded([this] {
    jpeg_.out_color_space = JCS_EXT_BGRA;
    jpeg_start_decompress(&jpeg_);
  });
}

QSize JpegReader::size() const {
  return {static_cast<int>(jpeg_.image_width), static_cast<int>(jpeg_.image_height)};
}

QByteArray JpegReader::colorProfile() {
  JOCTET* data = nullptr;
  unsigned int size = 0;
  if (jpeg_read_icc_profile(&jpeg_, &data, &size) == FALSE) return {};
  const std::unique_ptr<JOCTET, Free> owned(data);
  return {reinterpret_cast<const char*>(data), static_cast<qsizetype>(size)};
}

bool JpegReader::readRow(uchar* row) {
  return guarded([this, row]() mutable { jpeg_read_scanlines(&jpeg_, &row, 1); });
}

}  // namespace peek
