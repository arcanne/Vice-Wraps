#pragma once
// Changes to the look of the whole decal: color, sharpness and a gradient over it. The picture itself stays as it is;
// this is worked out again each time it is shown or saved.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
struct Adjust {
    double solid = 100, hue = 0, vivid = 0, light = 0, contrast = 0, sharp = 0;  // solid: percent; hue: degrees; the rest -100 to 100
    double over = 0, angle = 0, middle = 50; Rgb from{255, 190, 30}, to{255, 46, 147}; bool round = false, shaded = false;  // the gradient; shaded: light and dark stay
    bool operator==(const Adjust&) const = default;
    bool colors() const { return hue || vivid || light || contrast || sharp || over > .5; }
    double soft() const { return sharp < 0 ? -sharp / 100 * .02 : 0; }  // how far softening reaches, as a part of the size
};
namespace adjust {
// Three passes of a box are nearly a bell curve. On colors that were multiplied by their alpha.
inline void blur(std::vector<float>& p, int w, int h, float reach) {
    const int r = std::max(1, (int)std::lround(reach)); std::vector<float> line((size_t)std::max(w, h) * 4);
    const auto pass = [&](size_t at, size_t step, int n) {
        float s[4] = {}; const float k = 1.f / (2 * r + 1);
        const auto get = [&](int i, int c) { return i < 0 || i >= n ? 0.f : p[at + i * step + c]; };
        for (int c = 0; c < 4; ++c) for (int i = -r; i <= r; ++i) s[c] += get(i, c);
        for (int i = 0; i < n; ++i) for (int c = 0; c < 4; ++c) { line[(size_t)i * 4 + c] = s[c] * k; s[c] += get(i + r + 1, c) - get(i - r, c); }
        for (int i = 0; i < n; ++i) for (int c = 0; c < 4; ++c) p[at + i * step + c] = std::max(0.f, line[(size_t)i * 4 + c]);
    };
    for (int t = 0; t < 3; ++t) { for (int y = 0; y < h; ++y) pass((size_t)y * w * 4, 4, w); for (int x = 0; x < w; ++x) pass((size_t)x * 4, (size_t)w * 4, h); }
}
inline void apply(const Adjust& a, std::vector<uint8_t>& px, int w, int h, double x0, double y0, double x1, double y1) {  // the box is the decal itself, for the gradient
    if (!a.colors()) return;
    const double size = std::max(x1 - x0, y1 - y0);
    if (a.sharp) {
        std::vector<float> b(px.size()); for (size_t i = 0; i < px.size(); i += 4) { const float t = px[i + 3] / 255.f; for (int c = 0; c < 3; ++c) b[i + c] = px[i + c] * t; b[i + 3] = px[i + 3]; }
        blur(b, w, h, (float)std::max(a.sharp < 0 ? a.soft() * size / 3 : size / 700, .6));
        const float k = (float)(a.sharp / 100 * 2.2);
        for (size_t i = 0; i < px.size(); i += 4) {
            if (b[i + 3] < .5f) { if (a.sharp < 0) px[i + 3] = 0; continue; }
            for (int c = 0; c < 3; ++c) { const float s = b[i + c] / b[i + 3] * 255; px[i + c] = (uint8_t)std::clamp(a.sharp < 0 ? s + .5f : px[i + c] + (px[i + c] - s) * k + .5f, 0.f, 255.f); }
            if (a.sharp < 0) px[i + 3] = (uint8_t)std::clamp(b[i + 3] + .5f, 0.f, 255.f);
        }
    }
    const float turn = (float)a.hue / 60, viv = (float)a.vivid / 100, li = (float)a.light / 100, con = a.contrast < 0 ? 1 + (float)a.contrast / 100 : 1 + (float)a.contrast / 100 * 1.8f;
    const double t = a.angle * 3.14159265358979 / 180, gx = -std::sin(t), gy = std::cos(t), reach = std::max((std::fabs(gx) * (x1 - x0) + std::fabs(gy) * (y1 - y0)) / 2, 1.), cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, far_ = std::max(std::hypot(x1 - x0, y1 - y0) / 2, 1.);
    const float over = (float)(a.over > .5 ? a.over / 100 : 0), mid = (float)std::clamp(a.middle / 100, .02, .98), f[3] = {(float)a.from.r, (float)a.from.g, (float)a.from.b}, g[3] = {(float)a.to.r, (float)a.to.g, (float)a.to.b};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        uint8_t* p = &px[((size_t)y * w + x) * 4]; if (!p[3]) continue;
        float c[3] = {(float)p[0], (float)p[1], (float)p[2]};
        if (turn) {
            const float hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]}), d = hi - lo;
            if (d > 0) {
                float q = hi == c[0] ? (c[1] - c[2]) / d : hi == c[1] ? 2 + (c[2] - c[0]) / d : 4 + (c[0] - c[1]) / d; q += turn; q -= std::floor(q / 6) * 6;
                const auto part = [&](float n) { float m = std::fmod(n + q, 6.f); return hi - d * std::clamp(std::min(m, 4 - m), 0.f, 1.f); };  // back to red, green and blue
                c[0] = part(5); c[1] = part(3); c[2] = part(1);
            }
        }
        if (viv) { const float l = c[0] * .299f + c[1] * .587f + c[2] * .114f; for (float& v : c) v = l + (v - l) * (viv < 0 ? 1 + viv : 1 + viv * 1.5f); }
        if (li) for (float& v : c) v = li > 0 ? v + (255 - v) * li : v * (1 + li);
        if (con != 1) for (float& v : c) v = (v - 128) * con + 128;
        for (float& v : c) v = std::clamp(v, 0.f, 255.f);
        if (over) {
            float s = a.round ? (float)(std::hypot(x + .5 - cx, y + .5 - cy) / far_) : (float)((((x + .5 - cx) * gx + (y + .5 - cy) * gy) / reach + 1) / 2);
            s = std::clamp(s, 0.f, 1.f); s = s < mid ? s / mid * .5f : .5f + (s - mid) / (1 - mid) * .5f;  // where the halfway color is
            const float l = a.shaded ? (std::max({c[0], c[1], c[2]}) * .7f + (c[0] * .299f + c[1] * .587f + c[2] * .114f) * .3f) / 255 : 1;
            for (int k = 0; k < 3; ++k) c[k] += ((f[k] + (g[k] - f[k]) * s) * l - c[k]) * over;
        }
        for (int k = 0; k < 3; ++k) p[k] = (uint8_t)(c[k] + .5f);
    }
}
inline void thin(std::vector<uint8_t>& px, double solid) { if (solid >= 99.5) return; for (size_t i = 3; i < px.size(); i += 4) px[i] = (uint8_t)std::lround(px[i] * solid / 100); }
struct Pair { const wchar_t* n; Rgb a, b; };
inline const Pair PAIRS[] = {{L"Sunset", {255, 190, 30}, {255, 46, 147}}, {L"Vice", {255, 46, 147}, {30, 210, 200}}, {L"Ocean", {90, 230, 255}, {30, 74, 200}}, {L"Fire", {255, 236, 90}, {214, 32, 36}},
    {L"Gold", {255, 236, 150}, {176, 116, 20}}, {L"Chrome", {245, 248, 252}, {92, 102, 118}}, {L"Toxic", {214, 255, 60}, {20, 130, 80}}, {L"Night", {150, 90, 240}, {24, 18, 70}}};
}  // namespace adjust
