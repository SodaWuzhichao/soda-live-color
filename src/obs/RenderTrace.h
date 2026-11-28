#pragma once
#include <cstddef>

namespace bc {
enum class RenderStage : std::size_t {
    BeautyInput, BeautyAnalysis, BeautySkin, BeautyShape, BeautyOutput,
    ColorInput, ColorGrade, ColorLow, ColorDetail, ColorOutput, Count
};

struct RenderTrace {
    void* context;
    void (*mark)(void*, RenderStage) noexcept;
};
} // namespace bc
