#pragma once
#include "core/Parameters.h"
#include "veyra/engine/ColorLut.h"
#include <array>
#include <vector>
namespace bc {
using Pixel = std::array<float, 4>;
struct Image {
    int width = 0, height = 0;
    std::vector<Pixel> pixels;
    bool valid() const {
        return width > 0 && height > 0 && pixels.size() == size_t(width) * size_t(height);
    }
};
// Linear Rec.709 input/output. A CPU float port for preview and offline probes;
// intermediate FP16 GPU rounding is intentionally not claimed to be emulated.
Image renderReference(const Image&, const Settings&, const veyra::engine::ColorLutData* lut = nullptr);
float srgbDecode(float);
float srgbEncode(float);
} // namespace bc
