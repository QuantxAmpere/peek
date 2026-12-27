#include <QDataStream>
#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

#include "viewers/media/Latest.hpp"
#include "viewers/media/MediaFacts.hpp"
#include "viewers/media/WaveformReader.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

// Two channels of 16 bits: a second of silence, then one at half of the loudest.
QByteArray writeSound(const QTemporaryDir& folder) {
  constexpr int kRate = 8000;
  constexpr quint32 kBytes = kRate * 2 * 4;
  QFile file(folder.filePath(u"sound.wav"_s));
  REQUIRE(file.open(QIODevice::WriteOnly));
  QDataStream stream(&file);
  stream.setByteOrder(QDataStream::LittleEndian);
  stream.writeRawData("RIFF", 4);
  stream << quint32{36 + kBytes};
  stream.writeRawData("WAVEfmt ", 8);
  stream << quint32{16} << quint16{1} << quint16{2} << quint32{kRate} << quint32{kRate * 4} << quint16{4}
         << quint16{16};
  stream.writeRawData("data", 4);
  stream << kBytes;
  for (int i = 0; i < 2 * kRate; ++i) {
    const qint16 loud = i % 2 == 0 ? 16384 : -16384;
    const qint16 sample = i < kRate ? qint16{0} : loud;
    stream << sample << sample;
  }
  return QFile::encodeName(file.fileName());
}

}  // namespace

TEST_CASE("The facts of a sound") {
  const QTemporaryDir folder;
  const auto facts = readMediaFacts(writeSound(folder), {});
  REQUIRE(facts);
  CHECK(facts->duration == Approx(2));
  CHECK(facts->picture.isEmpty());
  CHECK(facts->audioCodec == u"PCM"_s);
  CHECK(facts->sampleRate == 8000);
  CHECK(facts->channels == 2);
}

TEST_CASE("Something that is neither video nor audio") {
  const auto facts = readMediaFacts(PEEK_TEST_DATA "/pages.pdf", {});
  REQUIRE_FALSE(facts);
  CHECK(facts.error().kind == Error::Kind::kBroken);
  CHECK(readMediaFacts("/nowhere.mp4", {}).error().kind == Error::Kind::kNotFound);
}

TEST_CASE("The waveform of a sound") {
  const QTemporaryDir folder;
  const auto waveform = readWaveform(writeSound(folder), {}, [](const Waveform&) {});
  REQUIRE(waveform);
  const auto silent = waveform->between(0, 0.9);
  REQUIRE(silent);
  CHECK(silent->high == Approx(0).margin(0.001));
  const auto loud = waveform->between(1.1, 1.9);
  REQUIRE(loud);
  CHECK(loud->high == Approx(0.5).margin(0.01));
  CHECK(loud->low == Approx(-0.5).margin(0.01));
  CHECK(loud->loudness == Approx(0.5).margin(0.01));
  CHECK_FALSE(waveform->between(2.5, 3));

  const auto saved = Waveform::load(waveform->save());
  REQUIRE(saved);
  CHECK(saved->pieces.size() == waveform->pieces.size());
  CHECK(saved->between(1.1, 1.9)->high == Approx(0.5).margin(0.01));
  CHECK_FALSE(Waveform::load(waveform->save().chopped(1)));
}

TEST_CASE("A sound that is longer than expected gets longer pieces") {
  WaveformBuilder builder(1000, 4.096);  // a sample per piece
  const std::vector<float> quiet(4000, 0.25F);
  const std::vector<float> loud(4000, 1.0F);
  builder.add(quiet);
  builder.add(loud);
  const Waveform waveform = builder.result();
  CHECK(waveform.pieces.size() <= Waveform::kPieces);
  CHECK(waveform.secondsPerPiece == Approx(0.002));
  CHECK(waveform.between(0, 3.9)->high == Approx(0.25));
  CHECK(waveform.between(4.1, 8)->loudness == Approx(1));
}

TEST_CASE("Only the newest wish is waiting") {
  Latest<int> wishes;
  CHECK(wishes.ask(1) == 1);
  CHECK(wishes.ask(2) == std::nullopt);
  CHECK(wishes.ask(3) == std::nullopt);
  CHECK(wishes.finish() == 3);
  CHECK(wishes.isBusy());
  CHECK(wishes.finish() == std::nullopt);
  CHECK_FALSE(wishes.isBusy());
  CHECK(wishes.ask(4) == 4);
}

TEST_CASE("Times") {
  CHECK(formatTime(0) == u"0:00"_s);
  CHECK(formatTime(65.9) == u"1:05"_s);
  CHECK(formatTime(3723) == u"1:02:03"_s);
  CHECK(formatTime(std::nan("")) == u"0:00"_s);
}
