#include "viewers/archive/ArchiveReader.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <QFile>
#include <algorithm>
#include <array>
#include <cerrno>
#include <vector>

#include "viewers/archive/Names.hpp"
#include "viewers/archive/ZipDirectory.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr std::size_t kAtOnce = std::size_t{256} * 1024;
constexpr auto kFirstNews = 16ms;
constexpr auto kBetweenNews = 100ms;

struct FreeArchive {
  void operator()(archive* reader) const { archive_read_free(reader); }
};

using ArchivePtr = std::unique_ptr<archive, FreeArchive>;

// Everything that libarchive can do itself. What it would start other programs for is left out.
ArchivePtr createReader() {
  ArchivePtr reader(archive_read_new());
  using Support = int (*)(archive*);
  constexpr std::array<Support, 20> kAll = {archive_read_support_filter_gzip, archive_read_support_filter_bzip2, archive_read_support_filter_compress, archive_read_support_filter_lzma,    archive_read_support_filter_xz,
                                            archive_read_support_filter_lz4,  archive_read_support_filter_zstd,  archive_read_support_filter_lzip,     archive_read_support_filter_rpm,     archive_read_support_format_7zip,
                                            archive_read_support_format_ar,   archive_read_support_format_cab,   archive_read_support_format_cpio,     archive_read_support_format_iso9660, archive_read_support_format_lha,
                                            archive_read_support_format_rar,  archive_read_support_format_rar5,  archive_read_support_format_tar,      archive_read_support_format_xar,     archive_read_support_format_zip};
  for (const Support support : kAll)
    support(reader.get());
  archive_read_support_format_raw(reader.get());  // a single compressed file
  return reader;
}

QString messageOf(archive* reader) {
  const char* text = archive_error_string(reader);
  return text == nullptr ? QString() : QString::fromLocal8Bit(text);
}

QByteArray nameOf(archive_entry* entry) {
  if (const char* name = archive_entry_pathname_utf8(entry)) return name;
  if (const char* name = archive_entry_pathname(entry)) return nameToUtf8(name, OldEncoding::kLatin1);
  return "?";
}

int openFile(const QByteArray& path) {
  if (!path.startsWith(':')) return open(path.constData(), O_RDONLY | O_CLOEXEC);
  // One of the program's own, from its resources.
  QFile resource(QFile::decodeName(path));
  if (!resource.open(QIODevice::ReadOnly)) return -1;
  const QByteArray data = resource.readAll();
  const int file = memfd_create("peek", MFD_CLOEXEC);
  if (file >= 0 && pwrite(file, data.constData(), static_cast<std::size_t>(data.size()), 0) < 0) errno = EIO;
  return file;
}

bool isRaw(archive* reader) {
  return archive_format(reader) == ARCHIVE_FORMAT_RAW;
}

}  // namespace

// The file for libarchive, which asks for one piece after the other. So it can be stopped between any two of
// them.
struct ArchiveReader::Source {
  int file = -1;
  qint64 size = 0;
  qint64 most = 0;
  std::stop_token stop;
  std::vector<char> buffer = std::vector<char>(kAtOnce);
  qint64 read = 0;
  bool isAtLimit = false;

  explicit Source(int descriptor) : file(descriptor) {}

  ~Source() { close(file); }

  Q_DISABLE_COPY_MOVE(Source)

  static la_ssize_t next(archive* reader, void* self, const void** data) {
    auto& source = *static_cast<Source*>(self);
    source.isAtLimit = source.most > 0 && source.read >= source.most;
    if (source.stop.stop_requested() || source.isAtLimit) {
      archive_set_error(reader, ECANCELED, "stopped");
      return -1;
    }
    ssize_t got = -1;
    do {
      got = ::read(source.file, source.buffer.data(), source.buffer.size());
    } while (got < 0 && errno == EINTR);
    if (got < 0) archive_set_error(reader, errno, "%s", qPrintable(Error::fromErrno(errno).detail));
    source.read += std::max<ssize_t>(got, 0);
    *data = source.buffer.data();
    return got;
  }

  static la_int64_t seek(archive* /*reader*/, void* self, la_int64_t offset, int whence) {
    const off_t place = lseek(static_cast<Source*>(self)->file, offset, whence);
    return place < 0 ? ARCHIVE_FATAL : place;
  }

  static la_int64_t skip(archive* /*reader*/, void* self, la_int64_t bytes) {
    const auto& source = *static_cast<Source*>(self);
    const off_t now = lseek(source.file, 0, SEEK_CUR);
    // Not over the end: that would look as if everything was fine.
    const la_int64_t possible = std::min<la_int64_t>(bytes, source.size - now);
    return now >= 0 && possible > 0 && lseek(source.file, possible, SEEK_CUR) >= 0 ? possible : 0;
  }
};

// The content of an entry of another archive.
struct ArchiveReader::Inside {
  archive* outer = nullptr;

  static la_ssize_t next(archive* reader, void* self, const void** data) {
    std::size_t size = 0;
    la_int64_t offset = 0;
    archive* outer = static_cast<Inside*>(self)->outer;
    const int code = archive_read_data_block(outer, data, &size, &offset);
    if (code == ARCHIVE_EOF) return 0;
    if (code >= ARCHIVE_WARN) return static_cast<la_ssize_t>(size);
    archive_copy_error(reader, outer);
    return -1;
  }
};

ArchiveReader::ArchiveReader(QByteArray path, qint64 mostRead, std::stop_token stop, Publish publish)
    : path_(std::move(path)), mostRead_(mostRead), stop_(std::move(stop)), publish_(std::move(publish)), nextNews_(std::chrono::steady_clock::now() + kFirstNews) {}

Result<ArchiveListing> ArchiveReader::read() {
  Source source(openFile(path_));
  if (source.file < 0) return std::unexpected(Error::fromErrno(errno));
  struct stat info{};
  if (fstat(source.file, &info) != 0) return std::unexpected(Error::fromErrno(errno));
  source.size = info.st_size;
  source.most = mostRead_;
  source.stop = stop_;
  source_ = &source;

  std::array<char, 2> start{};
  if (pread(source.file, start.data(), start.size(), 0) == start.size() && start[0] == 'P' && start[1] == 'K') {
    auto zip = readZip(source.file);
    if (zip || zip.error().kind == Error::Kind::kCancelled) return zip;
    // One that was not written to its end can still be read from its beginning.
    tree_ = ArchiveTree();
    auto rest = readOther(source);
    return rest && rest->tree->files() > 0 ? rest : zip;
  }
  return readOther(source);
}

Result<ArchiveListing> ArchiveReader::readZip(int file) {
  const auto done = readZipDirectory(file, stop_, [this](const QByteArray& name, const ArchiveEntry& entry) {
    tree_.add(name, entry);
    isCut_ = tree_.size() >= kMostEntries;
    publishSometimes();
    return !isCut_;
  });
  if (!done && tree_.files() == 0) return std::unexpected(done.error());
  if (!done) damage_ = done.error();
  return listing(true);
}

Result<ArchiveListing> ArchiveReader::readOther(Source& source) {
  const ArchivePtr reader = createReader();
  archive_read_set_read_callback(reader.get(), &Source::next);
  archive_read_set_seek_callback(reader.get(), &Source::seek);
  archive_read_set_skip_callback(reader.get(), &Source::skip);
  archive_read_set_callback_data(reader.get(), &source);
  if (archive_read_open1(reader.get()) == ARCHIVE_OK) {
    while (readNext(reader.get(), {})) {
    }
  } else {
    damage_ = Error{.kind = Error::Kind::kBroken, .detail = messageOf(reader.get())};
  }
  if (stop_.stop_requested()) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
  if (source.isAtLimit) {
    damage_.reset();
    ArchiveListing part = listing(false);
    part.isAtLimit = true;
    return part;
  }
  if (damage_ && archive_read_has_encrypted_entries(reader.get()) > 0) damage_->kind = Error::Kind::kEncrypted;
  if (damage_ && tree_.files() == 0) return std::unexpected(*damage_);
  return listing(true);
}

bool ArchiveReader::readNext(archive* from, const QByteArray& folder) {
  archive_entry* entry = nullptr;
  int code = ARCHIVE_RETRY;
  while (code == ARCHIVE_RETRY)
    code = archive_read_next_header(from, &entry);
  if (code == ARCHIVE_EOF) return false;
  if (code < ARCHIVE_WARN) {
    damage_ = Error{.kind = Error::Kind::kBroken, .detail = messageOf(from)};
    return false;
  }
  if (isRaw(from)) {
    readSingle(from, entry);
    return false;
  }
  const QByteArray name = nameOf(entry);
  const bool isInside = archive_format(from) == ARCHIVE_FORMAT_AR_GNU || archive_format(from) == ARCHIVE_FORMAT_AR_BSD || archive_format(from) == ARCHIVE_FORMAT_AR;
  if (isInside && name.contains(".tar")) {
    readInside(from, name + '/');
    return !damage_ && !isCut_;
  }
  tree_.add(QByteArray(folder + name), {.size = archive_entry_size_is_set(entry) != 0 ? archive_entry_size(entry) : -1,
                                        .modified = archive_entry_mtime_is_set(entry) != 0 ? archive_entry_mtime(entry) : -1,
                                        .isFolder = archive_entry_filetype(entry) == AE_IFDIR,
                                        .isLink = archive_entry_symlink(entry) != nullptr,
                                        .isEncrypted = archive_entry_is_encrypted(entry) != 0});
  isCut_ = tree_.size() >= kMostEntries;
  publishSometimes();
  return !isCut_ && !stop_.stop_requested();
}

void ArchiveReader::readInside(archive* outer, const QByteArray& folder) {
  const ArchivePtr reader = createReader();
  Inside inside{.outer = outer};
  if (archive_read_open(reader.get(), &inside, nullptr, &Inside::next, nullptr) != ARCHIVE_OK) {
    damage_ = Error{.kind = Error::Kind::kBroken, .detail = messageOf(reader.get())};
    return;
  }
  while (readNext(reader.get(), folder)) {
  }
}

// A single file that is only compressed. How large it is can only be found out by unpacking it.
void ArchiveReader::readSingle(archive* from, archive_entry* entry) {
  // Without a filter this is just some file.
  if (archive_filter_count(from) < 2) {
    damage_ = Error{.kind = Error::Kind::kBroken, .detail = {}};
    return;
  }
  QByteArray name = nameOf(entry);
  if (name == "data") {
    name = path_.sliced(path_.lastIndexOf('/') + 1);
    if (const qsizetype dot = name.lastIndexOf('.'); dot > 0) name.truncate(dot);
    name = nameToUtf8(name, OldEncoding::kLatin1);
  }
  const void* data = nullptr;
  std::size_t size = 0;
  la_int64_t offset = 0;
  qint64 all = 0;
  int code = ARCHIVE_OK;
  const auto show = [&] {
    tree_ = ArchiveTree();
    tree_.add(name, {.size = all, .packed = source_->size});
  };
  while ((code = archive_read_data_block(from, &data, &size, &offset)) == ARCHIVE_OK) {
    all = offset + static_cast<qint64>(size);
    if (std::chrono::steady_clock::now() < nextNews_) continue;
    show();
    publishSometimes();
  }
  show();
  if (code != ARCHIVE_EOF) damage_ = Error{.kind = Error::Kind::kBroken, .detail = messageOf(from)};
}

void ArchiveReader::publishSometimes() {
  const auto start = std::chrono::steady_clock::now();
  if (start < nextNews_) return;
  publish_(listing(false));
  // Putting many files in order takes a while. That may not be what most of the time goes to.
  const auto end = std::chrono::steady_clock::now();
  nextNews_ = end + std::max<std::chrono::steady_clock::duration>(kBetweenNews, (end - start) * 10);
}

ArchiveListing ArchiveReader::listing(bool isDone) {
  auto tree = std::make_shared<ArchiveTree>(tree_);
  tree->finish();
  const double read = source_->size > 0 ? static_cast<double>(source_->read) / static_cast<double>(source_->size) : 1;
  return {.tree = std::move(tree), .progress = isDone ? 1 : std::min(1.0, read), .isDone = isDone, .isCut = isCut_, .damage = damage_};
}

}  // namespace peek
