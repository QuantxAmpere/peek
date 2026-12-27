#include "core/DiskCache.hpp"

#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <thread>

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

FileInfo fileNamed(const QByteArray& uri, qint64 changed) {
  FileInfo info;
  info.uri = uri;
  info.stat.stx_mtime.tv_sec = changed;
  return info;
}

}  // namespace

TEST_CASE("What is in the cache belongs to one version of a file and of the format") {
  const QTemporaryDir folder;
  const DiskCache cache(folder.path());
  const QString path = cache.path(u"waveform"_s, fileNamed("file:///a", 1), 1);
  CHECK(cache.read(path) == std::nullopt);
  REQUIRE(DiskCache::write(path, "loud"));
  CHECK(cache.read(path) == "loud");
  CHECK(cache.path(u"waveform"_s, fileNamed("file:///a", 1), 1) == path);
  CHECK(cache.path(u"waveform"_s, fileNamed("file:///a", 2), 1) != path);
  CHECK(cache.path(u"waveform"_s, fileNamed("file:///b", 1), 1) != path);
  CHECK(cache.path(u"waveform"_s, fileNamed("file:///a", 1), 2) != path);
  CHECK(cache.path(u"mesh"_s, fileNamed("file:///a", 1), 1) != path);
}

TEST_CASE("The cache forgets what was not used for the longest time") {
  const QTemporaryDir folder;
  const DiskCache cache(folder.path(), 25);
  const auto path = [&](const QByteArray& name) { return cache.path(u"mesh"_s, fileNamed(name, 1), 1); };
  for (const char* name : {"a", "b", "c"}) {
    REQUIRE(DiskCache::write(path(name), "ten bytes."));
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  CHECK(cache.read(path("a")));  // so b is the oldest now
  cache.cleanUp({});
  CHECK(cache.read(path("a")));
  CHECK_FALSE(cache.read(path("b")));
  CHECK(cache.read(path("c")));
}
