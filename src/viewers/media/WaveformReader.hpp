#pragma once

#include <QByteArray>
#include <functional>
#include <stop_token>

#include "core/Error.hpp"
#include "viewers/media/Waveform.hpp"

namespace peek {

// Decodes the first sound of a file. `publish` gets what is there so far, every 16 ms.
Result<Waveform> readWaveform(const QByteArray& path, const std::stop_token& stop,
                              const std::function<void(Waveform)>& publish);

}  // namespace peek
