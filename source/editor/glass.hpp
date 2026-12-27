// Decals on the windows. Glass isn't on the paint job's picture, so they get a film of their own: thin sheets that follow
// each window a few millimeters outside of it, with a picture that is clear where there is no decal and where the glass ends.
#pragma once
#include "car3d.hpp"
namespace car3d {
struct Window { int kind = 0; F3 c, u, v, n; int w = 0, h = 0; float u0 = 0, v0 = 0; std::vector<float> z; std::vector<uint8_t> on; std::vector<F3> N; static constexpr float CELL = .004f; };  // seen straight from outside: how far out the glass is, and where there is any
struct Film { int kind = 0; bool any = false; F3 c; std::vector<F3> P, N; std::vector<float> U; std::vector<uint8_t> px; };  // P: from c, along the car's own directions; 9 x 9 of them, from the lower left. px: DOTS x DOTS, color and how solid
constexpr int DOTS = 256, STEPS = 8; constexpr float EDGE_ = .03f, ABOVE = .004f;

inline std::vector<Window> find_windows(const Car& car) {
    const Mesh& m = car.m; std::vector<Window> out; if (!car.skin.ok) return out; std::vector<int> up(m.P.size()); std::unordered_map<uint64_t, int> at; std::vector<int> g; for (size_t t = 0; t < m.T.size(); ++t) if (m.kind[t] == GLASS && !m.away[t]) g.push_back((int)t);
    for (int t : g) for (uint32_t i : m.T[t]) { const F3 p = m.P[i] - m.lo; const uint64_t k = (uint64_t)std::lround(p.x * 500 + 1000) << 40 | (uint64_t)std::lround(p.y * 500 + 1000) << 20 | (uint64_t)std::lround(p.z * 500 + 1000); up[i] = at.try_emplace(k, (int)i).first->second; }
    const auto find = [&](int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }; for (int t : g) { const int a = find(m.T[t][0]); for (int j = 1; j < 3; ++j) { const int b = find(m.T[t][j]); if (a != b) up[b] = find(a); } }
    std::unordered_map<int, std::vector<int>> parts; const F3 mid{0, (m.lo.y + m.hi.y) / 2, (m.lo.z + m.hi.z) / 2 - .3f};
    for (int t : g) { const auto& T = m.T[t]; const F3 c = (m.P[T[0]] + m.P[T[1]] + m.P[T[2]]) * (1 / 3.f); F3 a = c - mid; a.y *= .45f; if (dot(m.N[T[0]] + m.N[T[1]] + m.N[T[2]], a) > 0) parts[find(T[0])].push_back(t); }  // the inside of the glass doesn't count
    for (auto& [r, list] : parts) {
        double area = 0; F3 c, n; for (int t : list) { const auto& T = m.T[t]; const F3 q = cross(m.P[T[1]] - m.P[T[0]], m.P[T[2]] - m.P[T[0]]); const float a = std::sqrt(dot(q, q)) / 2; area += a; c = c + (m.P[T[0]] + m.P[T[1]] + m.P[T[2]]) * (a / 3); n = n + unit(m.N[T[0]] + m.N[T[1]] + m.N[T[2]]) * a; }
        if (area < .02) continue; c = c * (float)(1 / area); n = unit(n); if (c.z < car.skin.high.at(c.y) + .02f) continue;  // lights and the like
        Window w; w.c = c; w.n = n; w.kind = n.z > .9f && std::fabs(n.y) < .2f ? P_ROOF : std::fabs(n.x) > std::fabs(n.y) ? (n.x < 0 ? P_LEFT : P_RIGHT) : n.y > 0 ? P_WIND : P_REAR; w.u = unit(cross(w.kind == P_ROOF ? F3{0, 1, 0} : F3{0, 0, 1}, n)); w.v = cross(n, w.u);
        float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f; for (int t : list) for (uint32_t i : m.T[t]) { const F3 p = m.P[i] - c; const float a = dot(p, w.u), b = dot(p, w.v); a0 = std::min(a0, a); a1 = std::max(a1, a); b0 = std::min(b0, b); b1 = std::max(b1, b); }
        if (a1 - a0 > 6 || b1 - b0 > 4) continue; w.u0 = a0; w.v0 = b0; w.w = (int)((a1 - a0) / Window::CELL) + 1; w.h = (int)((b1 - b0) / Window::CELL) + 1; w.z.assign((size_t)w.w * w.h, -1e9f); w.on.assign(w.z.size(), 0); w.N.assign(w.z.size(), n);
        for (int t : list) { float x[3], y[3], z[3]; for (int j = 0; j < 3; ++j) { const F3 p = m.P[m.T[t][j]] - c; x[j] = (dot(p, w.u) - a0) / Window::CELL - .5f; y[j] = (dot(p, w.v) - b0) / Window::CELL - .5f; z[j] = dot(p, n); } const float d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2]); if (std::fabs(d) < 1e-9f) continue;
            for (int j = std::max(0, (int)std::ceil(std::min({y[0], y[1], y[2]}))); j <= std::min(w.h - 1, (int)std::floor(std::max({y[0], y[1], y[2]}))); ++j) for (int i = std::max(0, (int)std::ceil(std::min({x[0], x[1], x[2]}))); i <= std::min(w.w - 1, (int)std::floor(std::max({x[0], x[1], x[2]}))); ++i) { const float p = ((y[1] - y[2]) * (i - x[2]) + (x[2] - x[1]) * (j - y[2])) / d, q = ((y[2] - y[0]) * (i - x[2]) + (x[0] - x[2]) * (j - y[2])) / d; if (p < -.001f || q < -.001f || p + q > 1.001f) continue; const size_t k = (size_t)j * w.w + i; const float h = p * z[0] + q * z[1] + (1 - p - q) * z[2]; if (h <= w.z[k]) continue; w.z[k] = h; w.on[k] = 1; const auto& T = m.T[t]; w.N[k] = unit(m.N[T[0]] * p + m.N[T[1]] * q + m.N[T[2]] * (1 - p - q)); } }
        // beyond the glass the film goes on the way it bends: a curved sheet laid through all of it
        double A[6][7] = {}; for (int j = 0; j < w.h; j += 3) for (int i = 0; i < w.w; i += 3) if (const size_t k = (size_t)j * w.w + i; w.on[k]) { const double x = a0 + i * Window::CELL, y = b0 + j * Window::CELL, q[7] = {1, x, y, x * x, x * y, y * y, w.z[k]}; for (int a = 0; a < 6; ++a) for (int b = 0; b < 7; ++b) A[a][b] += q[a] * q[b]; }
        for (int a = 0; a < 6; ++a) A[a][a] += 1e-6; for (int a = 0; a < 6; ++a) { int best = a; for (int b = a; b < 6; ++b) if (std::fabs(A[b][a]) > std::fabs(A[best][a])) best = b; std::swap(A[a], A[best]); for (int b = 0; b < 6; ++b) if (b != a) { const double f = A[b][a] / A[a][a]; for (int e = a; e < 7; ++e) A[b][e] -= f * A[a][e]; } } double S[6]; for (int a = 0; a < 6; ++a) S[a] = A[a][6] / A[a][a];
        const auto sheet = [&](float x, float y) { return (float)(S[0] + S[1] * x + S[2] * y + S[3] * x * x + S[4] * x * y + S[5] * y * y); }; std::vector<float> d(w.z.size(), 0); std::vector<int> go; for (size_t k = 0; k < d.size(); ++k) if (w.on[k]) { d[k] = w.z[k] - sheet(a0 + (k % w.w) * Window::CELL, b0 + (float)(k / w.w) * Window::CELL); go.push_back((int)k); } std::vector<uint8_t> had = w.on;
        for (size_t q = 0; q < go.size(); ++q) { const int k = go[q], x = k % w.w, y = k / w.w; for (int e = 0; e < 4; ++e) { const int X = x + (e == 0) - (e == 1), Y = y + (e == 2) - (e == 3); if (X < 0 || Y < 0 || X >= w.w || Y >= w.h) continue; const int to = Y * w.w + X; if (had[to]) continue; had[to] = 1; d[to] = d[k] * .97f; w.N[to] = w.N[k]; go.push_back(to); } } for (size_t k = 0; k < d.size(); ++k) if (!w.on[k]) w.z[k] = d[k] + sheet(a0 + (k % w.w) * Window::CELL, b0 + (float)(k / w.w) * Window::CELL);
        out.push_back(std::move(w));
    }
    return out;
}
inline std::vector<Film> make_films(const Car& car, const std::vector<Placed>& all, bool blank = false) {  // all the pieces of every window, in the same order for a car whatever is on them. blank: with nothing on them
    std::vector<Film> o; if (!blank && !any_glass(all)) return o; bool some = blank; for (auto& w : find_windows(car)) {
        const float W = w.w * Window::CELL, H = w.h * Window::CELL; const int nx = std::max(1, (int)std::ceil(W / .55f)), ny = std::max(1, (int)std::ceil(H / .5f)); const auto cell = [&](float x, float y) { return (size_t)std::clamp((int)((y - w.v0) / Window::CELL), 0, w.h - 1) * w.w + std::clamp((int)((x - w.u0) / Window::CELL), 0, w.w - 1); };
        const auto deep = [&](float x, float y) { float s = 0; int k = 0; for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) { s += w.z[cell(x + i * Window::CELL, y + j * Window::CELL)]; ++k; } return s / k; };
        for (int q = 0; q < nx * ny; ++q) {
            const float x0 = w.u0 + W * (q % nx) / nx, y0 = w.v0 + H * (q / nx) / ny, pw = W / nx, ph = H / ny; Film f; f.kind = w.kind; f.px.resize(DOTS * DOTS * 4); std::atomic<bool> any{false}; const float gx = pw * (1 + 2 * EDGE_), gy = ph * (1 + 2 * EDGE_), fine = std::max(gx, gy) / DOTS;
            if (!blank) each(16, [&](int band) { for (int j = DOTS / 16 * band; j < DOTS / 16 * (band + 1); ++j) for (int i = 0; i < DOTS; ++i) {
                float s[4] = {}; for (int e = 0; e < 4; ++e) { const float x = x0 - pw * EDGE_ + gx * (i + .25f + .5f * (e & 1)) / DOTS, y = y0 + ph * (1 + EDGE_) - gy * (j + .25f + .5f * (e / 2)) / DOTS; if (x < w.u0 || y < w.v0 || x >= w.u0 + W || y >= w.v0 + H) continue; const size_t k = cell(x, y); if (!w.on[k]) continue; float c[4] = {}; put_glass(all, car.skin, w.kind, w.c + w.u * x + w.v * y + w.n * w.z[k], w.N[k], fine, c); for (int h = 0; h < 4; ++h) s[h] += c[h] / 4; }
                uint8_t* to = &f.px[((size_t)j * DOTS + i) * 4]; if (s[3] > .004f) { for (int h = 0; h < 3; ++h) to[h] = (uint8_t)std::lround(std::clamp(s[h] / s[3], 0.f, 1.f) * 255); to[3] = (uint8_t)std::lround(std::clamp(s[3], 0.f, 1.f) * 255); if (to[3] > 8) any = true; } } });
            some = some || any; f.any = any; const float cx = x0 + pw / 2, cy = y0 + ph / 2; f.c = w.c + w.u * cx + w.v * cy + w.n * deep(cx, cy);
            for (int j = 0; j <= STEPS; ++j) for (int i = 0; i <= STEPS; ++i) { const float a = (float)i / STEPS, b = (float)j / STEPS, x = x0 + pw * a, y = y0 + ph * b; const F3 n = w.N[cell(x, y)]; f.P.push_back(w.c + w.u * x + w.v * y + w.n * (deep(x, y) + ABOVE) - f.c); f.N.push_back(n); f.U.push_back((a + EDGE_) / (1 + 2 * EDGE_)); f.U.push_back((1 - b + EDGE_) / (1 + 2 * EDGE_)); }
            o.push_back(std::move(f)); }
    }
    if (!some) o.clear(); return o;
}
}  // namespace car3d
