// Cracks in a decal on the windshield, where shots went through the glass. The decal lies in front of the glass, so the game's own
// cracks stop at its edge: these go on across it. Used while the game runs, on a thread of its own.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
namespace cracks {
struct P3 { float x = 0, y = 0, z = 0; };
inline P3 operator+(P3 a, P3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline P3 operator-(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P3 operator*(P3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline P3 cross(P3 a, P3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline P3 unit(P3 a) { const float l = std::sqrt(dot(a, a)); return l > 1e-9f ? a * (1 / l) : a; }
constexpr int STEPS = 8, DOTS = 256; constexpr float EDGE = .03f;  // as in glass.hpp
struct Patch { int k = 0; std::array<P3, 81> p; };                 // one sheet of a window: its 9 x 9 corners on the car, from the lower left
inline P3 at(const Patch& q, float a, float b) {                   // 0 to 1 across and up, and a little beyond
    const int i = std::clamp((int)std::floor(a * STEPS), 0, STEPS - 1), j = std::clamp((int)std::floor(b * STEPS), 0, STEPS - 1); const float s = a * STEPS - i, t = b * STEPS - j; const P3* p = &q.p[j * 9 + i];
    return (p[0] * (1 - s) + p[1] * s) * (1 - t) + (p[9] * (1 - s) + p[10] * s) * t;
}
struct Hit { P3 at, u, v; };  // on the glass, and two directions along it
inline bool where(const std::vector<Patch>& all, P3 from, P3 to, Hit& h) {  // where a shot went through; when it ended right at the glass, there
    const P3 way = to - from; const float len = std::sqrt(dot(way, way)); if (!(len > .01f) || !(len < 5000)) return false; float best = 1 + .06f / len; bool got = false; P3 n;
    for (auto& q : all) for (int j = 0; j < STEPS; ++j) for (int i = 0; i < STEPS; ++i) for (int half = 0; half < 2; ++half) {
        const P3 a = q.p[j * 9 + i], b = half ? q.p[j * 9 + i + 10] : q.p[j * 9 + i + 1], c = half ? q.p[j * 9 + i + 9] : q.p[j * 9 + i + 10], e1 = b - a, e2 = c - a, s = cross(way, e2); const float d = dot(e1, s); if (std::fabs(d) < 1e-12f) continue;
        const P3 r = from - a; const float u = dot(r, s) / d; const P3 w = cross(r, e1); const float v = dot(way, w) / d, t = dot(e2, w) / d; if (u < -.001f || v < -.001f || u + v > 1.001f || t < 0 || t >= best) continue; best = t; got = true; h.at = from + way * t; n = unit(cross(e1, e2)); }
    if (!got) { float near_ = .06f * .06f; for (auto& q : all) for (int j = 0; j <= 32; ++j) for (int i = 0; i <= 32; ++i) { const P3 p = at(q, i / 32.f, j / 32.f), d = p - to; if (dot(d, d) >= near_) continue; near_ = dot(d, d); got = true; h.at = p; n = unit(cross(at(q, i / 32.f + .05f, j / 32.f) - p, at(q, i / 32.f, j / 32.f + .05f) - p)); } }
    if (!got) return false; h.u = unit(cross(std::fabs(n.z) > .9f ? P3{0, 1, 0} : P3{0, 0, 1}, n)); h.v = cross(n, h.u); return true;
}
struct Line { float x0, y0, x1, y1, w0, w1, a0, a1; };  // meters from the middle; half as wide as it is, and how bright, at both ends
inline std::vector<Line> star(const Hit& h) {  // always the same one for the same place
    uint32_t s = (uint32_t)(int32_t)std::lround(h.at.x * 500) * 73856093u ^ (uint32_t)(int32_t)std::lround(h.at.y * 500) * 19349663u ^ (uint32_t)(int32_t)std::lround(h.at.z * 500) * 83492791u ^ 0x9E3779B9u;
    const auto r = [&](float a, float b) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return a + (b - a) * (float)(s >> 8) / 16777216.f; }; std::vector<Line> o; const float size = r(.8f, 1.15f), two = 6.2831853f;
    const int rays = (int)r(24, 32); struct Ray { float turn, len; std::vector<std::array<float, 2>> p; }; std::vector<Ray> all;
    for (int i = 0; i < rays; ++i) {
        Ray q; q.turn = two * (i + r(-.38f, .38f)) / rays; const float x = r(0, 1); q.len = size * (.06f + .23f * std::pow(x, 1.5f)); float turn = q.turn, x0 = 0, y0 = 0, d = .004f; const float bright = r(.55f, 1), wide = r(.7f, 1.15f); q.p.push_back({0, 0});
        while (d < q.len) { const float step = r(.012f, .034f), e = std::min(q.len, d + step); turn += r(-.16f, .16f); const float x1 = x0 + std::cos(turn) * (e - d), y1 = y0 + std::sin(turn) * (e - d), a = 1 - d / q.len, b = 1 - e / q.len;
            o.push_back({x0, y0, x1, y1, .0013f * wide * (.3f + .7f * a), .0013f * wide * (.3f + .7f * b), bright * (.16f + .84f * a), bright * (.16f + .84f * b)}); q.p.push_back({x1, y1});
            if (d > .02f && r(0, 1) < .3f) { const float t = turn + (r(0, 1) < .5f ? -1 : 1) * r(.35f, .9f), l = r(.012f, .05f) * size; o.push_back({x1, y1, x1 + std::cos(t) * l, y1 + std::sin(t) * l, .0006f, .0003f, bright * a * .7f, .05f}); }
            x0 = x1; y0 = y1; d = e; if (r(0, 1) < .06f) d += r(.008f, .02f), x0 += std::cos(turn) * .01f, y0 += std::sin(turn) * .01f; }
        all.push_back(std::move(q)); }
    const auto on = [&](const Ray& q, float d, float* o) { float g = 0; for (size_t i = 1; i < q.p.size(); ++i) { const auto &a = q.p[i - 1], &b = q.p[i]; const float l = std::hypot(b[0] - a[0], b[1] - a[1]); if (g + l >= d) { const float k = l > 0 ? (d - g) / l : 0; o[0] = a[0] + (b[0] - a[0]) * k; o[1] = a[1] + (b[1] - a[1]) * k; return true; } g += l; } return false; };
    for (float d : {.012f, .02f, .03f, .043f, .06f, .082f, .11f, .145f}) for (int i = 0; i < rays; ++i) {  // rings, from ray to ray
        const Ray &a = all[i], &b = all[(i + 1) % rays]; const float e = d * size; if (r(0, 1) > (d < .035f ? .8f : .62f - d * 2)) continue; float p[2], q[2]; if (!on(a, e * r(.93f, 1.08f), p) || !on(b, e * r(.93f, 1.08f), q)) continue; const float mx = (p[0] + q[0]) / 2, my = (p[1] + q[1]) / 2, k = r(.97f, 1.05f), c = r(.35f, .85f) * (1 - d * 2.5f);
        o.push_back({p[0], p[1], mx * k, my * k, .0009f, .0008f, c, c}); if (r(0, 1) < .85f) o.push_back({mx * k, my * k, q[0], q[1], .0008f, .0006f, c, c * r(.3f, 1)}); }
    for (int i = 0; i < 90; ++i) { const float t = r(0, two), d = size * .032f * r(0, 1), l = r(.002f, .008f), k = t + r(-1, 1), x = std::cos(t) * d, y = std::sin(t) * d; o.push_back({x, y, x + std::cos(k) * l, y + std::sin(k) * l, r(.0008f, .002f), .0005f, r(.4f, 1), r(.1f, .7f)}); }  // crushed glass in the middle
    return o;
}
// How bright the cracks are at each dot of a sheet's picture. True when any of them from `fresh` on comes to lie where there is a decal.
inline bool draw(const Patch& q, const std::vector<Hit>& hits, size_t fresh, const std::vector<uint8_t>& solid, std::vector<float>& o) {
    o.assign(DOTS * DOTS, 0); bool any = false; const auto spot = [&](float i, float j) { return at(q, i / DOTS * (1 + 2 * EDGE) - EDGE, 1 + EDGE - j / DOTS * (1 + 2 * EDGE)); }; const P3 mid = at(q, .5f, .5f); float reach = 0; for (auto& p : q.p) { const P3 d = p - mid; reach = std::max(reach, dot(d, d)); } reach = std::sqrt(reach);
    const P3 across = at(q, 1, .5f) - at(q, 0, .5f), up = at(q, .5f, 1) - at(q, .5f, 0); const float dot_ = std::max(std::sqrt(dot(across, across)), std::sqrt(dot(up, up))) * (1 + 2 * EDGE) / DOTS;
    for (size_t n = 0; n < hits.size(); ++n) {
        const Hit& h = hits[n]; { const P3 d = h.at - mid; if (std::sqrt(dot(d, d)) > reach + .34f) continue; } const auto lines = star(h); std::vector<float> X(DOTS * DOTS), Y(DOTS * DOTS);
        constexpr int C = 8; constexpr int G = DOTS / C; std::vector<float> gx((G + 1) * (G + 1)), gy(gx.size()); for (int j = 0; j <= G; ++j) for (int i = 0; i <= G; ++i) { const P3 d = spot((float)i * C, (float)j * C) - h.at; gx[j * (G + 1) + i] = dot(d, h.u); gy[j * (G + 1) + i] = dot(d, h.v); }
        for (int cj = 0; cj < G; ++cj) for (int ci = 0; ci < G; ++ci) {  // a square of 8 x 8 dots, and the lines that come near_ it
            const int c0 = cj * (G + 1) + ci, id[4] = {c0, c0 + 1, c0 + G + 1, c0 + G + 2}; float a = 1e9f, b = -1e9f, c = 1e9f, d = -1e9f; for (int e : id) { a = std::min(a, gx[e]); b = std::max(b, gx[e]); c = std::min(c, gy[e]); d = std::max(d, gy[e]); } if (a > .32f || b < -.32f || c > .32f || d < -.32f) continue; const float m = dot_ * 1.5f + .002f; static thread_local std::vector<const Line*> near_; near_.clear();
            for (auto& l : lines) if (std::min(l.x0, l.x1) < b + m && std::max(l.x0, l.x1) > a - m && std::min(l.y0, l.y1) < d + m && std::max(l.y0, l.y1) > c - m) near_.push_back(&l); if (near_.empty()) continue;
            for (int j = 0; j < C; ++j) for (int i = 0; i < C; ++i) { const float s = (i + .5f) / C, t = (j + .5f) / C; const auto mix = [&](const std::vector<float>& g) { return (g[id[0]] * (1 - s) + g[id[1]] * s) * (1 - t) + (g[id[2]] * (1 - s) + g[id[3]] * s) * t; }; const float x = mix(gx), y = mix(gy); float clear = 1;
                for (auto* l : near_) { const float ex = l->x1 - l->x0, ey = l->y1 - l->y0, k = std::clamp(((x - l->x0) * ex + (y - l->y0) * ey) / std::max(1e-9f, ex * ex + ey * ey), 0.f, 1.f), dx = x - l->x0 - ex * k, dy = y - l->y0 - ey * k, w = l->w0 + (l->w1 - l->w0) * k, z = std::sqrt(dx * dx + dy * dy); const float cover = std::clamp((w - z) / dot_ + .5f, 0.f, 1.f) * std::min(1.f, .45f + 2 * w / dot_) * (l->a0 + (l->a1 - l->a0) * k); clear *= 1 - cover; }
                const float rr = x * x + y * y; clear *= 1 - .55f * std::exp(-rr / (.011f * .011f)) - .22f * std::exp(-rr / (.03f * .03f)) - .06f * std::exp(-rr / (.07f * .07f)); if (clear > .985f) continue;
                const size_t e = (size_t)(cj * C + j) * DOTS + ci * C + i; o[e] = 1 - (1 - o[e]) * clear; if (n >= fresh && solid[e] > 100) any = true; } } }
    return any;
}
// White glass dust with a hint of green, and a thin shade along it, so that it also shows on white. px: color and how solid, 0 to 255.
inline void paint(std::vector<float>& px, const std::vector<float>& c) {
    for (int j = 0; j < DOTS; ++j) for (int i = 0; i < DOTS; ++i) { const size_t e = (size_t)j * DOTS + i; const float k = c[e], under = std::max({i ? c[e - 1] : 0, j ? c[e - DOTS] : 0, i && j ? c[e - DOTS - 1] : 0}); static const float LIGHT[3] = {196, 216, 210}, DARK[3] = {44, 56, 55};
        const float shade = std::clamp(under - k * .5f, 0.f, 1.f) * .8f; for (int n = 0; n < 3; ++n) { float& v = px[e * 4 + n]; v += (DARK[n] - v) * shade; v += (LIGHT[n] - v) * k * .92f; } }
}
}  // namespace cracks
