// A car of the game in 3D: its shape, where decals land on it, how it is drawn, and the picture its paint is made of.
// The view on the screen and the paint for the game ask the same question, put(): "what color do the decals give this
// spot?". So what is shown is what comes out. Nothing here knows about Windows.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include "model.hpp"

namespace car3d {
struct F3 { float x = 0, y = 0, z = 0; };
inline F3 operator+(F3 a, F3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline F3 operator-(F3 a, F3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline F3 operator*(F3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(F3 a, F3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline F3 cross(F3 a, F3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline F3 unit(F3 a) { const float l = std::sqrt(dot(a, a)); return l > 1e-12f ? a * (1 / l) : F3{0, 0, 1}; }

template <class F> void each(int n, F f) {  // f(i) for 0..n-1 on all cores
    const int c = std::clamp((int)std::thread::hardware_concurrency(), 1, 16);
    if (c == 1 || n < 2) { for (int i = 0; i < n; ++i) f(i); return; }
    std::atomic<int> next{0}; std::vector<std::thread> t;
    const auto run = [&] { for (int i; (i = next++) < n;) f(i); };
    for (int k = 1; k < std::min(c, n); ++k) t.emplace_back(run);
    run(); for (auto& q : t) q.join();
}

// ---- the five sides, as someone standing there sees them ----
// The car's front is +Y, its right side +X, up is +Z. right x up = out for each.
enum { LEFT, RIGHT, TOP, FRONT, BACK, SIDES };
struct Side { F3 right, up, out; };
inline const Side SIDE[SIDES] = {{{0, -1, 0}, {0, 0, 1}, {-1, 0, 0}}, {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}}, {{-1, 0, 0}, {0, -1, 0}, {0, 0, 1}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {{1, 0, 0}, {0, 0, 1}, {0, -1, 0}}};

enum Kind : uint8_t { PAINT, TRIM_PAINT, GLASS, DARK, TYRE, RIM };  // the first two are on the paint job's picture
struct Mesh {
    std::string name;
    std::vector<F3> P, N; std::vector<float> U;      // corners; U: two numbers each, their place on the picture
    std::vector<std::array<uint32_t, 3>> T;
    std::vector<uint8_t> kind, away;                 // away: a mirror, which decals on the body pass by
    std::vector<uint8_t> veil;                       // sheets right over the glass, like the one where the wipers wipe: the game only shows it in the rain
    bool clear(size_t t) const { return t < veil.size() && veil[t]; }
    F3 lo, hi;
};
constexpr uint32_t BODY_MATERIAL = 0x4AA38282, GLASS_MATERIAL = 0xFA9CC069;

inline Mesh from_model(const CarModel& m, const std::string& name) {
    Mesh o; o.name = name;
    const auto low = [](std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; };
    std::vector<char> mirror(m.bones.size());
    for (size_t i = 0; i < m.bones.size(); ++i) { const int p = m.bones[i].parent; mirror[i] = low(m.bones[i].name).find("mirror") != std::string::npos || (p >= 0 && p < (int)i && mirror[p]); }
    // how much of the picture a square meter gets: the body's own share, to leave out leftovers
    double uv = 0, m2 = 0; std::vector<int> count(m.shaders.size() + 1);
    const auto is_body = [&](const Tri& t) { return t.shader < (int)m.shaders.size() && m.shaders[t.shader] == BODY_MATERIAL; };
    const auto areas = [](const Tri& t, double& a, double& b) {
        a = std::fabs((double)(t.uv[1][0] - t.uv[0][0]) * (t.uv[2][1] - t.uv[0][1]) - (double)(t.uv[1][1] - t.uv[0][1]) * (t.uv[2][0] - t.uv[0][0])) / 2;
        b = len(::cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) / 2;
    };
    for (auto& t : m.tris) if (t.shader == 0 && t.mapped && is_body(t)) { double a, b; areas(t, a, b); uv += a; m2 += b; }
    const double share = m2 > 0 ? uv / m2 : 0;
    struct Key { float v[8]; bool operator==(const Key& k) const { return !memcmp(v, k.v, sizeof v); } };
    struct Hash { size_t operator()(const Key& k) const { uint64_t h = 1469598103934665603ull; for (int i = 0; i < 4; ++i) { uint64_t q; memcpy(&q, &k.v[i * 2], 8); h = (h ^ q) * 1099511628211ull; h ^= h >> 29; } return (size_t)h; } };
    std::unordered_map<Key, uint32_t, Hash> seen; seen.reserve(m.tris.size());
    o.lo = {1e9f, 1e9f, 1e9f}; o.hi = {-1e9f, -1e9f, -1e9f};
    for (auto& t : m.tris) {
        uint8_t k = DARK;
        if (t.shader < (int)m.shaders.size() && m.shaders[t.shader] == GLASS_MATERIAL) k = GLASS;
        else if (t.mapped && is_body(t)) { double a, b; areas(t, a, b); if (t.shader == 0) k = PAINT; else if (b > 0 && a / b > share * .25) k = TRIM_PAINT; }
        std::array<uint32_t, 3> id;
        for (int j = 0; j < 3; ++j) {
            const Key q{{(float)t.p[j].x, (float)t.p[j].y, (float)t.p[j].z, (float)t.n[j].x, (float)t.n[j].y, (float)t.n[j].z, k <= TRIM_PAINT ? t.uv[j][0] : 0, k <= TRIM_PAINT ? t.uv[j][1] : 0}};
            const auto [at, fresh] = seen.try_emplace(q, (uint32_t)o.P.size());
            if (fresh) { o.P.push_back({q.v[0], q.v[1], q.v[2]}); o.N.push_back({q.v[3], q.v[4], q.v[5]}); o.U.push_back(q.v[6]); o.U.push_back(q.v[7]);
                o.lo = {std::min(o.lo.x, q.v[0]), std::min(o.lo.y, q.v[1]), std::min(o.lo.z, q.v[2])}; o.hi = {std::max(o.hi.x, q.v[0]), std::max(o.hi.y, q.v[1]), std::max(o.hi.z, q.v[2])}; }
            id[j] = at->second;
        }
        o.T.push_back(id); o.kind.push_back(k); o.away.push_back(t.bone >= 0 && t.bone < (int)mirror.size() && mirror[t.bone]);
    }
    // The model comes without wheels: plain ones where they go, only to look at.
    for (size_t i = 0; i < m.bones.size(); ++i) {
        const std::string n = low(m.bones[i].name); if (n != "wheel_lf" && n != "wheel_rf" && n != "wheel_lr" && n != "wheel_rr" && n != "wheel_lm1" && n != "wheel_rm1") continue;
        V3 at = m.bones[i].t; for (int p = m.bones[i].parent, g = 0; p >= 0 && g < 20; p = m.bones[p].parent, ++g) {
            const double* q = m.bones[p].q; const V3 u{q[0], q[1], q[2]}, a = ::cross(u, at), b = ::cross(u, a); const double w = q[3] * 2;
            at = V3{at.x + a.x * w + b.x * 2, at.y + a.y * w + b.y * 2, at.z + a.z * w + b.z * 2} + m.bones[p].t;
        }
        // as large as the arch above it leaves room for, and out to its edge
        const float s = at.x < 0 ? -1.f : 1.f; float arch = .52f, edge = 0; const size_t body = o.P.size();
        for (size_t t = 0; t < o.T.size(); ++t) if (o.kind[t] == PAINT) for (uint32_t v : o.T[t]) if (v < body) { const F3 q = o.P[v]; if (q.x * s > 0 && std::fabs(q.y - at.y) < .10f && q.z > at.z + .2f && q.z < at.z + .62f) { if (std::fabs(q.x - at.x) < .16f) arch = std::min(arch, q.z - (float)at.z); if (q.z < at.z + .5f) edge = std::max(edge, q.x * s); } }
        const float R = std::clamp(arch - .045f, .28f, .50f), W = .11f; const F3 c{edge > 0 ? s * std::clamp(edge - W - .03f, std::fabs((float)at.x) - .12f, std::fabs((float)at.x) + .12f) : (float)at.x, (float)at.y, (float)at.z};
        const auto ring = [&](float r0, float x0, float r1, float x1, uint8_t k, F3 (*nn)(float, float, float), int steps, int from, int each_) {
            for (int q = 0; q < steps; ++q) {
                if (each_ > 1 && q % each_ >= from) continue;
                const float a = q * 6.2831853f / steps, b = (q + 1) * 6.2831853f / steps; const uint32_t v = (uint32_t)o.P.size();
                for (float t : {a, b}) for (int e = 0; e < 2; ++e) { const float r = e ? r1 : r0, x = e ? x1 : x0; o.P.push_back({c.x + s * x, c.y + r * std::cos(t), c.z + r * std::sin(t)}); F3 z = nn(std::cos(t), std::sin(t), (float)e); z.x *= s; o.N.push_back(z); o.U.push_back(0); o.U.push_back(0); }
                for (auto t : {std::array<uint32_t, 3>{v, v + 1, v + 2}, std::array<uint32_t, 3>{v + 1, v + 3, v + 2}}) { o.T.push_back(t); o.kind.push_back(k); o.away.push_back(1); }
            }
        };
        const auto out = [](float a, float b, float) { return F3{0, a, b}; }; const auto face = [](float, float, float) { return F3{1, 0, 0}; }; const auto lip = [](float a, float b, float) { return F3{.7f, -.7f * a, -.7f * b}; };
        ring(R, -W, R, W, TYRE, out, 40, 0, 0); ring(R, W, R * .74f, W + .012f, TYRE, face, 40, 0, 0); ring(R * .74f, W + .012f, R * .70f, W - .02f, RIM, lip, 40, 0, 0); ring(R * .70f, W - .02f, R * .14f, W - .035f, RIM, face, 40, 2, 4); ring(R * .16f, W - .02f, 0, W - .015f, RIM, face, 20, 0, 0); ring(R * .72f, W - .09f, 0, W - .09f, TYRE, face, 20, 0, 0);
    }
    return o;
}

// ---- a car in a file of its own, small and quick to open ----
constexpr uint32_t FILE_MAGIC = 0x31435756;  // VWC1
inline std::vector<uint8_t> pack(const Mesh& m) {
    std::vector<uint8_t> b; const auto put = [&](const void* p, size_t n) { const auto* q = (const uint8_t*)p; b.insert(b.end(), q, q + n); };
    const uint32_t h[4] = {FILE_MAGIC, (uint32_t)m.P.size(), (uint32_t)m.T.size(), (uint32_t)m.name.size()}; put(h, 16); put(m.name.data(), m.name.size()); put(&m.lo, 12); put(&m.hi, 12);
    const F3 z{std::max(m.hi.x - m.lo.x, 1e-6f), std::max(m.hi.y - m.lo.y, 1e-6f), std::max(m.hi.z - m.lo.z, 1e-6f)};
    // wheels may stand out of the box a little, so it is made for all of it
    F3 lo = m.lo, hi = m.hi; for (auto& p : m.P) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; } (void)z;
    const F3 s{std::max(hi.x - lo.x, 1e-6f), std::max(hi.y - lo.y, 1e-6f), std::max(hi.z - lo.z, 1e-6f)}; put(&lo, 12); put(&s, 12);
    for (size_t i = 0; i < m.P.size(); ++i) {
        const uint16_t p[3] = {(uint16_t)std::lround((m.P[i].x - lo.x) / s.x * 65535), (uint16_t)std::lround((m.P[i].y - lo.y) / s.y * 65535), (uint16_t)std::lround((m.P[i].z - lo.z) / s.z * 65535)}; put(p, 6);
        const int8_t n[3] = {(int8_t)std::lround(std::clamp(m.N[i].x, -1.f, 1.f) * 127), (int8_t)std::lround(std::clamp(m.N[i].y, -1.f, 1.f) * 127), (int8_t)std::lround(std::clamp(m.N[i].z, -1.f, 1.f) * 127)}; put(n, 3);
        const uint16_t u[2] = {(uint16_t)std::lround(std::clamp(m.U[i * 2], 0.f, 1.f) * 65535), (uint16_t)std::lround(std::clamp(m.U[i * 2 + 1], 0.f, 1.f) * 65535)}; put(u, 4);
    }
    put(m.T.data(), m.T.size() * 12); put(m.kind.data(), m.kind.size()); put(m.away.data(), m.away.size()); return b;
}
inline bool unpack(const std::vector<uint8_t>& b, Mesh& m) {
    size_t at = 0; const auto get = [&](void* p, size_t n) { if (n > b.size() - at) return false; if (n) memcpy(p, &b[at], n); at += n; return true; };
    uint32_t h[4]; if (!get(h, 16) || h[0] != FILE_MAGIC || h[1] > 3000000 || h[2] > 6000000 || h[3] > 200) return false;
    F3 lo, s; m.name.resize(h[3]); if (!get(m.name.data(), h[3]) || !get(&m.lo, 12) || !get(&m.hi, 12) || !get(&lo, 12) || !get(&s, 12)) return false;
    if ((uint64_t)h[1] * 13 + (uint64_t)h[2] * 14 != b.size() - at) return false;
    m.P.resize(h[1]); m.N.resize(h[1]); m.U.resize((size_t)h[1] * 2); m.T.resize(h[2]); m.kind.resize(h[2]); m.away.resize(h[2]);
    for (size_t i = 0; i < h[1]; ++i) { uint16_t p[3], u[2]; int8_t n[3]; get(p, 6); get(n, 3); get(u, 4); m.P[i] = {lo.x + p[0] * s.x / 65535, lo.y + p[1] * s.y / 65535, lo.z + p[2] * s.z / 65535}; m.N[i] = {n[0] / 127.f, n[1] / 127.f, n[2] / 127.f}; m.U[i * 2] = u[0] / 65535.f; m.U[i * 2 + 1] = u[1] / 65535.f; }
    get(m.T.data(), m.T.size() * 12); get(m.kind.data(), h[2]); get(m.away.data(), h[2]);
    for (auto& t : m.T) for (uint32_t v : t) if (v >= h[1]) return false;
    for (uint8_t k : m.kind) if (k > RIM) return false;
    return true;
}

// A slim copy, to check cars with: only what is painted and the glass, without its place on the picture. Everything as a step
// from the one before, high and low halves apart, so that it packs well.
constexpr uint32_t SLIM_MAGIC = 0x31535756;  // VWS1
inline std::vector<uint8_t> slim(const Mesh& m) {
    const F3 lo = m.lo - F3{.3f, .3f, .3f}, s = m.hi - m.lo + F3{.6f, .6f, .6f}; std::vector<std::array<int, 5>> v; std::unordered_map<uint64_t, std::vector<uint32_t>> have; std::vector<int> to(m.P.size(), -1); std::vector<uint32_t> idx; std::vector<uint8_t> flags; const auto unit16 = [](float x) { return std::clamp((int)std::lround(x * 65535), 0, 65535); };
    const auto add = [&](uint32_t i) { if (to[i] >= 0) return (uint32_t)to[i]; const F3 p = m.P[i] - lo, n = m.N[i]; const float l = std::max(1e-6f, std::fabs(n.x) + std::fabs(n.y) + std::fabs(n.z)); float a = n.x / l, b = n.y / l; if (n.z < 0) { const float q = (1 - std::fabs(b)) * (a < 0 ? -1 : 1); b = (1 - std::fabs(a)) * (b < 0 ? -1 : 1); a = q; }
        const std::array<int, 5> q{unit16(p.x / s.x), unit16(p.y / s.y), unit16(p.z / s.z), std::clamp((int)std::lround((a * .5f + .5f) * 63), 0, 63), std::clamp((int)std::lround((b * .5f + .5f) * 63), 0, 63)}; uint64_t h = 1469598103934665603ull; for (int e : q) h = (h ^ (uint64_t)e) * 1099511628211ull;
        for (uint32_t k : have[h]) if (v[k] == q) { to[i] = (int)k; return k; } v.push_back(q); have[h].push_back((uint32_t)v.size() - 1); to[i] = (int)v.size() - 1; return (uint32_t)v.size() - 1; };
    for (size_t t = 0; t < m.T.size(); ++t) { if (m.kind[t] > GLASS) continue; uint32_t q[3]; for (int j = 0; j < 3; ++j) q[j] = add(m.T[t][j]); if (q[0] == q[1] || q[1] == q[2] || q[0] == q[2]) continue; idx.insert(idx.end(), q, q + 3); flags.push_back((uint8_t)(m.kind[t] | m.away[t] << 4)); }
    std::vector<uint8_t> b; const auto put = [&](const void* p, size_t n) { b.insert(b.end(), (const uint8_t*)p, (const uint8_t*)p + n); }; const uint32_t h[4] = {SLIM_MAGIC, (uint32_t)v.size(), (uint32_t)flags.size(), (uint32_t)m.name.size()}; put(h, 16); put(m.name.data(), m.name.size()); put(&lo, 12); put(&s, 12); put(&m.lo, 12); put(&m.hi, 12);
    for (int k = 0; k < 5; ++k) { int was = 0; std::vector<uint8_t> high; for (auto& q : v) { const uint16_t d = (uint16_t)(q[k] - was); was = q[k]; b.push_back((uint8_t)d); if (k < 3) high.push_back(d >> 8); } b.insert(b.end(), high.begin(), high.end()); }
    b.insert(b.end(), flags.begin(), flags.end()); int64_t was = 0; for (uint32_t i : idx) { const int64_t d = (int64_t)i - was; was = i; uint64_t z = d < 0 ? (uint64_t)(-d) * 2 - 1 : (uint64_t)d * 2; do { b.push_back((uint8_t)(z & 127) | (z > 127 ? 128 : 0)); z >>= 7; } while (z); } return b;
}
inline bool fatten(const std::vector<uint8_t>& b, Mesh& m) {  // a slim copy back into a car
    size_t at = 0; const auto get = [&](void* p, size_t n) { if (n > b.size() - at) return false; memcpy(p, &b[at], n); at += n; return true; }; uint32_t h[4]; if (b.size() < 80 || !get(h, 16) || h[0] != SLIM_MAGIC || h[1] > 3000000 || h[2] > 6000000 || h[3] > 200) return false; F3 lo, s; m.name.resize(h[3]); if (!get(m.name.data(), h[3]) || !get(&lo, 12) || !get(&s, 12) || !get(&m.lo, 12) || !get(&m.hi, 12) || (uint64_t)h[1] * 8 + h[2] > b.size() - at) return false;
    std::vector<std::array<int, 5>> v(h[1]); for (int k = 0; k < 5; ++k) { const size_t low = at, high = at + h[1]; at += h[1] * (size_t)(k < 3 ? 2 : 1); int was = 0; for (size_t i = 0; i < h[1]; ++i) { was = k < 3 ? (uint16_t)(was + (b[low + i] | b[high + i] << 8)) : (uint8_t)(was + b[low + i]); v[i][k] = was; } }
    m.P.clear(); m.N.clear(); m.U.assign((size_t)h[1] * 2, 0); for (auto& q : v) { m.P.push_back({lo.x + q[0] * s.x / 65535, lo.y + q[1] * s.y / 65535, lo.z + q[2] * s.z / 65535}); float x = q[3] / 63.f * 2 - 1, y = q[4] / 63.f * 2 - 1; const float z = 1 - std::fabs(x) - std::fabs(y); if (z < 0) { const float e = (1 - std::fabs(y)) * (x < 0 ? -1 : 1); y = (1 - std::fabs(x)) * (y < 0 ? -1 : 1); x = e; } m.N.push_back(unit({x, y, z})); }
    m.T.resize(h[2]); m.kind.resize(h[2]); m.away.resize(h[2]); for (size_t t = 0; t < h[2]; ++t) { m.kind[t] = b[at] & 15; m.away[t] = b[at++] >> 4; } int64_t was = 0; for (auto& t : m.T) for (auto& i : t) { uint64_t z = 0; for (int k = 0;; k += 7) { if (at >= b.size() || k > 35) return false; const uint8_t c = b[at++]; z |= (uint64_t)(c & 127) << k; if (c < 128) break; } was += z & 1 ? -(int64_t)((z + 1) / 2) : (int64_t)(z / 2); if (was < 0 || was >= h[1]) return false; i = (uint32_t)was; } return true;
}

// ---- the bodywork as seen from a side: which pieces belong together, and how far out they are ----
struct Sheet {
    static constexpr float CELL = .006f; int nu = 0, nv = 0; float u0 = 0, v0 = 0;
    std::vector<float> z; std::vector<int> label;              // -1: nothing there
    std::unordered_map<int, std::vector<float>> whole;         // one piece, also where something else is in front of it
    std::vector<std::pair<int, float>> under;                  // what lies below the outermost: the cell and how far out, in order
    std::vector<int> first; std::unordered_map<int, std::vector<char>> with;  // where each cell's begin in it; which of them belong to a piece
    std::vector<float> wide, edge_x, edge_z;                   // the two sides only, along the car: how far out it goes there, and where the top ends and the side begins
    std::unordered_map<int, std::array<std::vector<char>, 2>> down;  // the top only: where each piece goes on down the left and the right side
    int side = 0; std::unordered_map<int, std::vector<char>> more;  // for a decal on that piece: 1 the cells of other pieces it goes on over, 2 and more the crease between them: 2 and how many cm deep
    int cell(float u, float v) const { const int a = (int)std::floor((u - u0) / CELL), b = (int)std::floor((v - v0) / CELL); return a < 0 || b < 0 || a >= nu || b >= nv ? -1 : b * nu + a; }
};
inline Sheet make_sheet(const Mesh& m, int side) {
    const Side& s = SIDE[side]; Sheet o; o.side = side; float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
    for (size_t t = 0; t < m.T.size(); ++t) if (m.kind[t] <= TRIM_PAINT) for (uint32_t i : m.T[t]) { const float a = dot(m.P[i], s.right), b = dot(m.P[i], s.up); a0 = std::min(a0, a); a1 = std::max(a1, a); b0 = std::min(b0, b); b1 = std::max(b1, b); }
    if (a1 < a0) return o;
    o.u0 = a0 - .02f; o.v0 = b0 - .02f; o.nu = std::min(4000, (int)((a1 - a0 + .04f) / Sheet::CELL) + 1); o.nv = std::min(4000, (int)((b1 - b0 + .04f) / Sheet::CELL) + 1);
    o.z.assign((size_t)o.nu * o.nv, -1e9f); o.label.assign(o.z.size(), -1);
    for (size_t t = 0; t < m.T.size(); ++t) {
        if (m.kind[t] > TRIM_PAINT || m.away[t]) continue; float x[3], y[3], z[3];
        for (int j = 0; j < 3; ++j) { const F3 p = m.P[m.T[t][j]]; x[j] = (dot(p, s.right) - o.u0) / Sheet::CELL - .5f; y[j] = (dot(p, s.up) - o.v0) / Sheet::CELL - .5f; z[j] = dot(p, s.out); }
        const F3 n = unit(cross(m.P[m.T[t][1]] - m.P[m.T[t][0]], m.P[m.T[t][2]] - m.P[m.T[t][0]])); if (std::fabs(dot(n, s.out)) < .12f) continue;
        const float d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2]); if (std::fabs(d) < 1e-9f) continue;
        const int i0 = std::max(0, (int)std::ceil(std::min({x[0], x[1], x[2]}) - .02f)), i1 = std::min(o.nu - 1, (int)std::floor(std::max({x[0], x[1], x[2]}) + .02f)), j0 = std::max(0, (int)std::ceil(std::min({y[0], y[1], y[2]}) - .02f)), j1 = std::min(o.nv - 1, (int)std::floor(std::max({y[0], y[1], y[2]}) + .02f));
        for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) { const float p = ((y[1] - y[2]) * (i - x[2]) + (x[2] - x[1]) * (j - y[2])) / d, q = ((y[2] - y[0]) * (i - x[2]) + (x[0] - x[2]) * (j - y[2])) / d; if (p < -.01f || q < -.01f || p + q > 1.01f) continue; float& c = o.z[(size_t)j * o.nu + i]; const float e = p * z[0] + q * z[1] + (1 - p - q) * z[2]; if (c > -1e8f && std::fabs(c - e) > .008f) o.under.push_back({j * o.nu + i, std::min(c, e)}); c = std::max(c, e); }
    }
    std::sort(o.under.begin(), o.under.end()); { size_t n = 0; for (auto& e : o.under) if (o.z[e.first] - e.second > .008f && (!n || o.under[n - 1].first != e.first || e.second - o.under[n - 1].second > .003f)) o.under[n++] = e; o.under.resize(n); o.under.shrink_to_fit(); }
    o.first.assign(o.z.size() + 1, 0); for (auto& e : o.under) ++o.first[e.first + 1]; for (size_t i = 0; i + 1 < o.first.size(); ++i) o.first[i + 1] += o.first[i];
    // Cells next to each other belong together when the step between them is a slope and not a drop. Gaps between
    // panels are a few cells wide and lie deeper: the pieces at both ends of one are compared across it.
    std::vector<int> up(o.z.size()); for (size_t i = 0; i < up.size(); ++i) up[i] = (int)i;
    const auto find = [&](int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; };
    const auto join = [&](int a, int b) { a = find(a); b = find(b); if (a != b) up[std::max(a, b)] = std::min(a, b); };
    for (int j = 0; j < o.nv; ++j) for (int i = 0; i < o.nu; ++i) {
        const int c = j * o.nu + i; if (o.z[c] < -1e8f) continue;
        for (int k = 1; k <= 5; ++k) { const float most = k == 1 ? .010f : .006f + .002f * k; if (i + k < o.nu && std::fabs(o.z[c + k] - o.z[c]) < most) join(c, c + k); if (j + k < o.nv && std::fabs(o.z[c + k * o.nu] - o.z[c]) < most) join(c, c + k * o.nu); }
    }
    std::vector<int> size(o.z.size()); for (size_t i = 0; i < size.size(); ++i) if (o.z[i] > -1e8f) ++size[find((int)i)];
    // small islands go with the largest piece near them
    for (size_t i = 0; i < size.size(); ++i) if (o.z[i] > -1e8f) { const int r = find((int)i); o.label[i] = size[r] * Sheet::CELL * Sheet::CELL > .012f ? r : -2; }
    return o;
}
// Where the car turns from top to side, all along it: going up from the widest place, the first that leans in by more than half.
// A decal on the top that is larger than the top goes on from there, down the side (lands).
inline void find_edge(Sheet& s) {
    const int n = s.nu; if (!n) return; s.wide.assign(n, -1e9f); std::vector<float> w(n, -1e9f), x(n, -1e9f), z(n, -1e9f); for (size_t i = 0; i < s.z.size(); ++i) w[i % n] = std::max(w[i % n], s.z[i]);
    for (int i = 0; i < n; ++i) for (int d = -25; d <= 25; ++d) if (i + d >= 0 && i + d < n) s.wide[i] = std::max(s.wide[i], w[i + d]);
    constexpr int STEP = 5; for (int i = 0; i < n; ++i) {
        const auto at = [&](int j) { return j < 0 || j >= s.nv ? -1e9f : s.z[(size_t)j * n + i]; }; int top = -1; for (int j = 0; j < s.nv; ++j) if (at(j) > w[i] - .012f && at(j) > -1e8f) top = j; if (top < 0) continue;
        int j = top, last = top; for (; j < s.nv; ++j) { if (at(j) < -1e8f) { int g = 1; while (g <= 6 && at(j + g) < -1e8f) ++g; if (g > 6) break; continue; } last = j; const float up = at(j + STEP); if (up > -1e8f && at(j) - up > STEP * Sheet::CELL) { int on = -1; for (int q = j + 1; q <= j + 22 && on < 0; ++q) { const float lo = at(q), hi = at(q + 25); if (lo > -1e8f && hi > -1e8f && lo - hi < .10f && w[i] - lo < .32f) on = q; } if (on < 0) break; j = last = on; } }  // a sill or a crease, and the door goes on above it
         x[i] = at(last); z[i] = s.v0 + (last + .5f) * Sheet::CELL; }
    // gaps, door seams and wheel arches don't count: the middle one of those around it, then smooth
    const auto calm = [&](std::vector<float>& q) { std::vector<float> o(n, -1e9f), a; for (int r = 20; r <= 640; r *= 2) for (int i = 0; i < n; ++i) { if (o[i] > -1e8f) continue; a.clear(); for (int d = -r; d <= r; ++d) if (i + d >= 0 && i + d < n && q[i + d] > -1e8f) a.push_back(q[i + d]); if ((int)a.size() < 12) continue; std::nth_element(a.begin(), a.begin() + a.size() / 2, a.end()); o[i] = a[a.size() / 2]; }
        for (int pass = 0; pass < 2; ++pass) { q = o; for (int i = 0; i < n; ++i) { double v = 0; int k = 0; for (int d = -14; d <= 14; ++d) if (i + d >= 0 && i + d < n && q[i + d] > -1e8f) { v += q[i + d]; ++k; } o[i] = k ? (float)(v / k) : -1e9f; } } q = o; };
    calm(x); calm(z); s.edge_x = x; s.edge_z = z;
}
// How far out one piece is, everywhere: where it can't be seen, what is around it carries on.
inline const std::vector<float>& whole(Sheet& s, int label) {
    auto& o = s.whole[label]; if (!o.empty()) return o;
    // It carries on below what covers it (a spoiler, a scoop, a part this very car doesn't wear), as far as it goes smoothly.
    std::vector<float> on(s.z.size(), -1e9f); auto& with = s.with[label]; with.assign(s.under.size(), 0);
    { std::vector<std::pair<int, float>> go; for (size_t i = 0; i < s.z.size(); ++i) if (s.label[i] == label) { on[i] = s.z[i]; go.push_back({(int)i, s.z[i]}); }
        for (size_t n = 0; n < go.size(); ++n) { const auto [c, z0] = go[n]; const int x = c % s.nu, y = c / s.nu; for (int d = 0; d < 4; ++d) for (int k = 1; k <= 5; ++k) {
            const int X = x + (d == 0 ? k : d == 1 ? -k : 0), Y = y + (d == 2 ? k : d == 3 ? -k : 0); if (X < 0 || Y < 0 || X >= s.nu || Y >= s.nv) break; const int e = Y * s.nu + X; if (s.z[e] < -1e8f) continue;
            const float most = k == 1 ? .010f : .006f + .002f * k; if (on[e] < -1e8f && std::fabs(s.z[e] - z0) < most) { on[e] = s.z[e]; go.push_back({e, s.z[e]}); }
            for (int q = s.first[e]; q < s.first[e + 1]; ++q) if (!with[q] && std::fabs(s.under[q].second - z0) < most) { with[q] = 1; go.push_back(s.under[q]); } } }
        for (size_t q = 0; q < with.size(); ++q) if (with[q] && s.label[s.under[q].first] != label) on[s.under[q].first] = std::max(on[s.under[q].first], s.under[q].second); }
    // On a car's side a pattern goes over all there is to see from there, whatever panel it belongs to: lower doors, a bed
    // that is set back, flares. Not what lies far in, seen from beside the car: scoops on the hood, the roof, a wing.
    auto& more = s.more[label]; more.assign(s.z.size(), 0);
    if (s.side <= RIGHT) {
        std::vector<float> wide(s.nu, -1e9f), near_(s.nu, -1e9f); for (size_t i = 0; i < s.z.size(); ++i) wide[i % s.nu] = std::max(wide[i % s.nu], s.z[i]);
        for (int i = 0; i < s.nu; ++i) for (int d = -25; d <= 25; ++d) if (i + d >= 0 && i + d < s.nu) near_[i] = std::max(near_[i], wide[i + d]);
        // a panel is in as a whole or not at all; crumbs only between two that are in
        struct Part_ { int all = 0, out = 0, far_ = 0; double high = 0; }; std::unordered_map<int, Part_> in; for (size_t i = 0; i < s.z.size(); ++i) if (const int k = s.label[i]; k >= 0) { auto& e = in[k]; ++e.all; const float d = near_[i % s.nu] - s.z[i]; e.out += d < .45f; e.far_ += d > .22f; e.high += (double)(i / s.nu) / s.nv; }
        const auto whole_ = [&](int k) { if (k == label) return true; const auto i = in.find(k); if (i == in.end()) return false; const auto& e = i->second; return e.out * 2 > e.all && !(e.all * Sheet::CELL * Sheet::CELL < .08f && e.far_ * 2 > e.all && e.high > .62 * e.all); };  // small, high up and set in: a piece by the rear deck, not the side
        for (size_t i = 0; i < s.z.size(); ++i) if (s.label[i] >= 0 && whole_(s.label[i])) more[i] = 1;
        for (int j = 0; j < s.nv; ++j) for (int i = 0; i < s.nu; ++i) { const size_t c = (size_t)j * s.nu + i; if (s.label[c] >= 0 || s.z[c] < -1e8f || s.z[c] < near_[i] - .35f) continue; const auto by = [&](int dx, int dy) { for (int r = 1; r <= 8; ++r) { const int X = i + dx * r, Y = j + dy * r; if (X < 0 || Y < 0 || X >= s.nu || Y >= s.nv) return false; const size_t e = (size_t)Y * s.nu + X; if (s.label[e] >= 0) return more[e] == 1 && std::fabs(s.z[e] - s.z[c]) < .05f; } return false; }; if ((by(1, 0) && by(-1, 0)) || (by(0, 1) && by(0, -1))) more[c] = 2; }
        for (char& c : more) c = c ? 1 : 0; std::vector<uint8_t> up(s.z.size()); for (int j = 0; j + 1 < s.nv; ++j) for (int i = 0; i + 1 < s.nu; ++i) { const size_t c = (size_t)j * s.nu + i; up[c] = more[c] && more[c + 1] && more[c + s.nu] && std::fabs(s.z[c + 1] - s.z[c]) < .008f && std::fabs(s.z[c + s.nu] - s.z[c]) < .008f; }
        // Steps between panels look up, forward or back, and get what is on both sides of them. A step has upright bodywork at
        // both ends: that leaves out the hood behind a fender.
        std::vector<uint8_t> deep(s.z.size()); const auto along = [&](int start, int by, int n) {
            const auto z = [&](int k) { return s.z[(size_t)start + (size_t)k * by]; };
            const auto flat = [&](int k) { return k >= 0 && k + 1 < n && up[(size_t)start + (size_t)k * by]; };
            for (int k = 0; k < n;) { if (!flat(k)) { ++k; continue; } int e = k; while (flat(e)) ++e;  // upright from k to e
                if (e - k >= 10) for (int g = e + 1; g <= e + 14 && g < n; ++g) { if (!flat(g)) continue; int q = g; while (q < g + 10 && flat(q)) ++q; if (q < g + 10) { g = q; continue; }
                    const float drop = std::fabs(z(g) - z(e)); if (drop > .012f && drop < .36f) for (int j = std::max(0, e - 1); j <= std::min(n - 1, g + 1); ++j) { auto& d = deep[(size_t)start + (size_t)j * by]; d = std::max<uint8_t>(d, (uint8_t)(3 + (int)(drop * 100))); } break; }
                k = e + 1; } };
        for (int i = 0; i < s.nu; ++i) along(i, s.nu, s.nv); for (int j = 0; j < s.nv; ++j) along(j * s.nu, 1, s.nu);
        for (size_t i = 0; i < s.z.size(); ++i) if (deep[i] && s.z[i] > -1e8f) more[i] = (char)deep[i];
    }
    struct Level { int w, h; std::vector<float> v, k; }; std::vector<Level> l(1); l[0] = {s.nu, s.nv, std::vector<float>(s.z.size()), std::vector<float>(s.z.size())};
    for (size_t i = 0; i < s.z.size(); ++i) if (on[i] > -1e8f) { l[0].v[i] = on[i]; l[0].k[i] = 1; }
    while (l.back().w > 1 || l.back().h > 1) {
        const Level& a = l.back(); Level b{(a.w + 1) / 2, (a.h + 1) / 2, {}, {}}; b.v.resize((size_t)b.w * b.h); b.k.resize(b.v.size());
        for (int y = 0; y < b.h; ++y) for (int x = 0; x < b.w; ++x) { float v = 0, k = 0; for (int q = 0; q < 4; ++q) { const int i = x * 2 + (q & 1), j = y * 2 + q / 2; if (i < a.w && j < a.h) { const size_t c = (size_t)j * a.w + i; v += a.v[c] * a.k[c]; k += a.k[c]; } } b.v[(size_t)y * b.w + x] = k > 0 ? v / k : 0; b.k[(size_t)y * b.w + x] = std::min(k, 1.f); }
        l.push_back(std::move(b));
    }
    for (int n = (int)l.size() - 2; n >= 0; --n) {
        Level& a = l[n]; const Level& b = l[n + 1];
        for (int y = 0; y < a.h; ++y) for (int x = 0; x < a.w; ++x) { const size_t c = (size_t)y * a.w + x; if (a.k[c] >= 1) continue; const float u = std::clamp((x - .5f) / 2, 0.f, b.w - 1.f), v = std::clamp((y - .5f) / 2, 0.f, b.h - 1.f); const int i = (int)u, j = (int)v, i2 = std::min(i + 1, b.w - 1), j2 = std::min(j + 1, b.h - 1); const float f = u - i, g = v - j;
            const float r = (b.v[(size_t)j * b.w + i] * (1 - f) + b.v[(size_t)j * b.w + i2] * f) * (1 - g) + (b.v[(size_t)j2 * b.w + i] * (1 - f) + b.v[(size_t)j2 * b.w + i2] * f) * g; a.v[c] = a.v[c] * a.k[c] + r * (1 - a.k[c]); a.k[c] = 1; }
    }
    o = std::move(l[0].v);
    // On top, in front and behind it goes on over what lies about as far out: bumpers in parts, a hood with a step. A wing stands well above the deck.
    if (s.side > RIGHT) { const float in = s.side == TOP ? .16f : .25f, out = s.side == TOP ? .07f : s.side == FRONT ? .25f : .12f; for (size_t i = 0; i < s.z.size(); ++i) if (s.label[i] != label && s.z[i] > -1e8f && s.z[i] > o[i] - in && s.z[i] < o[i] + out) more[i] = 1; }
    return o;
}

// ---- decals ----
struct Image {  // with smaller versions of itself; colors multiplied by how solid they are
    struct Level { int w, h; std::vector<float> px; }; std::vector<Level> l; std::vector<uint8_t> file; uint64_t id = 0; std::string name;
    float shape() const { return l.empty() ? 1 : (float)l[0].w / l[0].h; }
};
inline std::shared_ptr<Image> make_image(const std::vector<uint8_t>& rgba, int w, int h) {
    auto o = std::make_shared<Image>(); Image::Level a{w, h, std::vector<float>((size_t)w * h * 4)};
    for (size_t i = 0; i < a.px.size(); i += 4) { const float k = rgba[i + 3] / 255.f; for (int c = 0; c < 3; ++c) a.px[i + c] = rgba[i + c] / 255.f * k; a.px[i + 3] = k; }
    o->l.push_back(std::move(a));
    while (o->l.back().w > 1 || o->l.back().h > 1) {
        const auto& p = o->l.back(); Image::Level q{std::max(1, p.w / 2), std::max(1, p.h / 2), {}}; q.px.resize((size_t)q.w * q.h * 4);
        for (int y = 0; y < q.h; ++y) for (int x = 0; x < q.w; ++x) for (int c = 0; c < 4; ++c) { const int x2 = std::min(x * 2 + 1, p.w - 1), y2 = std::min(y * 2 + 1, p.h - 1), x1 = std::min(x * 2, p.w - 1), y1 = std::min(y * 2, p.h - 1); q.px[((size_t)y * q.w + x) * 4 + c] = (p.px[((size_t)y1 * p.w + x1) * 4 + c] + p.px[((size_t)y1 * p.w + x2) * 4 + c] + p.px[((size_t)y2 * p.w + x1) * 4 + c] + p.px[((size_t)y2 * p.w + x2) * 4 + c]) / 4; }
        o->l.push_back(std::move(q));
    }
    return o;
}
struct Picked { bool v = false; bool operator==(const Picked&) const { return true; } };  // being chosen is no change
struct Decal {
    std::shared_ptr<const Image> img; int side = LEFT; float x = 0, y = 0, w = .5f, h = .5f, turn = 0, solid = 100;  // in meters on its side, from the middle of the car; turn: degrees
    bool flip_x = false, flip_y = false, hidden = false, locked = false, all = false, glass = false; int twin = 0;                   // all: also on mirrors and spoilers in its way; twin: also on the other side, 1 so that it reads right, 2 as in a mirror
    std::wstring title;
    bool cut = false, inked = false; std::array<float, 3> ink{1, 1, 1};      // cut: a hole in all that is under it; inked: all of it in one color
    int shape = -1; std::wstring text, font; bool bold = false, italic = false;  // when it was made here: which shape, or what it says
    std::vector<float> path; float path_w = 0, path_h = 0, line = 0; bool closed = false;  // drawn by hand: x, y and the pull of each point in meters from the middle, how large it was then, how thick the line is (0: filled)
    bool guide = false;                                                       // only to look at while working: the game never gets it
    int group = 0; Picked on;                                                 // 0: on its own
    bool operator==(const Decal&) const = default;
};
// The one on the other side.
inline Decal other(const Decal& d) { Decal o = d; o.side = d.side == LEFT ? RIGHT : d.side == RIGHT ? LEFT : d.side; o.x = -d.x; o.turn = -d.turn; if (d.twin == 2) o.flip_x = !o.flip_x; o.twin = 0; return o; }

constexpr int COVER = 3;  // twin: the picture goes over the whole car and repeats. x, y: where it begins on the top, w, h: how large one is
// The car unfolded into one sheet, for a pattern over all of it: from the top it goes on down the sides, the front and the
// back. Where a spot is on that sheet only depends on where it is on the car, without any jump: so there can't be a seam.
struct Skin {
    static constexpr float STEP = .02f; struct Line { float from = 0; std::vector<float> v; float at(float x) const { if (v.empty()) return 0; const float q = std::clamp((x - from) / STEP, 0.f, v.size() - 1.001f); const int i = (int)q; return v[i] + (v[std::min(i + 1, (int)v.size() - 1)] - v[i]) * (q - i); } };
    Line wide, high, far_[2], up[2]; bool ok = false;  // along the car: how wide it is and how high up its sides begin; across it, front and back: how far that goes and how high up it begins
    static float ramp(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
    static Line line(const Sheet* const* s, int many, const std::vector<float> Sheet::*of, float along, float from, float to, float keep) {
        // keep: only this far from the middle, beyond it stays as it is there. The corners of a car are round
        Line o; const int n = std::max(2, (int)((to - from) / STEP) + 1); o.from = from; o.v.assign(n, 0); std::vector<float> k(n, 0), v(n, 0); const float mid = (from + to) / 2, half = (to - from) / 2 * keep;
        for (int q = 0; q < many; ++q) { const auto& e = (*s[q]).*of; const float way = q ? -along : along; for (int i = 0; i < (int)e.size(); ++i) { if (e[i] < -1e8f) continue; const float a = way * (s[q]->u0 + (i + .5f) * Sheet::CELL); if (std::fabs(a - mid) > half) continue; const int c = std::clamp((int)((a - from) / STEP + .5f), 0, n - 1); v[c] += e[i]; k[c] += 1; } }
        int a = -1, b = -1; for (int i = 0; i < n; ++i) if (k[i] > 0) { v[i] /= k[i]; if (a < 0) a = i; for (int j = b + 1; b >= 0 && j < i; ++j) v[j] = v[b] + (v[i] - v[b]) * (j - b) / (i - b); b = i; } if (a < 0) return Line{}; for (int i = 0; i < a; ++i) v[i] = v[a]; for (int i = b + 1; i < n; ++i) v[i] = v[b];
        for (int pass = 0; pass < 3; ++pass) { for (int i = 0; i < n; ++i) { float t = 0; for (int d = -8; d <= 8; ++d) t += v[std::clamp(i + d, 0, n - 1)]; o.v[i] = t / 17; } v = o.v; } return o;
    }
    void make(const Mesh& m, const Sheet* sheet) {
        const Sheet *side[2] = {&sheet[LEFT], &sheet[RIGHT]}; wide = line(side, 2, &Sheet::edge_x, SIDE[LEFT].right.y, m.lo.y, m.hi.y, .82f); high = line(side, 2, &Sheet::edge_z, SIDE[LEFT].right.y, m.lo.y, m.hi.y, .82f);
        for (int k = 0; k < 2; ++k) { const Sheet* one[2] = {&sheet[k ? BACK : FRONT], &sheet[k ? BACK : FRONT]}; far_[k] = line(one, 2, &Sheet::edge_x, 1, m.lo.x, m.hi.x, .72f); up[k] = line(one, 2, &Sheet::edge_z, 1, m.lo.x, m.hi.x, .72f); } ok = !wide.v.empty();  // both ways: the same left and right
    }
    // how far from the middle a spot is, with the sides folded up
    float across(F3 P) const { const float x = std::fabs(P.x), w = wide.at(P.y); return folded_(x, w, high.at(P.y) - P.z, ramp((x - w + .30f) / .22f)); }
    static float folded_(float x, float w, float below, float k) { return below <= 0 ? x : x + k * (below + ramp(below / .2f) * (w - x)); }  // further down only the height counts: handles and moldings don't shift it
    // u, v: across and along. The second place is for what stands across the sheet somewhere on it (a mirror's front, a scoop); more: how much of that
    void at(F3 P, F3 N, float (&u)[2], float (&v)[2], float& more) const {
        const float x = std::fabs(P.x), h = high.at(P.y), k = ramp((x - wide.at(P.y) + .30f) / .22f); float w[2]; for (int i = 0; i < 2; ++i) w[i] = far_[i].v.empty() ? 0 : ramp(((i ? -P.y : P.y) - far_[i].at(P.x) + .35f) / .25f);
        u[0] = std::copysign(folded_(x, wide.at(P.y), h - P.z, k), P.x); v[0] = P.y + w[0] * std::max(0.f, up[0].at(P.x) - P.z) - w[1] * std::max(0.f, up[1].at(P.x) - P.z);
        const float f = up[0].at(P.x), g = up[1].at(P.x), side = k * ramp((h - P.z) / .10f + .5f), end = std::max(w[0] * ramp((f - P.z) / .10f + .5f), w[1] * ramp((g - P.z) / .10f + .5f));
        const float a = ramp((std::fabs(N.x) - .6f) / .25f) * (1 - side), b = ramp((std::fabs(N.y) - .6f) / .25f) * (1 - end); more = std::max(a, b); u[1] = a > 0 ? P.x + std::copysign(h - P.z, N.x) : u[0]; v[1] = b > 0 ? P.y + std::copysign((N.y > 0 ? f : g) - P.z, N.y) : v[0];
    }
};
inline void find_veil(Mesh& m);
struct Car {
    Mesh m; Sheet sheet[SIDES]; Skin skin; bool ready = false;
    void prepare() { each(SIDES, [&](int i) { sheet[i] = make_sheet(m, i); if (i != TOP) find_edge(sheet[i]); }); skin.make(m, sheet); find_veil(m); ready = true; }
};
struct Placed {  // a decal, ready to be asked about
    const Decal* d; const Side* s; const Sheet* sheet = nullptr; const std::vector<float>* z = nullptr; const std::vector<char>* with = nullptr; const std::vector<char>* more = nullptr; const Sheet* over[2] = {}; const std::vector<char>* down[2] = {}; const Skin* skin = nullptr; const Skin* fold = nullptr; float low = 1, high = 0; float x, y, c, n, iw, ih, reach; bool flip_x, flip_y; float solid; int from = 0; bool copy = false;  // from: which one it is; copy: it is the one on the other side
};
inline int piece_at(const Sheet& s, float x, float y) {  // the piece under a spot, or the nearest one
    const int c = s.cell(x, y); if (c >= 0 && s.label[c] >= 0) return s.label[c];
    const int a = (int)std::floor((x - s.u0) / Sheet::CELL), b = (int)std::floor((y - s.v0) / Sheet::CELL);
    for (int r = 1; r < 90; r += 1 + r / 12) for (int k = 0; k < 24; ++k) { const int i = a + (int)std::lround(r * std::cos(k * .2618f)), j = b + (int)std::lround(r * std::sin(k * .2618f)); if (i >= 0 && j >= 0 && i < s.nu && j < s.nv && s.label[(size_t)j * s.nu + i] >= 0) return s.label[(size_t)j * s.nu + i]; }
    return -1;
}
// The piece a decal is on: the one under its middle, unless that is only a small part of what it covers.
inline int piece_of(const Sheet& s, const Decal& d) {
    const int l = piece_at(s, d.x, d.y); const float t = d.turn * 3.14159265f / 180, c = std::cos(t), n = std::sin(t); std::vector<std::pair<int, int>> v; int all = 0;
    for (int j = 0; j < 11; ++j) for (int i = 0; i < 11; ++i) { const float a = (i / 10.f - .5f) * d.w * .9f, b = (.5f - j / 10.f) * d.h * .9f; const int k = s.cell(d.x + a * c + b * n, d.y - a * n + b * c); if (k < 0 || s.label[k] < 0) continue; ++all; bool had = false; for (auto& q : v) if (q.first == s.label[k]) { ++q.second; had = true; } if (!had) v.push_back({s.label[k], 1}); }
    int own = 0, best = l, most = 0; for (auto& q : v) { if (q.first == l) own = q.second; if (q.second > most) { most = q.second; best = q.first; } } return all >= 20 && own * 7 < all ? best : l;
}
inline std::vector<Placed> place(Car& car, const std::vector<Decal>& all, std::vector<Decal>& keep, bool guides = true) {  // keep: holds the ones for the other side
    std::vector<Placed> o; keep.clear(); keep.reserve(all.size() * 2);
    std::vector<int> from; for (auto& d : all) { if (d.hidden || (d.guide && !guides) || !d.img || d.img->l.empty()) continue; const int i = (int)(&d - all.data()); keep.push_back(d); from.push_back(i); if (d.twin && d.twin != COVER) { keep.push_back(other(d)); from.push_back(~i); } }
    for (size_t k2 = 0; k2 < keep.size() * 2; ++k2) {  // first what covers the whole car: everything else lies on it
        const size_t k = k2 % keep.size(); if ((keep[k].twin == COVER) != (k2 < keep.size())) continue; auto& d = keep[k]; Placed p{}; p.d = &d; p.s = &SIDE[d.side]; p.copy = from[k] < 0; p.from = p.copy ? ~from[k] : from[k]; Sheet& s = car.sheet[d.side]; p.x = d.x; p.y = d.y; const float t = d.turn * 3.14159265f / 180; p.c = std::cos(t); p.n = std::sin(t); p.iw = 1 / std::max(d.w, .001f); p.ih = 1 / std::max(d.h, .001f);
        p.reach = std::hypot(d.w, d.h) / 2; p.flip_x = d.flip_x; p.flip_y = d.flip_y; p.solid = std::clamp(d.solid / 100, 0.f, 1.f); p.sheet = &s; if (d.twin == COVER) { if (car.skin.ok) { p.skin = &car.skin; p.reach = 1e9f; o.push_back(p); } continue; }
        if (!d.all && s.nu) { const int l = piece_of(s, d); if (l >= 0) { p.z = &whole(s, l); p.with = &s.with[l]; p.more = &s.more[l]; } if (d.side > RIGHT) if (const int c = s.cell(d.x, d.y); c >= 0 && s.z[c] > -1e8f) { p.low = s.z[c] - (d.side == TOP ? .16f : .25f); p.high = s.z[c] + (d.side == TOP ? .07f : d.side == FRONT ? .25f : .12f); } } if (!d.all && d.side == TOP) if (const int l = s.nu ? piece_of(s, d) : -1; l >= 0) for (int k : {LEFT, RIGHT}) if (const Sheet& q = car.sheet[k]; !q.edge_x.empty()) {
            auto& go = s.down[l][k]; if (go.empty()) {  // all along between the first and the last place where this piece reaches the edge: doors have next to no top
                go.assign(q.nu, 0); const auto& z = whole(s, l); int a = -1, b = -1, n = 0; for (int i = 0; i < q.nu; ++i) { if (q.edge_x[i] < -1e8f) continue; const float along = q.u0 + (i + .5f) * Sheet::CELL, Y = SIDE[k].right.y * along, X = SIDE[k].out.x * (q.edge_x[i] - .03f); const int t = s.cell(-X, -Y); if (t < 0 || std::fabs(z[t] - q.edge_z[i]) > .16f) continue; if (a < 0) a = i; b = i; ++n; }
                if (n > 20) std::fill(go.begin() + a, go.begin() + b + 1, 1); }
            p.over[k] = &q; p.down[k] = &go; p.fold = car.skin.ok ? &car.skin : nullptr; }
        o.push_back(p);
    }
    return o;
}
// Could it be near this spot at all? Quick, and in doubt yes.
inline bool nearby(const Placed& p, F3 P) { return p.skin || ((p.over[0] || p.over[1] || std::fabs(dot(P, p.s->right) - p.x) < p.reach) && std::fabs(dot(P, p.s->up) - p.y) < p.reach); }
// The place on the car of a spot of a decal's side, also where it is folded down.
inline F3 on_body(const Placed& p, float x, float y) {
    const Side& s = *p.s; if (p.d->side == TOP) { const int k = x > 0 ? LEFT : RIGHT; if (const Sheet* e = p.over[k]; e && p.fold) { const float Y = -y, h = p.fold->high.at(Y), far_ = std::fabs(x); float o = p.fold->wide.at(Y); const int i = std::clamp((int)std::floor((SIDE[k].right.y * Y - e->u0) / Sheet::CELL), 0, e->nu - 1); if ((*p.down[k])[i] && far_ > o) { float z = h; for (int n = 0; n < 6; ++n) { const float w = p.fold->wide.at(Y); z = std::clamp(o + Skin::ramp((h - z) / .2f) * (w - o) + h - far_, e->v0 + .02f, h); const int c = e->cell(e->u0 + (i + .5f) * Sheet::CELL, z); if (c >= 0 && e->z[c] > e->wide[i] - .35f) o = e->z[c]; } return {SIDE[k].out.x * o, Y, z}; } } }
    float z = .8f; if (const Sheet* t = p.sheet; t && t->nu) { const int c = t->cell(std::clamp(x, t->u0 + .01f, t->u0 + t->nu * Sheet::CELL - .01f), std::clamp(y, t->v0 + .01f, t->v0 + t->nv * Sheet::CELL - .01f)); if (c >= 0) z = p.z ? (p.more && (*p.more)[c] ? t->z[c] : (*p.z)[c]) : t->z[c] > -1e8f ? t->z[c] : z; } return s.right * x + s.up * y + s.out * z;
}
// Is a spot on a decal's rectangle, and where on it: a from left to right, b from top to bottom. f: how much it faces that side.
// A place on the side of the car, below its edge, for a decal on the top: how far from the middle it is when the side is folded up.
inline bool folded(const Placed& p, F3 P, F3 N, float& u, float& f) {
    const int k = P.x < 0 ? LEFT : RIGHT; const Sheet* s = p.over[k]; if (!s) return false; const F3 out = SIDE[k].out; const float g = dot(N, out); if (g < .20f) return false; const int c = s->cell(dot(P, SIDE[k].right), P.z); if (c < 0) return false; const int i = c % s->nu; if (s->edge_x[i] < -1e8f || !p.fold || (P.z > s->edge_z[i] && N.z > .35f)) return false;
    const float o = dot(P, out); if (o < s->z[c] - .15f || o < s->wide[i] - .35f) return false;
    if (!(*p.down[k])[i]) return false;  // from this piece of the top, not from the roof
    u = (k == LEFT ? 1.f : -1.f) * p.fold->across(P); f = g; return true;
}
inline bool lands(const Placed& p, F3 P, F3 N, bool away, float fine, float& a, float& b, float& f) {
    if (p.skin) { a = b = .5f; f = 1; return true; }
    if (float u; p.d->side == TOP && !away && folded(p, P, N, u, f)) {
        u -= p.x; const float v = -P.y - p.y; if (std::fabs(u) > p.reach || std::fabs(v) > p.reach) return false; a = (u * p.c - v * p.n) * p.iw + .5f; b = .5f - (u * p.n + v * p.c) * p.ih; const float e = fine * p.iw * .5f, g = fine * p.ih * .5f; return a >= -e && b >= -g && a <= 1 + e && b <= 1 + g;
    }
    f = dot(N, p.s->out); if (f < .02f) return false; if (f < .20f && !p.more) return false;
    const float u = (p.fold ? std::copysign(p.fold->across(P), -P.x) : dot(P, p.s->right)) - p.x, v = dot(P, p.s->up) - p.y; if (std::fabs(u) > p.reach || std::fabs(v) > p.reach) return false;
    a = (u * p.c - v * p.n) * p.iw + .5f; b = .5f - (u * p.n + v * p.c) * p.ih;  // turned clockwise for more
    const float e = fine * p.iw * .5f, g = fine * p.ih * .5f; if (a < -e || b < -g || a > 1 + e || b > 1 + g) return false;
    if (!p.d->all) { if (away) return false; if (p.z) { const int i = p.sheet->cell(dot(P, p.s->right), v + p.y); if (i < 0) return false; const bool crease = p.more && (*p.more)[i] >= 2; if (f < .20f && !crease) return false; const float z = dot(P, p.s->out); if (std::fabs((*p.z)[i] - z) > .07f) { bool too = false; for (int q = p.sheet->first[i]; q < p.sheet->first[i + 1] && !too; ++q) too = (*p.with)[q] && std::fabs(p.sheet->under[q].second - z) < .02f; if (!too && p.more && (*p.more)[i]) { const float top = p.sheet->z[i]; too = z > top - (crease ? ((*p.more)[i] - 2) * .01f : .15f); } if (!too && z > p.low && z < p.high) too = std::fabs(p.sheet->z[i] - z) < .04f; if (!too) return false; } if (crease) f = std::max(f, .24f); } }
    return true;
}
// One spot of a picture. fine: how large a dot is there, in meters. repeat: every other one is turned over, so that any picture goes on without a line.
inline void color_of(const Placed& p, float a, float b, float fine, bool repeat, float (&r)[4]) {
    if (p.flip_x) a = 1 - a; if (p.flip_y) b = 1 - b; const Image& im = *p.d->img; const float dots = std::max(im.l[0].w * p.iw, im.l[0].h * p.ih) * fine; int n = 0; float k = dots; while (k > 1.6f && n + 1 < (int)im.l.size()) { k /= 2; ++n; }
    if (repeat) { a -= 2 * std::floor(a / 2); b -= 2 * std::floor(b / 2); if (a > 1) a = 2 - a; if (b > 1) b = 2 - b; }
    const Image::Level& q = im.l[n]; const float x = a * q.w - .5f, y = b * q.h - .5f; const int i = (int)std::floor(x), j = (int)std::floor(y); const float s = x - i, t = y - j; for (float& c : r) c = 0;
    for (int z = 0; z < 4; ++z) { int X = i + (z & 1), Y = j + z / 2; if (repeat) { X = std::clamp(X, 0, q.w - 1); Y = std::clamp(Y, 0, q.h - 1); } else if (X < 0 || Y < 0 || X >= q.w || Y >= q.h) continue; const float m = (z & 1 ? s : 1 - s) * (z / 2 ? t : 1 - t); const float* o = &q.px[((size_t)Y * q.w + X) * 4]; for (int h = 0; h < 4; ++h) r[h] += o[h] * m; }
}
// The colors decals give a spot, over what c holds.
inline void put(const std::vector<Placed>& all, F3 P, F3 N, bool away, float fine, float c[4]) {
    for (auto& p : all) {
        float r[4], fade = p.solid;
        if (p.skin) {
            float u[2], v[2], more, e[4]; p.skin->at(P, N, u, v, more); const auto get = [&](int i, float (&to)[4]) { const float x = -u[i] - p.x, y = -v[i] - p.y; color_of(p, (x * p.c - y * p.n) * p.iw + .5f, .5f - (x * p.n + y * p.c) * p.ih, fine, true, to); };
            if (more < .999f) get(0, r); if (more > .001f) { get(1, e); if (more >= .999f) memcpy(r, e, sizeof r); else for (int h = 0; h < 4; ++h) r[h] += (e[h] - r[h]) * more; }
        } else { float a, b, f; if (!lands(p, P, N, away, fine, a, b, f)) continue; color_of(p, a, b, fine, false, r); fade *= std::clamp((f - .20f) / .03f, 0.f, 1.f); }
        if (r[3] * fade < .002f) continue;
        if (p.d->cut) { for (int h = 0; h < 4; ++h) c[h] *= 1 - r[3] * fade; continue; } if (p.d->inked) for (int h = 0; h < 3; ++h) r[h] = p.d->ink[h] * r[3];
        for (int h = 0; h < 4; ++h) c[h] = c[h] * (1 - r[3] * fade) + r[h] * fade;
    }
}

// ---- windows (glass.hpp) ----
enum Pane { P_LEFT, P_RIGHT, P_REAR, P_WIND, P_ROOF };
// The colors of the decals that go over glass too, for a spot of a window.
inline void put_glass(const std::vector<Placed>& all, const Skin& skin, int kind, F3 P, F3 N, float fine, float c[4]) {
    for (auto& p : all) { if (!p.d->glass) continue; float r[4], fade = p.solid;
        if (p.skin) { float u[2], v[2], more, e[4]; p.skin->at(P, N, u, v, more); const auto get = [&](int i, float (&to)[4]) { const float x = -u[i] - p.x, y = -v[i] - p.y; color_of(p, (x * p.c - y * p.n) * p.iw + .5f, .5f - (x * p.n + y * p.c) * p.ih, fine, true, to); }; if (more < .999f) get(0, r); if (more > .001f) { get(1, e); if (more >= .999f) memcpy(r, e, sizeof r); else for (int h = 0; h < 4; ++h) r[h] += (e[h] - r[h]) * more; } }
        else { if (p.d->side <= RIGHT && kind != p.d->side) continue; const float f = dot(N, p.s->out); if (f < .12f) continue; const float u = (p.d->side == TOP ? std::copysign(skin.across(P), -P.x) : dot(P, p.s->right)) - p.x, v = dot(P, p.s->up) - p.y; if (std::fabs(u) > p.reach || std::fabs(v) > p.reach) continue; const float a = (u * p.c - v * p.n) * p.iw + .5f, b = .5f - (u * p.n + v * p.c) * p.ih, e = fine * p.iw * .5f, g = fine * p.ih * .5f; if (a < -e || b < -g || a > 1 + e || b > 1 + g) continue; color_of(p, a, b, fine, false, r); fade *= std::clamp((f - .12f) / .06f, 0.f, 1.f); }
        if (r[3] * fade < .002f) continue; if (p.d->cut) { for (int h = 0; h < 4; ++h) c[h] *= 1 - r[3] * fade; continue; } if (p.d->inked) for (int h = 0; h < 3; ++h) r[h] = p.d->ink[h] * r[3]; for (int h = 0; h < 4; ++h) c[h] = c[h] * (1 - r[3] * fade) + r[h] * fade; }
}
inline bool any_glass(const std::vector<Placed>& all) { for (auto& p : all) if (p.d->glass && !p.d->cut) return true; return false; }
// The same for a spot that is only drawn: which window it is goes by the way it looks.
inline void on_glass(const std::vector<Placed>& all, const Skin& skin, F3 P, F3 N, float fine, float c[4]) { if (!skin.ok || P.z < skin.high.at(P.y) - .04f) return; put_glass(all, skin, N.y > .2f && N.y > std::fabs(N.x) ? P_WIND : std::fabs(N.x) > std::fabs(N.y) ? (N.x < 0 ? P_LEFT : P_RIGHT) : P_REAR, P, N, fine, c); }

// ---- drawing ----
struct Camera { float turn = -35, tilt = 14, far_ = 6.5f, fov = 32; F3 at{0, 0, .1f}; };  // turn, tilt: degrees around the car
struct Lens { F3 eye, r, u, f; float k, cx, cy; };
inline Lens lens(const Camera& c, int w, int h) {
    const float a = c.turn * 3.14159265f / 180, b = c.tilt * 3.14159265f / 180; Lens l; const F3 back{std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b)};
    l.f = back * -1; l.eye = c.at + back * c.far_; l.r = {-std::sin(a), std::cos(a), 0}; l.u = cross(l.r, l.f); l.k = h / 2.f / std::tan(c.fov * 3.14159265f / 360); if (const float q = w / 2.f / std::tan(c.fov * 3.14159265f / 360 * 1.25f); q < l.k) l.k = q; l.cx = w / 2.f; l.cy = h / 2.f; return l;
}
inline bool project(const Lens& l, F3 p, float& x, float& y) { const F3 d = p - l.eye; const float z = dot(d, l.f); if (z < .05f) return false; x = l.cx + dot(d, l.r) / z * l.k; y = l.cy - dot(d, l.u) / z * l.k; return true; }
inline F3 ray(const Lens& l, float x, float y) { return unit(l.f + l.r * ((x - l.cx) / l.k) + l.u * ((l.cy - y) / l.k)); }

inline void find_veil(Mesh& m) {
    m.veil.assign(m.T.size(), 0); constexpr float C = .01f; const int w = (int)((m.hi.x - m.lo.x) / C) + 2, h = std::max((int)((m.hi.y - m.lo.y) / C), (int)((m.hi.z - m.lo.z) / C)) + 2; if (w < 3 || h < 3 || (int64_t)w * h > 9000000) return;
    for (int way = 0; way < 2; ++way) {  // from above, then from the front for upright windshields
        const auto up = [&](const F3& p) { return way ? p.z - m.lo.z : p.y - m.lo.y; }; const auto out = [&](const F3& p) { return way ? p.y : p.z; }; std::vector<float> z((size_t)w * h, -1e9f); std::vector<int> who(z.size(), -1);
        const auto flat = [&](size_t t) { const auto& T = m.T[t]; return unit(cross(m.P[T[1]] - m.P[T[0]], m.P[T[2]] - m.P[T[0]])); };
        for (size_t t = 0; t < m.T.size(); ++t) { if (m.kind[t] != GLASS || m.away[t]) continue; float x[3], y[3], o[3]; for (int j = 0; j < 3; ++j) { const F3& p = m.P[m.T[t][j]]; x[j] = (p.x - m.lo.x) / C; y[j] = up(p) / C; o[j] = out(p); } const float d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2]); if (std::fabs(d) < 1e-4f) continue;
            for (int j = std::max(0, (int)std::ceil(std::min({y[0], y[1], y[2]}))); j <= std::min(h - 1, (int)std::floor(std::max({y[0], y[1], y[2]}))); ++j) for (int i = std::max(0, (int)std::ceil(std::min({x[0], x[1], x[2]}))); i <= std::min(w - 1, (int)std::floor(std::max({x[0], x[1], x[2]}))); ++i) { const float a = ((y[1] - y[2]) * (i - x[2]) + (x[2] - x[1]) * (j - y[2])) / d, b = ((y[2] - y[0]) * (i - x[2]) + (x[0] - x[2]) * (j - y[2])) / d; if (a < -.001f || b < -.001f || a + b > 1.001f) continue; const float q = a * o[0] + b * o[1] + (1 - a - b) * o[2]; const size_t k = (size_t)j * w + i; if (q > z[k]) { z[k] = q; who[k] = (int)t; } } }
        for (size_t t = 0; t < m.T.size(); ++t) { if (m.kind[t] != DARK || m.veil[t]) continue; const auto& T = m.T[t]; const F3 n = flat(t), mid = (m.P[T[0]] + m.P[T[1]] + m.P[T[2]]) * (1 / 3.f); bool over = true;
            for (int j = 0; j < 4 && over; ++j) { const F3 p = j < 3 ? m.P[T[j]] * .7f + mid * .3f : mid; const int x = (int)std::lround((p.x - m.lo.x) / C), y = (int)std::lround(up(p) / C); int k = -1; for (int r = 0; r < 9 && k < 0; ++r) { const int X = x + (r % 3 + 1) % 3 - 1, Y = y + (r / 3 + 1) % 3 - 1; if (X >= 0 && Y >= 0 && X < w && Y < h && who[(size_t)Y * w + X] >= 0) k = Y * w + X; } if (k < 0) { over = false; break; }
                const F3 g = flat((size_t)who[k]); const float gap = dot(p - m.P[m.T[who[k]][0]], dot(g, way ? F3{0, 1, 0} : F3{0, 0, 1}) < 0 ? g * -1 : g); over = std::fabs(dot(n, g)) > .9f && gap > -.012f && gap < .035f; }
            m.veil[t] = over; }
    }
}
struct Frame {  // what is seen at each dot
    int w = 0, h = 0; Lens l; std::vector<int> tri; std::vector<float> z, a, b;
    void look(const Mesh& m, const Lens& ln, int W, int H) {
        w = W; h = H; l = ln; const size_t n = (size_t)w * h; tri.assign(n, -1); z.assign(n, 0); a.resize(n); b.resize(n);  // z: one over the distance
        struct Q { float x, y, i; }; std::vector<Q> s(m.P.size());
        each(16, [&](int t) { for (size_t i = m.P.size() * t / 16; i < m.P.size() * (t + 1) / 16; ++i) { const F3 d = m.P[i] - l.eye; const float q = dot(d, l.f); if (q < .05f) { s[i].i = -1; continue; } s[i] = {l.cx + dot(d, l.r) / q * l.k, l.cy - dot(d, l.u) / q * l.k, 1 / q}; } });
        const int bands = std::clamp(h / 24, 1, 48); std::vector<std::vector<int>> list(bands);
        for (size_t t = 0; t < m.T.size(); ++t) { if (m.clear(t)) continue; const Q &p = s[m.T[t][0]], &q = s[m.T[t][1]], &r = s[m.T[t][2]]; if (p.i < 0 || q.i < 0 || r.i < 0) continue; const float y0 = std::min({p.y, q.y, r.y}), y1 = std::max({p.y, q.y, r.y}), x0 = std::min({p.x, q.x, r.x}), x1 = std::max({p.x, q.x, r.x}); if (y1 < 0 || y0 >= h || x1 < 0 || x0 >= w) continue; if (std::floor(x1 - .5f) < std::ceil(x0 - .5f) || std::floor(y1 - .5f) < std::ceil(y0 - .5f)) continue;
            for (int k = std::clamp((int)(y0 * bands / h), 0, bands - 1), e = std::clamp((int)(y1 * bands / h), 0, bands - 1); k <= e; ++k) list[k].push_back((int)t); }
        each(bands, [&](int k) {
            const int Y0 = h * k / bands, Y1 = h * (k + 1) / bands;
            for (int t : list[k]) {
                const Q &p = s[m.T[t][0]], &q = s[m.T[t][1]], &r = s[m.T[t][2]]; const float d = (q.y - r.y) * (p.x - r.x) + (r.x - q.x) * (p.y - r.y); if (std::fabs(d) < 1e-7f) continue; const float id = 1 / d;
                const int x0 = std::max(0, (int)std::ceil(std::min({p.x, q.x, r.x}) - .5f)), x1 = std::min(w - 1, (int)std::floor(std::max({p.x, q.x, r.x}) - .5f)), y0 = std::max(Y0, (int)std::ceil(std::min({p.y, q.y, r.y}) - .5f)), y1 = std::min(Y1 - 1, (int)std::floor(std::max({p.y, q.y, r.y}) - .5f));
                const float ax = (q.y - r.y) * id, bx = (r.y - p.y) * id;
                for (int y = y0; y <= y1; ++y) { const float Y = y + .5f - r.y; float A = ax * (x0 + .5f - r.x) + (r.x - q.x) * id * Y, B = bx * (x0 + .5f - r.x) + (p.x - r.x) * id * Y; size_t c = (size_t)y * w + x0;
                    for (int x = x0; x <= x1; ++x, ++c, A += ax, B += bx) { if (A < 0 || B < 0 || A + B > 1) continue; const float i = A * p.i + B * q.i + (1 - A - B) * r.i; if (i <= z[c]) continue; z[c] = i; tri[c] = t; a[c] = A * p.i / i; b[c] = B * q.i / i; } }
            }
        });
    }
    F3 spot(const Mesh& m, size_t c) const { const auto& t = m.T[tri[c]]; return m.P[t[0]] * a[c] + m.P[t[1]] * b[c] + m.P[t[2]] * (1 - a[c] - b[c]); }
    F3 faces(const Mesh& m, size_t c) const { const auto& t = m.T[tri[c]]; return unit(m.N[t[0]] * a[c] + m.N[t[1]] * b[c] + m.N[t[2]] * (1 - a[c] - b[c])); }
};
struct Look { float paint[3] = {.55f, .57f, .60f}, top[3] = {.10f, .12f, .17f}, low[3] = {.055f, .065f, .095f}, glow[3] = {}; float ground = -.6f; bool clear = false; };  // clear: nothing behind the car, and how much of each dot is car goes in the top byte
inline float soft(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
inline float five(float x) { const float y = x * x; return y * y * x; }
// A studio: a long light above, a paler one at each side, and a dark floor.
inline float studio(F3 r) { const float up = r.z; float v = .10f + .30f * soft(-.05f, .5f, up); v += 1.5f * soft(.80f, .93f, up) * soft(.55f, .35f, std::fabs(r.x)); v += .55f * soft(.12f, .26f, up) * soft(.62f, .46f, up); if (up < 0) v *= .35f + .65f * soft(-.25f, 0, up); return v; }
struct Curve { float up[4097]; uint8_t down[4097]; Curve() { for (int i = 0; i <= 4096; ++i) { up[i] = std::pow(i / 4096.f, 2.2f); down[i] = (uint8_t)std::lround(std::pow(i / 4096.f, 1 / 2.2f) * 255); } } };
inline const Curve CURVE;
// px: 32 bits each, 0x00RRGGBB, `row` of them to a line. many: dots for each of them, across and down.
inline void draw(const Frame& f, const Car& car, const std::vector<Placed>& decals, const Look& k, uint32_t* px, int row, int many) {
    const Mesh& m = car.m; const int W = f.w / many, H = f.h / many; const float mx = (m.lo.x + m.hi.x) / 2, my = (m.lo.y + m.hi.y) / 2, sx = (m.hi.x - m.lo.x) / 2, sy = (m.hi.y - m.lo.y) / 2;
    const bool windows = any_glass(decals); each(H, [&](int Y) {
        for (int X = 0; X < W; ++X) {
            int s[3] = {}, seen = 0;
            for (int q = 0; q < many * many; ++q) {
                const int x = X * many + q % many, y = Y * many + q / many; const size_t c = (size_t)y * f.w + x; float o[3];
                const F3 d = ray(f.l, x + .5f, y + .5f);
                if (f.tri[c] < 0 && k.clear) continue;
                seen += f.tri[c] >= 0; if (f.tri[c] < 0) {
                    // a dark room with the last of a sunset where the floor ends
                    const float t = std::clamp(d.z * 2.2f, 0.f, 1.f), glow = std::exp(-std::fabs(d.z) * (d.z > 0 ? 9.f : 26.f)); for (int i = 0; i < 3; ++i) o[i] = k.low[i] * (1 - t) + k.top[i] * t + glow * k.glow[i];
                    if (d.z < -.012f) { const F3 g = f.l.eye + d * ((k.ground - f.l.eye.z) / d.z); const float e = std::hypot(std::max(0.f, std::fabs(g.x - mx) - sx * .84f), std::max(0.f, std::fabs(g.y - my) - sy * .92f)), far_ = std::hypot(g.x - mx, g.y - my), lit = .030f * std::exp(-far_ * far_ / 16); o[0] += lit; o[1] += lit * .8f; o[2] += lit * 1.15f; for (int i = 0; i < 3; ++i) o[i] *= 1 - .88f * std::exp(-e * e * 14); }
                } else {
                    const int t = f.tri[c]; const F3 P = f.spot(m, c); F3 N = f.faces(m, c); const auto& T = m.T[t]; const F3 G = unit(cross(m.P[T[1]] - m.P[T[0]], m.P[T[2]] - m.P[T[0]])); if (dot(N, d) > .15f) N = N * -1; (void)G;
                    const uint8_t kind = m.kind[t]; float base[4] = {k.paint[0], k.paint[1], k.paint[2], 1}, gloss = .09f;
                    if (kind == GLASS) { base[0] = .018f; base[1] = .022f; base[2] = .028f; gloss = .11f; if (windows) { const float fine = 1 / f.z[c] / f.l.k / std::max(.25f, std::fabs(dot(N, d))); float w[4] = {}; on_glass(decals, car.skin, P, N, fine, w); const float a = w[3]; for (int i = 0; i < 3; ++i) base[i] = base[i] * (1 - a) + (a > 0 ? CURVE.up[(int)(std::clamp(w[i] / a, 0.f, 1.f) * 4096)] * a : 0); } } else if (kind == DARK) { base[0] = base[1] = base[2] = .042f; gloss = .02f; } else if (kind == TYRE) { base[0] = base[1] = base[2] = .022f; gloss = .008f; } else if (kind == RIM) { base[0] = base[1] = .20f; base[2] = .215f; gloss = .10f; }
                    else {
                        const float fine = 1 / f.z[c] / f.l.k / std::max(.25f, std::fabs(dot(N, d))); float w[4] = {}; put(decals, P, N, m.away[t], fine, w); const float a = w[3]; for (int i = 0; i < 3; ++i) base[i] = base[i] * (1 - a) + (a > 0 ? CURVE.up[(int)(std::clamp(w[i] / a, 0.f, 1.f) * 4096)] * a : 0);
                    }
                    const F3 r = d - N * (2 * dot(d, N)); const float fres = gloss + (1 - gloss) * .55f * five(1 - std::clamp(-dot(d, N), 0.f, 1.f)) * (gloss > .015f), lit = .34f + .34f * (N.z * .5f + .5f) + .42f * std::max(0.f, dot(N, unit({-.35f, .25f, .9f}))) + .28f * std::max(0.f, dot(N, d * -1));
                    const float e = studio(r); for (int i = 0; i < 3; ++i) o[i] = base[i] * lit + e * fres * (kind <= TRIM_PAINT || kind == GLASS || kind == RIM ? 1.f : .3f);
                }
                for (int i = 0; i < 3; ++i) s[i] += CURVE.down[(int)(std::clamp(o[i], 0.f, 1.f) * 4096)];
            }
            const int n = many * many; px[(size_t)Y * row + X] = (uint32_t)((s[0] + n / 2) / n) << 16 | (uint32_t)((s[1] + n / 2) / n) << 8 | (uint32_t)((s[2] + n / 2) / n) | (k.clear ? (uint32_t)(seen * 255 / n) << 24 : 0);
        }
    });
}

// ---- the picture for the game ----
constexpr int SIZE = 2048, GAME_SIZE = 4096;  // to look at here; what the game gets
struct Baked { std::vector<float> color, solid; std::vector<uint8_t> has; };  // color: red, green and blue; solid: 0 to 1; each N x N
inline Baked bake(const Car& car, const std::vector<Placed>& decals, const int N = SIZE) {
    const Mesh& m = car.m; std::vector<int> tri((size_t)N * N, -1); std::vector<float> A(tri.size()), B(tri.size()); struct Too { size_t c; int t; float a, b; }; std::vector<std::vector<Too>> too(64);  // too: another part on the same place of the picture
    for (int pass = 0; pass < 2; ++pass) {  // the body first; what else is painted only gets what is left
        std::vector<std::vector<int>> list(64); for (size_t t = 0; t < m.T.size(); ++t) if (m.kind[t] == (pass ? TRIM_PAINT : PAINT)) { float y0 = 9, y1 = -9; for (uint32_t i : m.T[t]) { y0 = std::min(y0, m.U[i * 2 + 1]); y1 = std::max(y1, m.U[i * 2 + 1]); } for (int k = std::clamp((int)(y0 * 64 - .1f), 0, 63); k <= std::clamp((int)(y1 * 64 + .1f), 0, 63); ++k) list[k].push_back((int)t); }
        each(64, [&](int k) {
            const int Y0 = N / 64 * k, Y1 = Y0 + N / 64;
            for (int t : list[k]) {
                float x[3], y[3]; for (int j = 0; j < 3; ++j) { x[j] = m.U[m.T[t][j] * 2] * N; y[j] = m.U[m.T[t][j] * 2 + 1] * N; }
                const float d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2]); if (std::fabs(d) < 1e-6f) continue;
                const int x0 = std::max(0, (int)std::floor(std::min({x[0], x[1], x[2]}) - .5f)), x1 = std::min(N - 1, (int)std::ceil(std::max({x[0], x[1], x[2]}))), y0 = std::max(Y0, (int)std::floor(std::min({y[0], y[1], y[2]}) - .5f)), y1 = std::min(Y1 - 1, (int)std::ceil(std::max({y[0], y[1], y[2]})));
                for (int j = y0; j <= y1; ++j) for (int i = x0; i <= x1; ++i) { const float p = ((y[1] - y[2]) * (i + .5f - x[2]) + (x[2] - x[1]) * (j + .5f - y[2])) / d, q = ((y[2] - y[0]) * (i + .5f - x[2]) + (x[0] - x[2]) * (j + .5f - y[2])) / d; if (p < -1e-4f || q < -1e-4f || p + q > 1.0001f) continue; const size_t c = (size_t)j * N + i; if (tri[c] >= 0) { if (tri[c] != t && p > .001f && q > .001f && p + q < .999f) { const auto& O = m.T[tri[c]]; const F3 e = m.P[O[0]] * A[c] + m.P[O[1]] * B[c] + m.P[O[2]] * (1 - A[c] - B[c]) - (m.P[m.T[t][0]] * p + m.P[m.T[t][1]] * q + m.P[m.T[t][2]] * (1 - p - q)); if (dot(e, e) > .008f * .008f) too[k].push_back({c, t, p, q}); } continue; } tri[c] = t; A[c] = p; B[c] = q; }
            }
        });
    }
    // how large a dot of the picture is on the car
    double uv = 0, m2 = 0; for (size_t t = 0; t < m.T.size(); ++t) if (m.kind[t] == PAINT) { const auto& T = m.T[t]; uv += std::fabs((double)(m.U[T[1] * 2] - m.U[T[0] * 2]) * (m.U[T[2] * 2 + 1] - m.U[T[0] * 2 + 1]) - (double)(m.U[T[1] * 2 + 1] - m.U[T[0] * 2 + 1]) * (m.U[T[2] * 2] - m.U[T[0] * 2])) / 2; const F3 q = cross(m.P[T[1]] - m.P[T[0]], m.P[T[2]] - m.P[T[0]]); m2 += std::sqrt(dot(q, q)) / 2; }
    const float fine = uv > 0 ? (float)std::sqrt(m2 / uv) / N : .003f;
    Baked o; o.color.assign(tri.size() * 3, 0); o.solid.assign(tri.size(), 0); std::vector<uint8_t> has(tri.size());  // 1: there is car, 2: a color
    each(N / 8, [&](int k) { for (size_t c = (size_t)k * 8 * N; c < (size_t)(k + 1) * 8 * N; ++c) if (const int t = tri[c]; t >= 0) {
        const auto& T = m.T[t]; const float a = A[c], b = B[c], g = 1 - a - b; const F3 P = m.P[T[0]] * a + m.P[T[1]] * b + m.P[T[2]] * g, Q = unit(m.N[T[0]] * a + m.N[T[1]] * b + m.N[T[2]] * g); float w[4] = {}; put(decals, P, Q, m.away[t], fine, w);
        has[c] = 1; o.solid[c] = std::clamp(w[3], 0.f, 1.f); if (w[3] > .01f) { has[c] = 3; for (int i = 0; i < 3; ++i) o.color[c * 3 + i] = std::clamp(w[i] / w[3], 0.f, 1.f); } } });
    // Where two parts share a place of the picture (a stock hood and another one), it is enough when one of them has the decal.
    each(64, [&](int k) { for (auto& e : too[k]) { if (has[e.c] != 1) continue; const auto& T = m.T[e.t]; const float g = 1 - e.a - e.b; float w[4] = {}; put(decals, m.P[T[0]] * e.a + m.P[T[1]] * e.b + m.P[T[2]] * g, unit(m.N[T[0]] * e.a + m.N[T[1]] * e.b + m.N[T[2]] * g), m.away[e.t], fine, w); if (w[3] <= .01f) continue; has[e.c] = 3; o.solid[e.c] = std::clamp(w[3], 0.f, 1.f); for (int i = 0; i < 3; ++i) o.color[e.c * 3 + i] = std::clamp(w[i] / w[3], 0.f, 1.f); tri[e.c] = e.t; A[e.c] = e.a; B[e.c] = e.b; } });
    // The narrow lips of doors and hoods look sideways, so nothing lands on them: next to a decal they take it as if they looked its way.
    { const std::vector<uint8_t> was = has; const auto normal = [&](size_t e) { const auto& T = m.T[tri[e]]; return unit(m.N[T[0]] * A[e] + m.N[T[1]] * B[e] + m.N[T[2]] * (1 - A[e] - B[e])); };
        each(N / 8, [&](int k) { for (int y = k * 8; y < (k + 1) * 8; ++y) for (int x = 0; x < N; ++x) { const size_t c = (size_t)y * N + x; if (was[c] != 1) continue; bool done = false;
            for (int r = 1; r <= N / 1024 && !done; ++r) for (int q = 0; q < 8 && !done; ++q) { static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1}; const int X = x + dx[q] * r, Y = y + dy[q] * r; if (X < 0 || Y < 0 || X >= N || Y >= N) continue; const size_t e = (size_t)Y * N + X; if (was[e] != 3) continue;
                const F3 M = normal(e); if (dot(M, normal(c)) > .999f) continue; const auto& T = m.T[tri[c]]; float w[4] = {}; put(decals, m.P[T[0]] * A[c] + m.P[T[1]] * B[c] + m.P[T[2]] * (1 - A[c] - B[c]), M, m.away[tri[c]], fine, w); if (w[3] <= .01f) continue;
                done = true; has[c] = 3; o.solid[c] = std::clamp(w[3], 0.f, 1.f); for (int i = 0; i < 3; ++i) o.color[c * 3 + i] = std::clamp(w[i] / w[3], 0.f, 1.f); } } }); }
    // Panels end somewhere on the picture: the last dots carry on a little, so that nothing pale shows along the gaps.
    // Colors also go under the soft edges of decals.
    for (int n = 0; n < N * 12 / 2048; ++n) {
        std::vector<uint8_t> now = has; std::atomic<bool> any{false};
        each(N / 32, [&](int k) { for (int y = k * 32; y < (k + 1) * 32; ++y) for (int x = 0; x < N; ++x) {
            const size_t c = (size_t)y * N + x; if (has[c] == 3) continue; float s[3] = {}, a = 0; int cs = 0, as = 0;
            for (int q = 0; q < 8; ++q) { static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1}; const int X = x + dx[q], Y = y + dy[q]; if (X < 0 || Y < 0 || X >= N || Y >= N) continue; const size_t e = (size_t)Y * N + X; if (has[e] & 2) { for (int i = 0; i < 3; ++i) s[i] += o.color[e * 3 + i]; ++cs; } if (has[e] & 1) { a += o.solid[e]; ++as; } }
            if (!(has[c] & 2) && cs) { for (int i = 0; i < 3; ++i) o.color[c * 3 + i] = s[i] / cs; now[c] |= 2; any = true; } if (!(has[c] & 1) && as) { o.solid[c] = a / as; now[c] |= 1; any = true; } } });
        has.swap(now); if (!any) break;
    }
    o.has = std::move(has); return o;
}
}  // namespace car3d
