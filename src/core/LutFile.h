#pragma once
#include "veyra/engine/ColorLut.h"
#include <QByteArray>
#include <QString>

namespace bc {
inline constexpr qint64 LutFileLimit = 8 * 1024 * 1024;
veyra::engine::ColorLutData decodeLutFile(const QString& name, const QByteArray& bytes);
} // namespace bc
