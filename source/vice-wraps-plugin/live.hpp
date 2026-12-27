// The decals you are moving, drawn on the car as they will be painted: the car's own shape and the same rules as the paint.
// Nothing here knows about Windows or VISE.
#pragma once
#include "../editor/car3d.hpp"
#include <cstdio>
#include <map>
namespace live {
using namespace car3d;
struct Item { std::string pic; int side = 0, twin = 0, flags = 0; float x = 0, y = 0, w = 1, h = 1, turn = 0, solid = 100; };  // flags: 1, 2 flipped, 8 also on mirrors, 16 on windows
inline bool same(const Item& a, const Item& b) { return a.pic == b.pic && a.side == b.side && a.twin == b.twin && a.flags == b.flags && a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h && a.turn == b.turn && a.solid == b.solid; }
struct Scene { std::string car; F3 eye, at[4]; float sx[4] = {}, sy[4] = {}, light = 1, wide = 1920, high = 1080; std::vector<Item> items; bool box = false; Item chosen; float dot = 0; };  // sx, sy: where at[] is, in dots
inline bool same(const Scene& a, const Scene& b) {  // nothing to draw again
    if (a.car != b.car || a.light != b.light || a.wide != b.wide || a.high != b.high || a.box != b.box || a.dot != b.dot || a.items.size() != b.items.size() || !same(a.chosen, b.chosen) || std::fabs(a.eye.x - b.eye.x) + std::fabs(a.eye.y - b.eye.y) + std::fabs(a.eye.z - b.eye.z) > .0002f) return false;
    for (size_t i = 0; i < a.items.size(); ++i) if (!same(a.items[i], b.items[i])) return false;
    for (int i = 0; i < 4; ++i) { const F3 d = a.at[i] - b.at[i]; if (dot(d, d) > 1e-8f || std::fabs(a.sx[i] - b.sx[i]) + std::fabs(a.sy[i] - b.sy[i]) > .1f) return false; } return true;
}
struct View {  // a place on the car -> dots. From where four places are seen
    F3 eye, r0, r1, r2; bool ok = false;
    bool from(const Scene& s) {
        eye = s.eye; const F3 a = s.at[0] - eye, b = s.at[1] - eye, c = s.at[2] - eye, d = s.at[3] - eye; const double D = dot(a, cross(b, c)); if (std::fabs(D) < 1e-9) return ok = false;
        const double k[3] = {dot(d, cross(b, c)) / D, dot(a, cross(d, c)) / D, dot(a, cross(b, d)) / D}; double m[3][3]; for (int i = 0; i < 3; ++i) { m[0][i] = s.sx[i]; m[1][i] = s.sy[i]; m[2][i] = 1; }
        const auto det = [](const double (&q)[3][3]) { return q[0][0] * (q[1][1] * q[2][2] - q[1][2] * q[2][1]) - q[0][1] * (q[1][0] * q[2][2] - q[1][2] * q[2][0]) + q[0][2] * (q[1][0] * q[2][1] - q[1][1] * q[2][0]); };
        const double E = det(m); if (std::fabs(E) < 1e-6) return ok = false; double g[3]; for (int i = 0; i < 3; ++i) { double q[3][3]; memcpy(q, m, sizeof q); q[0][i] = s.sx[3]; q[1][i] = s.sy[3]; q[2][i] = 1; g[i] = det(q) / E; if (std::fabs(k[i]) < 1e-9) return ok = false; g[i] /= k[i]; }
        // rows of [g0 p0, g1 p1, g2 p2] * inverse[a b c]
        const F3 A = cross(b, c) * (float)(1 / D), B = cross(c, a) * (float)(1 / D), C = cross(a, b) * (float)(1 / D); F3* r[3] = {&r0, &r1, &r2}; for (int i = 0; i < 3; ++i) *r[i] = A * (float)(m[i][0] * g[0]) + B * (float)(m[i][1] * g[1]) + C * (float)(m[i][2] * g[2]);
        if (dot(r2, a) < 0) { r0 = r0 * -1; r1 = r1 * -1; r2 = r2 * -1; } const float n = std::sqrt(dot(r2, r2)); if (!(n > 1e-12f) || !std::isfinite(n)) return ok = false; r0 = r0 * (1 / n); r1 = r1 * (1 / n); r2 = r2 * (1 / n); return ok = true;
    }
    bool see(F3 p, float& x, float& y, float& z) const { const F3 d = p - eye; z = dot(d, r2); if (!(z > .05f)) return false; x = dot(d, r0) / z; y = dot(d, r1) / z; return true; }
};
struct Shown { std::vector<uint8_t> px; int cw = 0, ch = 0; float x = 0, y = 0, w = 0, h = 0; bool any = false; std::vector<float> out; };  // out: the box on the car, three numbers for each: its 9 handles, then its edge
constexpr int BIG_W = 720, BIG_H = 450, SMALL_W = 400, SMALL_H = 250, EDGE = 48;
inline F3 spot(int side, float x, float y, float z) { const Side& s = SIDE[side]; return s.right * x + s.up * y + s.out * z; }
inline void corner(const Item& d, float a, float b, float more, float& x, float& y) { const float t = d.turn * 3.14159265f / 180, c = std::cos(t), n = std::sin(t), lx = a * d.w / 2, ly = b * d.h / 2 - more; x = d.x + lx * c - ly * n; y = d.y - lx * n - ly * c; }  // b: down
struct Studio {
    Car car; std::string name; bool good = false; std::map<std::string, std::shared_ptr<const Image>> pictures;
    std::vector<float> X, Y, Z;
    bool open(const std::string& n, const std::vector<uint8_t>& file) { name = n; car = Car{}; good = !file.empty() && unpack(file, car.m); if (good) car.prepare(); return good; }
    static std::shared_ptr<const Image> picture(const std::vector<uint8_t>& b) { uint32_t h[3]; if (b.size() < 12) return nullptr; memcpy(h, b.data(), 12); if (h[0] != 0x314C5756 || !h[1] || !h[2] || h[1] > 2048 || h[2] > 2048 || b.size() != 12 + (size_t)h[1] * h[2] * 4) return nullptr; return make_image({b.begin() + 12, b.end()}, (int)h[1], (int)h[2]); }
    Decal decal(const Item& i) { Decal d; d.side = i.side; d.x = i.x; d.y = i.y; d.w = i.w; d.h = i.h; d.turn = i.turn; d.solid = i.solid; d.twin = i.twin; d.flip_x = i.flags & 1; d.flip_y = i.flags & 2; d.all = i.flags & 8; d.glass = i.flags & 16; if (auto p = pictures.find(i.pic); p != pictures.end()) d.img = p->second; return d; }
    // where the box is on the car, seen from its side: how far right, up and out, for its 9 handles and then its edge
    void box(const Scene& s, std::vector<float>& out) {
        out.clear(); if (!s.box) return; const Item& d = s.chosen; if (!car.sheet[d.side].nu) return; static const auto dot1 = make_image({255, 255, 255, 255}, 1, 1); Decal q = decal(d); q.img = dot1; q.twin = 0; std::vector<Decal> keep; const auto p = place(car, {q}, keep); if (p.empty()) return; static const float A[9] = {-1, 1, 1, -1, 0, 1, 0, -1, 0}, B[9] = {-1, -1, 1, 1, -1, 0, 1, 0, -1};
        const auto at = [&](float a, float b, float more) { float x, y; corner(d, a, b, more, x, y); const F3 P = on_body(p[0], x, y); const Side& v = SIDE[d.side]; out.push_back(dot(P, v.right)); out.push_back(dot(P, v.up)); out.push_back(dot(P, v.out)); };
        for (int i = 0; i < 9; ++i) at(A[i], B[i], i == 8 ? s.dot : 0); for (int i = 0; i < EDGE; ++i) { const float k = (i % (EDGE / 4)) * 8.f / EDGE - 1; const int e = i / (EDGE / 4); at(e == 0 ? k : e == 1 ? 1 : e == 2 ? -k : -1, e == 0 ? -1 : e == 1 ? k : e == 2 ? 1 : -k, 0); }
    }
    void draw(const Scene& s, Shown& o, int bands = 4) {
        o.any = false; if (!good) return; box(s, o.out); View v; if (!v.from(s)) return; std::vector<Decal> all, keep; for (auto& i : s.items) { all.push_back(decal(i)); } const auto put_ = place(car, all, keep); if (put_.empty()) return; const Mesh& m = car.m;
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (auto& p : put_) { const Decal& d = *p.d; if (p.skin) { for (int i = 0; i < 8; ++i) { float x, y, z; if (!v.see({(i & 1 ? m.hi : m.lo).x, (i & 2 ? m.hi : m.lo).y, (i & 4 ? m.hi : m.lo).z}, x, y, z)) { x0 = y0 = 0; x1 = s.wide; y1 = s.high; break; } x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } continue; } if (dot(s.eye, p.s->out) < -2) continue; Item q; q.x = d.x; q.y = d.y; q.w = d.w; q.h = d.h; q.turn = d.turn; for (int j = 0; j <= 8; ++j) for (int i = 0; i <= 8; ++i) { float a, b, x, y, z; corner(q, i / 4.f - 1, j / 4.f - 1, 0, a, b); if (!v.see(on_body(p, a, b), x, y, z)) { x = s.wide / 2; y = s.high / 2; } x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } }
        const float pad = 6 + .04f * std::max(x1 - x0, y1 - y0); x0 = std::max(0.f, std::floor(x0 - pad)); y0 = std::max(0.f, std::floor(y0 - pad)); x1 = std::min(s.wide, std::ceil(x1 + pad)); y1 = std::min(s.high, std::ceil(y1 + pad)); if (!(x1 - x0 > 2 && y1 - y0 > 2)) return;
        const bool big = (x1 - x0) * (y1 - y0) > SMALL_W * SMALL_H * 1.1f; const int W = big ? BIG_W : SMALL_W, H = big ? BIG_H : SMALL_H; o.cw = W; o.ch = H; o.x = x0; o.y = y0; o.w = x1 - x0; o.h = y1 - y0; o.px.assign((size_t)W * H * 4, 0); const float kx = W / o.w, ky = H / o.h;
        const size_t n = m.P.size(); X.resize(n); Y.resize(n); Z.resize(n); for (size_t i = 0; i < n; ++i) { const F3 d = m.P[i] - v.eye; const float z = dot(d, v.r2); if (z < .05f) { Z[i] = 0; continue; } Z[i] = 1 / z; X[i] = (dot(d, v.r0) / z - x0) * kx; Y[i] = (dot(d, v.r1) / z - y0) * ky; }
        std::vector<std::vector<int>> list(bands); for (size_t t = 0; t < m.T.size(); ++t) { if (m.clear(t)) continue; const auto& T = m.T[t]; if (!Z[T[0]] || !Z[T[1]] || !Z[T[2]]) continue; const float a = std::min({X[T[0]], X[T[1]], X[T[2]]}), b = std::max({X[T[0]], X[T[1]], X[T[2]]}), c = std::min({Y[T[0]], Y[T[1]], Y[T[2]]}), d = std::max({Y[T[0]], Y[T[1]], Y[T[2]]}); if (b < 0 || a >= W || d < 0 || c >= H) continue; for (int k = std::clamp((int)(c * bands / H), 0, bands - 1), e = std::clamp((int)(d * bands / H), 0, bands - 1); k <= e; ++k) list[k].push_back((int)t); }
        std::atomic<bool> any{false}; const float dot_ = .5f * (1 / kx + 1 / ky), focal = std::sqrt(dot(v.r0, v.r0) - std::pow(dot(v.r0, v.r2), 2.f));
        each(bands, [&](int k) {
            const int Y0 = H * k / bands, Y1 = H * (k + 1) / bands; std::vector<float> z((size_t)W * (Y1 - Y0)), A(z.size()), B(z.size()); std::vector<int> tri(z.size(), -1);
            for (int t : list[k]) {
                const auto& T = m.T[t]; const float ax = X[T[0]], ay = Y[T[0]], bx = X[T[1]], by = Y[T[1]], cx = X[T[2]], cy = Y[T[2]], d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy); if (std::fabs(d) < 1e-7f) continue; const float id = 1 / d;
                const int i0 = std::max(0, (int)std::ceil(std::min({ax, bx, cx}) - .5f)), i1 = std::min(W - 1, (int)std::floor(std::max({ax, bx, cx}) - .5f)), j0 = std::max(Y0, (int)std::ceil(std::min({ay, by, cy}) - .5f)), j1 = std::min(Y1 - 1, (int)std::floor(std::max({ay, by, cy}) - .5f));
                const float pi = (by - cy) * id, qi = (cy - ay) * id, za = Z[T[0]], zb = Z[T[1]], zc = Z[T[2]]; if (i0 > i1) continue;
                for (int j = j0; j <= j1; ++j) { const float px = i0 + .5f - cx, py = j + .5f - cy; float p = pi * px + (cx - bx) * id * py, q = qi * px + (ax - cx) * id * py; size_t c = (size_t)(j - Y0) * W + i0; bool in = false; for (int i = i0; i <= i1; ++i, ++c, p += pi, q += qi) { if (p < 0 || q < 0 || p + q > 1) { if (in) break; continue; } in = true; const float w = p * za + q * zb + (1 - p - q) * zc; if (w <= z[c]) continue; z[c] = w; tri[c] = t; A[c] = p * za / w; B[c] = q * zb / w; } }
            }
            bool got = false; const bool windows = any_glass(put_); for (size_t c = 0; c < z.size(); ++c) { const int t = tri[c]; if (t < 0 || m.kind[t] > (windows ? GLASS : TRIM_PAINT)) continue; const bool pane = m.kind[t] == GLASS; const auto& T = m.T[t]; const float a = A[c], b = B[c], g = 1 - a - b; const F3 P = m.P[T[0]] * a + m.P[T[1]] * b + m.P[T[2]] * g; bool near_ = false; for (auto& e : put_) near_ = near_ || nearby(e, P); if (!near_) continue; const F3 N = unit(m.N[T[0]] * a + m.N[T[1]] * b + m.N[T[2]] * g); const F3 e = unit(v.eye - P); const float fine = dot_ / z[c] / focal / std::max(.25f, std::fabs(dot(N, e))); float w[4] = {}; if (pane) on_glass(put_, car.skin, P, dot(N, e) < 0 ? N * -1 : N, fine, w); else put(put_, P, N, m.away[t], fine, w); if (w[3] < .004f) continue; got = true;
                const float lit = s.light * (.74f + .26f * std::clamp(N.z * .7f + .5f, 0.f, 1.f)); uint8_t* q = &o.px[((size_t)Y0 * W + c) * 4]; for (int i = 0; i < 3; ++i) q[i] = (uint8_t)std::lround(std::clamp(w[i] / w[3] * lit, 0.f, 1.f) * 255); q[3] = (uint8_t)std::lround(std::clamp(w[3], 0.f, 1.f) * 255); }
            if (got) any = true;
        }); o.any = any;
        // the color of clear dots next to a decal counts too when the picture is stretched
        for (int j = 0; j < H; ++j) for (int i = 0; i < W; ++i) { uint8_t* q = &o.px[((size_t)j * W + i) * 4]; if (q[3]) continue; for (int d = 0; d < 4; ++d) { const int a = i + (d == 0) - (d == 1), b = j + (d == 2) - (d == 3); if (a < 0 || b < 0 || a >= W || b >= H) continue; const uint8_t* e = &o.px[((size_t)b * W + a) * 4]; if (e[3]) { q[0] = e[0]; q[1] = e[1]; q[2] = e[2]; break; } } }
    }
};
}  // namespace live
