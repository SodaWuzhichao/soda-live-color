#include "core/Parameters.h"
#include <algorithm>
#include <charconv>
#include <limits>
#include <locale>
#include <sstream>
namespace bc {
namespace {
float* field(Settings& s, std::string_view k) {
    if (k == "exposure")
        return &s.exposure;
    if (k == "contrast")
        return &s.contrast;
    if (k == "highlights")
        return &s.highlights;
    if (k == "shadows")
        return &s.shadows;
    if (k == "whites")
        return &s.whites;
    if (k == "blacks")
        return &s.blacks;
    if (k == "texture")
        return &s.texture;
    if (k == "clarity")
        return &s.clarity;
    if (k == "dehaze")
        return &s.dehaze;
    if (k == "temperature")
        return &s.temperature;
    if (k == "tint")
        return &s.tint;
    if (k == "vibrance")
        return &s.vibrance;
    if (k == "saturation")
        return &s.saturation;
    if (k == "paramHighlights")
        return &s.paramHighlights;
    if (k == "paramLights")
        return &s.paramLights;
    if (k == "paramDarks")
        return &s.paramDarks;
    if (k == "paramShadows")
        return &s.paramShadows;
    if (k == "splitHighlights")
        return &s.splitHighlights;
    if (k == "splitMidtones")
        return &s.splitMidtones;
    if (k == "splitShadows")
        return &s.splitShadows;
    if (k == "gradingBlending")
        return &s.gradingBlending;
    if (k == "gradingBalance")
        return &s.gradingBalance;
    if (k == "calibrationShadowTint")
        return &s.calibrationShadowTint;
    if (k == "lutStrength")
        return &s.lutStrength;
    if (k == "mixerHue.0")
        return &s.mixerHue[0];
    if (k == "mixerHue.1")
        return &s.mixerHue[1];
    if (k == "mixerHue.2")
        return &s.mixerHue[2];
    if (k == "mixerHue.3")
        return &s.mixerHue[3];
    if (k == "mixerHue.4")
        return &s.mixerHue[4];
    if (k == "mixerHue.5")
        return &s.mixerHue[5];
    if (k == "mixerHue.6")
        return &s.mixerHue[6];
    if (k == "mixerHue.7")
        return &s.mixerHue[7];
    if (k == "mixerSaturation.0")
        return &s.mixerSaturation[0];
    if (k == "mixerSaturation.1")
        return &s.mixerSaturation[1];
    if (k == "mixerSaturation.2")
        return &s.mixerSaturation[2];
    if (k == "mixerSaturation.3")
        return &s.mixerSaturation[3];
    if (k == "mixerSaturation.4")
        return &s.mixerSaturation[4];
    if (k == "mixerSaturation.5")
        return &s.mixerSaturation[5];
    if (k == "mixerSaturation.6")
        return &s.mixerSaturation[6];
    if (k == "mixerSaturation.7")
        return &s.mixerSaturation[7];
    if (k == "mixerLuminance.0")
        return &s.mixerLuminance[0];
    if (k == "mixerLuminance.1")
        return &s.mixerLuminance[1];
    if (k == "mixerLuminance.2")
        return &s.mixerLuminance[2];
    if (k == "mixerLuminance.3")
        return &s.mixerLuminance[3];
    if (k == "mixerLuminance.4")
        return &s.mixerLuminance[4];
    if (k == "mixerLuminance.5")
        return &s.mixerLuminance[5];
    if (k == "mixerLuminance.6")
        return &s.mixerLuminance[6];
    if (k == "mixerLuminance.7")
        return &s.mixerLuminance[7];
    if (k == "blackWhiteMix.0")
        return &s.blackWhiteMix[0];
    if (k == "blackWhiteMix.1")
        return &s.blackWhiteMix[1];
    if (k == "blackWhiteMix.2")
        return &s.blackWhiteMix[2];
    if (k == "blackWhiteMix.3")
        return &s.blackWhiteMix[3];
    if (k == "blackWhiteMix.4")
        return &s.blackWhiteMix[4];
    if (k == "blackWhiteMix.5")
        return &s.blackWhiteMix[5];
    if (k == "blackWhiteMix.6")
        return &s.blackWhiteMix[6];
    if (k == "blackWhiteMix.7")
        return &s.blackWhiteMix[7];
    if (k == "grading.0.hue")
        return &s.grading[0].hue;
    if (k == "grading.0.saturation")
        return &s.grading[0].saturation;
    if (k == "grading.0.luminance")
        return &s.grading[0].luminance;
    if (k == "grading.1.hue")
        return &s.grading[1].hue;
    if (k == "grading.1.saturation")
        return &s.grading[1].saturation;
    if (k == "grading.1.luminance")
        return &s.grading[1].luminance;
    if (k == "grading.2.hue")
        return &s.grading[2].hue;
    if (k == "grading.2.saturation")
        return &s.grading[2].saturation;
    if (k == "grading.2.luminance")
        return &s.grading[2].luminance;
    if (k == "grading.3.hue")
        return &s.grading[3].hue;
    if (k == "grading.3.saturation")
        return &s.grading[3].saturation;
    if (k == "grading.3.luminance")
        return &s.grading[3].luminance;
    if (k == "calibrationHue.0")
        return &s.calibrationHue[0];
    if (k == "calibrationSaturation.0")
        return &s.calibrationSaturation[0];
    if (k == "calibrationHue.1")
        return &s.calibrationHue[1];
    if (k == "calibrationSaturation.1")
        return &s.calibrationSaturation[1];
    if (k == "calibrationHue.2")
        return &s.calibrationHue[2];
    if (k == "calibrationSaturation.2")
        return &s.calibrationSaturation[2];
    return nullptr;
}
} // namespace
const std::vector<Parameter>& parameters() {
    static const std::vector<Parameter> p = {
        {"exposure", "曝光（EV）", 0, -5.0f, 5.0f, 0.05, 0.0f},
        {"contrast", "对比度", 0, -100.0f, 100.0f, 1.0f, 0.0f},
        {"highlights", "高光", 0, -100.0f, 100.0f, 1.0f, 0.0f},
        {"shadows", "阴影", 0, -100.0f, 100.0f, 1.0f, 0.0f},
        {"whites", "白色", 0, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blacks", "黑色", 0, -100.0f, 100.0f, 1.0f, 0.0f},
        {"texture", "纹理", 7, -100.0f, 100.0f, 1.0f, 0.0f},
        {"clarity", "清晰度", 7, -100.0f, 100.0f, 1.0f, 0.0f},
        {"dehaze", "去朦胧", 7, -100.0f, 100.0f, 1.0f, 0.0f},
        {"temperature", "色温（相对）", 1, -100.0f, 100.0f, 1.0f, 0.0f},
        {"tint", "色调", 1, -100.0f, 100.0f, 1.0f, 0.0f},
        {"vibrance", "自然饱和度", 1, -100.0f, 100.0f, 1.0f, 0.0f},
        {"saturation", "饱和度", 1, -100.0f, 100.0f, 1.0f, 0.0f},
        {"paramHighlights", "参数化高光", 2, -100.0f, 100.0f, 1.0f, 0.0f},
        {"paramLights", "参数化亮调", 2, -100.0f, 100.0f, 1.0f, 0.0f},
        {"paramDarks", "参数化暗调", 2, -100.0f, 100.0f, 1.0f, 0.0f},
        {"paramShadows", "参数化阴影", 2, -100.0f, 100.0f, 1.0f, 0.0f},
        {"splitHighlights", "分离高光", 2, -100.0f, 100.0f, 1.0f, 0.0f},
        {"splitMidtones", "分离中间调", 2, -100.0f, 100.0f, 1.0f, 0.0f},
        {"splitShadows", "分离阴影", 2, -100.0f, 100.0f, 1.0f, 0.0f},
        {"gradingBlending", "混合", 4, 0.0f, 100.0f, 1.0f, 50.0f},
        {"gradingBalance", "平衡", 4, -100.0f, 100.0f, 1.0f, 0.0f},
        {"calibrationShadowTint", "阴影色调", 5, -100.0f, 100.0f, 1.0f, 0.0f},
        {"lutStrength", "LUT 强度", 6, 0.0f, 100.0f, 1.0f, 100.0f},
        {"mixerHue.0", "红 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerHue.1", "橙 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerHue.2", "黄 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerHue.3", "绿 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerHue.4", "浅绿 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerHue.5", "蓝 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerHue.6", "紫 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerHue.7", "洋红 · 色相", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.0", "红 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.1", "橙 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.2", "黄 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.3", "绿 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.4", "浅绿 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.5", "蓝 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.6", "紫 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerSaturation.7", "洋红 · 饱和度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.0", "红 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.1", "橙 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.2", "黄 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.3", "绿 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.4", "浅绿 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.5", "蓝 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.6", "紫 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"mixerLuminance.7", "洋红 · 明亮度", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.0", "红 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.1", "橙 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.2", "黄 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.3", "绿 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.4", "浅绿 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.5", "蓝 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.6", "紫 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"blackWhiteMix.7", "洋红 · 黑白", 3, -100.0f, 100.0f, 1.0f, 0.0f},
        {"grading.0.hue", "阴影 · 色相", 4, 0.0f, 360.0f, 0.0f, 0.0f},
        {"grading.0.saturation", "阴影 · 饱和度", 4, 0.0f, 100.0f, 0.0f, 0.0f},
        {"grading.0.luminance", "阴影 · 亮度", 4, -100.0f, 100.0f, 1.0f, 0.0f},
        {"grading.1.hue", "中间调 · 色相", 4, 0.0f, 360.0f, 0.0f, 0.0f},
        {"grading.1.saturation", "中间调 · 饱和度", 4, 0.0f, 100.0f, 0.0f, 0.0f},
        {"grading.1.luminance", "中间调 · 亮度", 4, -100.0f, 100.0f, 1.0f, 0.0f},
        {"grading.2.hue", "高光 · 色相", 4, 0.0f, 360.0f, 0.0f, 0.0f},
        {"grading.2.saturation", "高光 · 饱和度", 4, 0.0f, 100.0f, 0.0f, 0.0f},
        {"grading.2.luminance", "高光 · 亮度", 4, -100.0f, 100.0f, 1.0f, 0.0f},
        {"grading.3.hue", "全局 · 色相", 4, 0.0f, 360.0f, 0.0f, 0.0f},
        {"grading.3.saturation", "全局 · 饱和度", 4, 0.0f, 100.0f, 0.0f, 0.0f},
        {"grading.3.luminance", "全局 · 亮度", 4, -100.0f, 100.0f, 1.0f, 0.0f},
        {"calibrationHue.0", "红原色 · 色相", 5, -100.0f, 100.0f, 1.0f, 0.0f},
        {"calibrationSaturation.0", "红原色 · 饱和度", 5, -100.0f, 100.0f, 1.0f, 0.0f},
        {"calibrationHue.1", "绿原色 · 色相", 5, -100.0f, 100.0f, 1.0f, 0.0f},
        {"calibrationSaturation.1", "绿原色 · 饱和度", 5, -100.0f, 100.0f, 1.0f, 0.0f},
        {"calibrationHue.2", "蓝原色 · 色相", 5, -100.0f, 100.0f, 1.0f, 0.0f},
        {"calibrationSaturation.2", "蓝原色 · 饱和度", 5, -100.0f, 100.0f, 1.0f, 0.0f},
    };
    return p;
}
const Parameter* parameter(std::string_view k) {
    for (const auto& p : parameters())
        if (p.key == k)
            return &p;
    return nullptr;
}
float value(const Settings& s, std::string_view key) {
    auto copy = s;
    auto* p = field(copy, key);
    return p ? *p : 0;
}
bool setValue(Settings& s, std::string_view key, float amount, bool quantize) {
    const auto* spec = parameter(key);
    auto* p = field(s, key);
    if (!spec || !p || !std::isfinite(amount))
        return false;
    amount = std::clamp(amount, spec->minimum, spec->maximum);
    if (quantize && spec->step > 0)
        amount = std::clamp(std::round(amount / spec->step) * spec->step, spec->minimum, spec->maximum);
    *p = amount;
    return true;
}
bool setCurve(Settings& s, int channel, std::span<const veyra::engine::ColorCurvePoint> points) {
    if (channel < 0 || channel > 3 || points.size() < 2 || points.size() > 8)
        return false;
    auto next = s;
    auto& c = next.curves[channel];
    c.reset();
    c.count = int(points.size());
    std::copy(points.begin(), points.end(), c.points.begin());
    if (!validate(next).empty())
        return false;
    s = next;
    return true;
}
bool resetGroup(Settings& s, int group) {
    if (group < -1 || group > 7)
        return false;
    if (group == -1) {
        bool enabled = s.enabled;
        s = Settings{};
        s.enabled = enabled;
        return true;
    }
    for (const auto& p : parameters())
        if (p.group == group)
            setValue(s, p.key, p.defaultValue, false);
    if (group == 2)
        for (auto& c : s.curves)
            c.reset();
    if (group == 3)
        s.blackWhite = false;
    if (group == 6) {
        s.clearLut();
        s.lutInputSpace = 0;
    }
    if (group < 7)
        s.groupBypassMask &= ~(1u << group);
    return true;
}
std::string validate(const Settings& s) {
    if (s.groupBypassMask > 127)
        return "invalid bypass mask";
    if (auto e = s.validate(); !e.empty())
        return e;
    auto name = s.lutNameString();
    if (name == L"." || name == L".." || name.find(L'\0') != std::wstring::npos)
        return "invalid LUT file name";
    return {};
}
std::string toUtf8(std::wstring_view text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        uint32_t c = uint32_t(text[i]);
        if constexpr (sizeof(wchar_t) == 2) {
            if (c >= 0xd800 && c <= 0xdbff) {
                if (++i >= text.size())
                    return {};
                uint32_t low = uint32_t(text[i]);
                if (low < 0xdc00 || low > 0xdfff)
                    return {};
                c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
            }
        }
        if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
            return {};
        if (c < 0x80)
            out.push_back(char(c));
        else if (c < 0x800) {
            out.push_back(char(0xc0 | (c >> 6)));
            out.push_back(char(0x80 | (c & 63)));
        } else if (c < 0x10000) {
            out.push_back(char(0xe0 | (c >> 12)));
            out.push_back(char(0x80 | ((c >> 6) & 63)));
            out.push_back(char(0x80 | (c & 63)));
        } else {
            out.push_back(char(0xf0 | (c >> 18)));
            out.push_back(char(0x80 | ((c >> 12) & 63)));
            out.push_back(char(0x80 | ((c >> 6) & 63)));
            out.push_back(char(0x80 | (c & 63)));
        }
    }
    return out;
}
bool fromUtf8(std::string_view text, std::wstring& out) {
    std::wstring result;
    for (size_t i = 0; i < text.size();) {
        uint32_t c = uint8_t(text[i++]);
        int n = 0;
        uint32_t min = 0;
        if (c < 0x80) {
        } else if (c >= 0xc2 && c <= 0xdf) {
            c &= 31;
            n = 1;
            min = 0x80;
        } else if (c >= 0xe0 && c <= 0xef) {
            c &= 15;
            n = 2;
            min = 0x800;
        } else if (c >= 0xf0 && c <= 0xf4) {
            c &= 7;
            n = 3;
            min = 0x10000;
        } else
            return false;
        while (n--) {
            if (i == text.size())
                return false;
            uint32_t b = uint8_t(text[i++]);
            if ((b & 0xc0) != 0x80)
                return false;
            c = (c << 6) | (b & 63);
        }
        if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff) || c == 0)
            return false;
        if constexpr (sizeof(wchar_t) == 2) {
            if (c > 0xffff) {
                c -= 0x10000;
                result.push_back(wchar_t(0xd800 + (c >> 10)));
                result.push_back(wchar_t(0xdc00 + (c & 1023)));
                continue;
            }
        }
        result.push_back(wchar_t(c));
    }
    out = std::move(result);
    return true;
}
std::string encodeSettings(const Settings& s) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    veyra::engine::writeColorSettings(out, s, toUtf8(s.lutNameString()));
    return out.str();
}
bool decodeSettings(std::string_view text, Settings& out, std::string& error, int schema) {
    if (text.size() > 65536) {
        error = "parameters exceed 64 KiB";
        return false;
    }
    Settings next;
    std::string lut;
    std::istringstream in{std::string(text)};
    in.imbue(std::locale::classic());
    if (!veyra::engine::readColorSettings(in, next, lut, schema)) {
        error = "invalid colour parameters";
        return false;
    }
    std::wstring wide;
    if (!fromUtf8(lut, wide) || !next.setLutName(wide)) {
        error = "invalid LUT name";
        return false;
    }
    in >> std::ws;
    if (!in.eof()) {
        error = "trailing parameter data";
        return false;
    }
    if (auto e = validate(next); !e.empty()) {
        error = e;
        return false;
    }
    out = next;
    error.clear();
    return true;
}
} // namespace bc
