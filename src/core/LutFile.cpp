#include "LutFile.h"
#include <QBuffer>
#include <QFileInfo>
#include <QImageReader>

namespace bc {
veyra::engine::ColorLutData decodeLutFile(const QString& name, const QByteArray& bytes) {
    if (bytes.isEmpty() || bytes.size() > LutFileLimit)
        return {};

    const auto extension = QFileInfo(name).suffix().toLower();
    if (extension == "cube")
        return veyra::engine::normalizeCubeDomain(veyra::engine::parseCube(
            std::string_view(bytes.constData(), size_t(bytes.size()))));
    if (extension != "png")
        return {};

    QBuffer source;
    source.setData(bytes);
    source.open(QIODevice::ReadOnly);
    QImageReader reader(&source, "png");
    const QSize dimensions = reader.size();
    if (!dimensions.isValid() || dimensions.width() > 4096 || dimensions.height() > 4096)
        return {};
    int size = 2;
    const int pixels = dimensions.width() * dimensions.height();
    while (size <= 64 && size * size * size < pixels)
        ++size;
    if (size > 64 || size * size * size != pixels || dimensions.width() % size || dimensions.height() % size)
        return {};
    const auto decoded = reader.read().convertToFormat(QImage::Format_RGBA64);
    if (decoded.isNull() || decoded.size() != dimensions)
        return {};

    // Each blue slice is a square of red columns and green rows. Blue slices
    // advance left to right, then top to bottom, as in the standard OBS LUT.
    const int tilesAcross = dimensions.width() / size;
    veyra::engine::ColorLutData lut;
    lut.size = size;
    lut.rgb.reserve(size_t(pixels) * 3);
    for (int blue = 0; blue < size; ++blue)
        for (int green = 0; green < size; ++green) {
            const auto* row = reinterpret_cast<const QRgba64*>(
                decoded.constScanLine((blue / tilesAcross) * size + green)) + (blue % tilesAcross) * size;
            for (int red = 0; red < size; ++red) {
                if (row[red].alpha() != 65535)
                    return {};
                lut.rgb.push_back(row[red].red() / 65535.f);
                lut.rgb.push_back(row[red].green() / 65535.f);
                lut.rgb.push_back(row[red].blue() / 65535.f);
            }
        }
    return lut;
}
} // namespace bc
