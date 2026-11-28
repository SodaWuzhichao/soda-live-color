// Shader-math port from frozen Veyra ColorGrade.hlsli / ColorDetail*.hlsl.
#include "core/ReferenceRenderer.h"
#include <algorithm>
#include <cmath>
namespace bc {
namespace {
using V = std::array<float, 3>;
float sat(float x) {
    return std::clamp(x, 0.f, 1.f);
}
float mix(float a, float b, float t) {
    return a + (b - a) * t;
}
float sign(float x) {
    return x > 0 ? 1.f : x < 0 ? -1.f : 0.f;
}
float logEncode(float x) {
    return std::log2(std::max(x, 1e-5f) / .18f) / 10.f + .5f;
}
float logDecode(float x) {
    return .18f * std::exp2((x - .5f) * 10.f);
}
float luma(V c) {
    return c[0] * .2126f + c[1] * .7152f + c[2] * .0722f;
}
float pqEncode(float x) {
    const float p = std::pow(std::max(x, 0.f), 2610.f / 16384.f);
    return std::pow((3424.f / 4096.f + 2413.f / 128.f * p) / (1 + 2392.f / 128.f * p), 2523.f / 32.f);
}
float pqDecode(float x) {
    const float p = std::pow(std::max(x, 0.f), 32.f / 2523.f);
    return std::pow(std::max(p - 3424.f / 4096.f, 0.f) / std::max(2413.f / 128.f - 2392.f / 128.f * p, 1e-6f),
                    16384.f / 2610.f);
}
template <size_t N> Pixel sample(const std::array<float, N>& data, float t) {
    constexpr size_t count = N / 4;
    const float x = sat(t) * float(count - 1);
    size_t lo = size_t(std::floor(x)), hi = std::min(lo + 1, count - 1);
    Pixel p;
    for (size_t c = 0; c < 4; ++c)
        p[c] = mix(data[lo * 4 + c], data[hi * 4 + c], x - float(lo));
    return p;
}
V rgbToHsv(V c) {
    float hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]}), d = hi - lo, h = 0;
    if (d > 1e-6f) {
        if (hi == c[0])
            h = 60 * std::fmod((c[1] - c[2]) / d + 6, 6);
        else if (hi == c[1])
            h = 60 * ((c[2] - c[0]) / d + 2);
        else
            h = 60 * ((c[0] - c[1]) / d + 4);
    }
    return {h, d / std::max(hi, 1e-5f), hi};
}
V hsvToRgb(V hsv) {
    float h = (hsv[0] / 360 - std::floor(hsv[0] / 360)) * 6, c = hsv[2] * hsv[1],
          x = c * (1 - std::abs(std::fmod(h, 2) - 1)), m = hsv[2] - c;
    V rgb;
    if (h < 1)
        rgb = {c, x, 0};
    else if (h < 2)
        rgb = {x, c, 0};
    else if (h < 3)
        rgb = {0, c, x};
    else if (h < 4)
        rgb = {0, x, c};
    else if (h < 5)
        rgb = {x, 0, c};
    else
        rgb = {c, 0, x};
    for (auto& v : rgb)
        v += m;
    return rgb;
}
V lutSample(const veyra::engine::ColorLutData& lut, V p) {
    int base[3];
    V f;
    for (int c = 0; c < 3; ++c) {
        float x = sat(p[c]) * (lut.size - 1);
        base[c] = std::min(int(std::floor(x)), lut.size - 2);
        f[c] = x - base[c];
    }
    auto load = [&](const std::array<int, 3>& offset) {
        V r;
        size_t idx = (size_t(base[2] + offset[2]) * lut.size * lut.size +
                      size_t(base[1] + offset[1]) * lut.size + size_t(base[0] + offset[0])) *
                     3;
        for (int c = 0; c < 3; ++c)
            r[c] = lut.rgb[idx + c];
        return r;
    };
    std::array<int, 3> order{0, 1, 2};
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return f[a] > f[b]; });
    std::array<int, 3> offset{0, 0, 0};
    V prev = load(offset), result = prev;
    for (int axis : order) {
        offset[axis] = 1;
        V next = load(offset);
        for (int c = 0; c < 3; ++c)
            result[c] += f[axis] * (next[c] - prev[c]);
        prev = next;
    }
    return result;
}
V grade(V rgb, const Tables& t, const veyra::engine::ColorLutData* lut) {
    if (t.identity)
        return rgb;
    if (t.exposureOnly) {
        for (auto& v : rgb)
            v *= std::exp2(t.exposure);
        return rgb;
    }
    V original = rgb;
    for (int r = 0; r < 3; ++r)
        rgb[r] = (t.matrix[r * 3] * original[0] + t.matrix[r * 3 + 1] * original[1] +
                  t.matrix[r * 3 + 2] * original[2]) *
                 std::exp2(t.exposure);
    for (int c = 0; c < 3; ++c) {
        float x = logEncode(rgb[c]);
        if (x >= 0 && x <= 1)
            rgb[c] = logDecode(sat(sample(t.curve, x)[c]));
    }
    V encoded;
    for (int c = 0; c < 3; ++c)
        encoded[c] = sign(rgb[c]) * std::pow(std::abs(rgb[c]), 1.f / 2.2f);
    V hsv = rgbToHsv(encoded);
    Pixel response = sample(t.hue, hsv[0] / 360);
    if (t.blackWhite) {
        float grey = std::max(0.f, luma(encoded) * std::max(0.f, 1 + response[3] * .01f));
        rgb.fill(std::pow(grey, 2.2f));
    } else {
        auto mixed =
            hsvToRgb({hsv[0] + response[0], std::clamp(hsv[1] * response[1], 0.f, std::max(1.f, hsv[1])),
                      std::max(hsv[2] * response[2], 0.f)});
        for (int c = 0; c < 3; ++c)
            rgb[c] = sign(mixed[c]) * std::pow(std::abs(mixed[c]), 2.2f);
    }
    auto gain = sample(t.lum, logEncode(rgb[1]));
    for (int c = 0; c < 3; ++c)
        rgb[c] *= gain[c];
    float y = luma(rgb), hi = std::max({rgb[0], rgb[1], rgb[2]}), lo = std::min({rgb[0], rgb[1], rgb[2]});
    float s = sat((hi - lo) / std::max(hi, 1e-5f));
    float scale = std::max(1 + t.saturation / 100 + t.vibrance / 100 * (1 - s), 0.f);
    for (auto& v : rgb)
        v = mix(y, v, scale);
    if (lut && lut->valid() && t.lutStrength > 0) {
        V coord;
        for (int c = 0; c < 3; ++c) {
            float safe = std::max(rgb[c], 0.f);
            coord[c] = t.lutInputSpace == 1   ? srgbEncode(std::min(safe, 1.f))
                       : t.lutInputSpace == 2 ? pqEncode(safe)
                                              : sat(logEncode(safe));
        }
        V output = lutSample(*lut, coord);
        for (int c = 0; c < 3; ++c) {
            float decoded = t.lutInputSpace == 1   ? srgbDecode(output[c])
                            : t.lutInputSpace == 2 ? pqDecode(output[c])
                                                   : logDecode(output[c]);
            rgb[c] = mix(rgb[c], decoded, sat(t.lutStrength));
        }
    }
    return rgb;
}
Pixel at(const Image& im, int x, int y) {
    return im.pixels[size_t(std::clamp(y, 0, im.height - 1)) * im.width + std::clamp(x, 0, im.width - 1)];
}
float logLuma(Pixel p) {
    return std::log2(std::max(
        .2126f * std::max(p[0], 0.f) + .7152f * std::max(p[1], 0.f) + .0722f * std::max(p[2], 0.f), 1e-4f));
}
void detail(Image& im, const Settings& s) {
    const int block = std::clamp(im.height / 135, 4, 32), w = (im.width + block - 1) / block,
              h = (im.height + block - 1) / block;
    Image low{w, h, std::vector<Pixel>(size_t(w) * h)};
    int step = std::max(1, block / 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float sum = 0, minDark = 1e9f, count = 0;
            for (int dy = step / 2; dy < block; dy += step)
                for (int dx = step / 2; dx < block; dx += step) {
                    auto c = at(im, x * block + dx, y * block + dy);
                    sum += logLuma(c);
                    minDark = std::min(minDark, std::max(0.f, std::min({c[0], c[1], c[2]})));
                    ++count;
                }
            low.pixels[size_t(y) * w + x] = {sum / count, minDark, 0, 1};
        }
    const float weights[]{.1974f, .1747f, .1210f, .0656f, .0278f};
    for (int pass = 0; pass < 2; ++pass) {
        Image next = low;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                Pixel sum = at(low, x, y);
                for (auto& v : sum)
                    v *= weights[0];
                float total = weights[0];
                for (int i = 1; i < 5; ++i) {
                    auto a = at(low, x + (pass == 0 ? i : 0), y + (pass == 1 ? i : 0)),
                         b = at(low, x - (pass == 0 ? i : 0), y - (pass == 1 ? i : 0));
                    for (int c = 0; c < 4; ++c)
                        sum[c] += (a[c] + b[c]) * weights[i];
                    total += 2 * weights[i];
                }
                for (auto& v : sum) {
                    v /= total;
                }
                next.pixels[size_t(y) * w + x] = sum;
            }
        low = std::move(next);
    }
    Image input = im;
    const int ring = 2 * std::max(1, (im.height + 540) / 1080);
    const int taps[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, 1}, {-1, 1}, {1, -1}};
    for (int y = 0; y < im.height; ++y)
        for (int x = 0; x < im.width; ++x) {
            auto c = at(input, x, y);
            float lum = logLuma(c), delta = 0;
            if (s.texture != 0) {
                float ringSum = 0;
                for (auto& tap : taps)
                    ringSum += logLuma(at(input, x + tap[0] * ring, y + tap[1] * ring));
                delta += s.texture / 100 * .9f * (lum - ringSum / 8);
            }
            float gx = (x + .5f) / block - .5f, gy = (y + .5f) / block - .5f;
            int ix = int(std::floor(gx)), iy = int(std::floor(gy));
            float fx = gx - ix, fy = gy - iy;
            auto a = at(low, ix, iy), b = at(low, ix + 1, iy), d = at(low, ix, iy + 1),
                 e = at(low, ix + 1, iy + 1);
            Pixel base;
            for (int k = 0; k < 4; ++k)
                base[k] = mix(mix(a[k], b[k], fx), mix(d[k], e[k], fx), fy);
            if (s.clarity != 0) {
                float m = sat((lum + 8) / 9), mid = sat(1 - (2 * m - 1) * (2 * m - 1));
                delta += s.clarity / 100 * .7f * (lum - base[0]) * mid;
            }
            for (int k = 0; k < 3; ++k)
                c[k] *= std::exp2(std::clamp(delta, -1.5f, 1.5f));
            if (s.dehaze > 0) {
                float own = std::min({c[0], c[1], c[2]}),
                      v = s.dehaze / 100 * std::min(.9f * sat(base[1]) + .03f, .5f * std::max(own, 0.f));
                for (int k = 0; k < 3; ++k) {
                    float clipped = std::min(c[k], 1.f);
                    c[k] = (clipped - v) / (1 - v) + (c[k] - clipped);
                }
            } else if (s.dehaze < 0) {
                float t = 1 + .3f * s.dehaze / 100;
                for (int k = 0; k < 3; ++k)
                    c[k] = c[k] * t + .2f * (1 - t);
            }
            for (int k = 0; k < 3; ++k)
                c[k] = std::max(c[k], 0.f);
            im.pixels[size_t(y) * im.width + x] = c;
        }
}
} // namespace
float srgbDecode(float x) {
    return x <= .04045f ? x / 12.92f : std::pow(std::max((x + .055f) / 1.055f, 0.f), 2.4f);
}
float srgbEncode(float x) {
    return x <= .0031308f ? 12.92f * x : 1.055f * std::pow(std::max(x, 1e-6f), 1 / 2.4f) - .055f;
}
Image renderReference(const Image& input, const Settings& settings, const veyra::engine::ColorLutData* lut) {
    if (!input.valid() || !validate(settings).empty())
        return {};
    if (!settings.enabled)
        return input;
    Settings effective = settings;
    if (effective.hasLut() && (!lut || !lut->valid())) {
        effective.clearLut();
        effective.lutStrength = 100;
        effective.lutInputSpace = 0;
    }
    auto tables = Tables::bake(effective);
    auto noExposure = effective;
    noExposure.exposure = 0;
    tables.exposureOnly = !tables.identity && Tables::bake(noExposure).identity;
    Image out = input;
    for (auto& p : out.pixels) {
        V c = grade({p[0], p[1], p[2]}, tables, lut);
        for (int i = 0; i < 3; ++i)
            p[i] = c[i];
    }
    if (effective.texture != 0 || effective.clarity != 0 || effective.dehaze != 0)
        detail(out, effective);
    return out;
}
} // namespace bc
