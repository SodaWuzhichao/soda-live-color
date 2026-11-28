#include "core/ColorDocument.h"
#include "core/ReferenceRenderer.h"
#include <cmath>
#include <cstdio>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
using namespace bc;
void require(bool condition, const char* label) {
    if (!condition)
        throw std::runtime_error(label);
    std::printf("PASS %s\n", label);
}
float maximumDifference(const Image& a, const Image& b) {
    float diff = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i)
        for (int c = 0; c < 4; ++c)
            diff = std::max(diff, std::abs(a.pixels[i][c] - b.pixels[i][c]));
    return diff;
}
int main() {
    try {
        require(parameters().size() == 74, "all 74 reference numeric fields are addressable");
        std::set<std::string> seen;
        for (const auto& p : parameters()) {
            require(seen.insert(p.key).second, "unique field key");
            Settings s;
            require(value(s, p.key) == p.defaultValue, "reference defaults match manifest");
            require(setValue(s, p.key, p.maximum) && value(s, p.key) == p.maximum,
                    "field reaches reference maximum");
            require(setValue(s, p.key, p.minimum) && value(s, p.key) == p.minimum,
                    "field reaches reference minimum");
            require(!setValue(s, p.key, std::numeric_limits<float>::quiet_NaN()), "nonfinite edits rejected");
        }
        Settings rich;
        rich.enabled = true;
        for (const auto& p : parameters())
            setValue(rich, p.key, (p.minimum + p.maximum) * .37f, false);
        rich.blackWhite = true;
        rich.groupBypassMask = 65;
        std::wstring wide;
        require(fromUtf8("人像测试.cube", wide) && rich.setLutName(wide), "UTF8 LUT name accepted");
        rich.curves[0].count = 3;
        rich.curves[0].points[1] = {.4f, .6f};
        rich.curves[0].points[2] = {1, 1};
        Settings decoded;
        std::string error;
        require(decodeSettings(encodeSettings(rich), decoded, error) && decoded == rich,
                "full parameter state round trips exactly");
        Look look{"人像预设", rich}, parsed;
        require(decodeLook(encodeLook(look), parsed, error) && parsed.settings == rich &&
                    parsed.name == look.name,
                "Veyra vpcolor v2 round trip");
        Look unchanged = parsed;
        require(!decodeLook(encodeLook({"bad\nname", rich}), parsed, error) && parsed.name == unchanged.name,
                "invalid control characters cannot poison preset library");
        Settings sentinel;
        sentinel.exposure = 2;
        auto invalid = encodeSettings(rich) + " junk";
        require(!decodeSettings(invalid, sentinel, error) && sentinel.exposure == 2,
                "invalid import leaves destination untouched");
        rich.groupBypassMask = 128;
        require(!validate(rich).empty(), "unknown bypass bits rejected");
        std::wstring emoji;
        require(fromUtf8("人像😀.cube", emoji) && toUtf8(emoji) == "人像😀.cube",
                "Unicode supplementary filename round trip across wchar widths");
        require(!fromUtf8(std::string("\xc0\x80", 2), emoji), "overlong UTF8 rejected");
        ColorDocument doc;
        Settings s;
        s.enabled = true;
        s.exposure = 1;
        doc.commit(s, true, 1000);
        s.exposure = 2;
        doc.commit(s, true, 1100);
        require(doc.undo() && doc.settings() == Settings{}, "coalesced drag undoes in one step");
        require(doc.redo() && doc.settings().exposure == 2, "redo restores final drag value");
        s.exposure = 3;
        doc.commit(s, false, 1200);
        require(!doc.canRedo(), "new edit clears redo branch");
        for (int g = 0; g < 8; ++g) {
            auto a = doc.settings();
            a.groupBypassMask = 127;
            setValue(a, parameters()[size_t(g)].key, 10);
            require(resetGroup(a, g) && a.enabled, "group reset preserves enabled");
            if (g < 7)
                require((a.groupBypassMask & (1u << g)) == 0, "group reset clears matching bypass only");
        }
        Image input{17, 13, std::vector<Pixel>(17 * 13)};
        for (int y = 0; y < 13; ++y)
            for (int x = 0; x < 17; ++x)
                input.pixels[size_t(y) * 17 + x] = {float(x) / 17, float(y) / 13, .18f, .35f};
        input.pixels[0] = {-.02f, 0, 4, 0};
        Settings neutral;
        neutral.enabled = true;
        require(maximumDifference(input, renderReference(input, neutral)) == 0,
                "enabled neutral is exact CPU no-op including negative/HDR/alpha");
        neutral.exposure = 1;
        auto gain = renderReference(input, neutral);
        bool exact = true;
        for (size_t i = 0; i < input.pixels.size(); ++i) {
            for (int c = 0; c < 3; ++c)
                exact &= gain.pixels[i][c] == input.pixels[i][c] * 2;
            exact &= gain.pixels[i][3] == input.pixels[i][3];
        }
        require(exact, "pure exposure follows exact linear fast path and preserves alpha");
        Settings mono;
        mono.enabled = true;
        mono.blackWhite = true;
        auto bw = renderReference(input, mono);
        bool grey = true;
        for (auto& p : bw.pixels)
            grey &= std::abs(p[0] - p[1]) < 1e-6f && std::abs(p[1] - p[2]) < 1e-6f;
        require(grey, "black-white mode produces monochrome");
        for (int g = 0; g < 3; ++g) {
            Settings detail;
            detail.enabled = true;
            if (g == 0)
                detail.texture = 50;
            if (g == 1)
                detail.clarity = 50;
            if (g == 2)
                detail.dehaze = 50;
            auto out = renderReference(input, detail);
            bool finite = out.valid();
            for (size_t i = 0; i < out.pixels.size(); ++i) {
                for (auto v : out.pixels[i])
                    finite &= std::isfinite(v);
                finite &= out.pixels[i][3] == input.pixels[i][3];
            }
            require(finite && maximumDifference(input, out) > 1e-5,
                    "spatial control has real finite effect on odd dimensions and preserves alpha");
        }
        auto identityCube = [] {
            std::ostringstream o;
            o << "LUT_3D_SIZE 2\n";
            for (int b = 0; b < 2; ++b)
                for (int g = 0; g < 2; ++g)
                    for (int r = 0; r < 2; ++r)
                        o << r << ' ' << g << ' ' << b << '\n';
            return o.str();
        };
        auto lut = veyra::engine::parseCube(identityCube());
        require(lut.valid(), "cube parser accepts reference red-fastest layout");
        require(!veyra::engine::parseCube("LUT_3D_SIZE 2\n0 0 nan\n").valid(),
                "cube parser rejects invalid counts/nonfinite values");
        auto one = veyra::engine::parseCube("LUT_1D_SIZE 2\n0 0 0\n1 1 1\n");
        require(one.valid() && one.size == 32, "1D cube expands to frozen 32 cubed representation");
        auto domain =
            veyra::engine::parseCube("LUT_1D_SIZE 2\nDOMAIN_MIN -1 -1 -1\nDOMAIN_MAX 2 2 2\n0 0 0\n1 1 1\n");
        auto normalized = veyra::engine::normalizeCubeDomain(domain);
        require(normalized.rgb == domain.rgb && normalized.domainMin[0] == 0 && normalized.domainMax[0] == 1,
                "frozen DOMAIN bookkeeping behavior retained");
        Settings enabled;
        enabled.enabled = true;
        enabled.setLutName(L"identity.cube");
        enabled.lutInputSpace = 1;
        Image opaque{3, 1, {{.1f, .2f, .3f, 1}, {.5f, .4f, .1f, 1}, {1, 1, 1, 1}}};
        auto output = renderReference(opaque, enabled, &lut);
        require(maximumDifference(opaque, output) < .001,
                "identity tetrahedral LUT and sRGB domain round trip");
        Settings missing;
        missing.enabled = true;
        missing.setLutName(L"absent.cube");
        require(maximumDifference(opaque, renderReference(opaque, missing, nullptr)) == 0,
                "unresolved LUT does not poison neutral render");
        std::puts("PASS core behavior");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
}
