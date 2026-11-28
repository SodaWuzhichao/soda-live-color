#pragma once
#include "veyra/engine/ColorSettings.h"
#include "veyra/pipeline/ColorGradeTables.h"
#include <span>
#include <string_view>
#include <vector>
namespace bc {
using Settings = veyra::engine::ColorSettings;
using Tables = veyra::pipeline::ColorGradeTables;
struct Parameter {
    std::string key, label;
    int group;
    float minimum, maximum, step, defaultValue;
};
const std::vector<Parameter>& parameters();
const Parameter* parameter(std::string_view key);
float value(const Settings&, std::string_view key);
bool setValue(Settings&, std::string_view key, float amount, bool quantize = true);
bool setCurve(Settings&, int channel, std::span<const veyra::engine::ColorCurvePoint> points);
bool resetGroup(Settings&, int group);
std::string validate(const Settings&);
std::string encodeSettings(const Settings&);
bool decodeSettings(std::string_view text, Settings& out, std::string& error, int schema = 19);
std::string toUtf8(std::wstring_view);
bool fromUtf8(std::string_view, std::wstring&);
} // namespace bc
