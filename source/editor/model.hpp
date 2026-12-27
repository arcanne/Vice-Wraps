// Reads the outside of a car model (.#ft) of GTA VI, following OpenRAGE's notes on the format.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

struct V3 { double x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double len(V3 a) { return std::sqrt(dot(a, a)); }
inline double at(const V3& a, int i) { return i == 0 ? a.x : i == 1 ? a.y : a.z; }

struct Bone { std::string name; int parent; V3 t; double q[4]; };
struct Tri { V3 p[3], n[3]; int bone; bool smooth; int shader = 0; float uv[3][2] = {}; bool mapped = false; };  // n: the light direction stored for each corner; uv: its place on the paint job's picture, when it is on it
struct CarModel { std::vector<Bone> bones; std::vector<Tri> tris; std::vector<uint32_t> shaders; };  // shaders: the kinds of material, by number

class Reader {
    const std::vector<uint8_t>& d;
    static constexpr uint64_t S = 0x50000000, G = 0x60000000;
    size_t gfx = 0;
    [[noreturn]] static void bad(const char* why) { throw std::runtime_error(why); }
    template <class T> T get(size_t a) const {
        if (a > d.size() || d.size() - a < sizeof(T)) bad("a pointer goes past the end");
        T v; memcpy(&v, d.data() + a, sizeof v); return v;
    }
    uint64_t u64(size_t a) const { return get<uint64_t>(a); }
    uint32_t u32(size_t a) const { return get<uint32_t>(a); }
    uint16_t u16(size_t a) const { return get<uint16_t>(a); }
    uint8_t u8(size_t a) const { return get<uint8_t>(a); }
    bool sys(size_t a) const { uint64_t v = u64(a); return v >= S && v < G; }
    size_t p(size_t a) const { uint64_t v = u64(a); if (v < S || v >= G) bad("not a pointer"); return (size_t)(v - S); }
    V3 f3(size_t a) const { return {get<float>(a), get<float>(a + 4), get<float>(a + 8)}; }
    std::string name(size_t a) const { size_t b = p(a), e = b; while (u8(e)) ++e; return std::string((const char*)d.data() + b, e - b); }
    size_t bytes(size_t b) const { return (size_t)u32(b + 8) * u16(b + 12); }
    size_t place(size_t b) const { uint64_t v = u64(b + 24); if (v < G) bad("not picture memory"); return (size_t)(v - G); }

    static V3 unpack_normal(uint32_t w) {
        double x = (w & 1023) / 1023. * 2 - 1, y = (w >> 10 & 1023) / 1023. * 2 - 1, z = 1 - std::fabs(x) - std::fabs(y);
        if (z < 0) { double a = (1 - std::fabs(y)) * (x < 0 ? -1 : 1), b = (1 - std::fabs(x)) * (y < 0 ? -1 : 1); x = a; y = b; }
        V3 v{x, y, z}; return v * (1 / len(v));
    }
    void mesh(size_t vb, size_t ib, int only_bone, int shader, CarModel& out) const {
        const size_t f = p(vb + 64), n = u32(f + 0x138) >> 10, base = gfx + place(vb), size = bytes(vb);
        if (n == 0 || n > 4000000 || base > d.size() || size > d.size() - base) bad("a mesh goes past the end");
        auto off = [&](int i) { return base + u32(f + i * 4); };
        auto width = [&](int i) { return (int)u8(f + 0xD0 + i); };
        auto kind = [&](int i) { return (int)u8(f + 0x104 + i); };
        std::vector<V3> P(n), N;
        if (width(0) == 12 && kind(0) == 6) for (size_t i = 0; i < n; ++i) P[i] = f3(off(0) + i * 12);
        else if (width(0) == 8 && kind(0) == 16) {
            const V3 low = f3(base + 96), step = f3(base + 112);
            const uint32_t order = u32(base + 108);
            for (size_t i = 0; i < n; ++i) {
                const uint64_t q = u64(off(0) + i * 8);
                const V3 k{(double)(q >> 8 & 0xFFFFFF), (double)((q >> 32 & 0xFFFF) << 8 | (q & 0xFF)), (double)(q >> 48)};
                const V3 v{low.x + step.x * k.x, low.y + step.y * k.y, low.z + step.z * k.z};
                P[i] = order == 0 ? V3{v.z, v.y, v.x} : order == 1 ? V3{v.y, v.z, v.x} : v;
            }
        } else bad("positions are kept in another way");
        if (width(4) == 4 && kind(4) == 41) { N.resize(n); for (size_t i = 0; i < n; ++i) N[i] = unpack_normal(u32(off(4) + i * 4)); }
        std::vector<float> U;  // number 30: the picture of a paint job
        if (width(30) == 8 && kind(30) == 16) { U.resize(n * 2); for (size_t i = 0; i < n * 2; ++i) U[i] = get<float>(off(30) + i * 4); }
        else if (width(30) == 4 && kind(30) == 38) { U.resize(n * 2); const float k = get<float>(base + 124); for (size_t i = 0; i < n * 2; ++i) U[i] = std::max((int16_t)u16(off(30) + i * 2) / 32767.f, -1.f) * k; }
        for (float& v : U) if (!std::isfinite(v)) v = -1;
        std::vector<int> B(n, only_bone);
        {
            const int w = width(20), k = kind(20), parts = k == 62 || k == 57 ? 1 : 4, each = w ? w / parts : 0;
            const bool known = (w == 1 && k == 62) || (w == 2 && k == 57) || (w == 4 && k == 30) || (w == 8 && k == 12) || (w == 16 && k == 3);
            const bool weights = parts == 4 && width(16) == 4 && kind(16) == 28;
            if (known) for (size_t i = 0; i < n; ++i) {
                int best = 0;
                if (weights) for (int j = 1; j < 4; ++j) if (u8(off(16) + i * 4 + j) > u8(off(16) + i * 4 + best)) best = j;
                const size_t a = off(20) + i * w + best * each;
                B[i] = each == 1 ? u8(a) : each == 2 ? u16(a) : (int)u32(a);
            }
        }
        const size_t x = gfx + place(ib), xs = bytes(ib);
        if (x > d.size() || xs > d.size() - x) bad("an index list goes past the end");
        auto word = [&](size_t i) { return u32(x + i * 4); };
        const uint32_t flags = word(0); const size_t groups = flags & (flags & 0x40000000 ? 0xFFFF : 0x7FFFFFFF);
        const size_t tn = word(1), ta = 3 + groups * 4, ra = ta + tn; const bool wide = !(flags & 0x80000000);
        auto up = [](size_t low, size_t after) { size_t v = (after & ~(size_t)0xFFFF) | low; return v < after ? v + 0x10000 : v; };
        size_t nr = 0, nt = 0;
        for (size_t c = 0; c < groups; ++c) {
            const uint32_t a = word(3 + c * 4), b = word(4 + c * 4);
            const size_t r = (a & 127) + 1, t = (a >> 7 & 127) + 1, fr = up(b & 0xFFFF, nr), ft = up(b >> 16, nt);
            nr = fr + r; nt = ft + t;
            for (size_t i = 0; i < t; ++i) {
                const uint32_t v = word(ta + ft + i);
                Tri T; size_t id[3];
                for (int j = 0; j < 3; ++j) {
                    const size_t ref = fr + (v >> (7 * j) & 127);
                    id[j] = wide ? word(ra + ref) : u16(x + ra * 4 + ref * 2);
                    if (id[j] >= n) bad("a corner that isn't there");
                    T.p[j] = P[id[j]];
                    if (!N.empty()) T.n[j] = N[id[j]];
                }
                const V3 g = cross(T.p[1] - T.p[0], T.p[2] - T.p[0]); const double l = len(g);
                if (l < 1e-12) continue;
                if ((T.smooth = !N.empty()) == false) for (auto& m : T.n) m = g * (1 / l);
                T.shader = shader;
                if (!U.empty()) {
                    T.mapped = true; for (int j = 0; j < 3; ++j) for (int q = 0; q < 2; ++q) { const float v = T.uv[j][q] = U[id[j] * 2 + q]; if (!(v >= -.001f && v <= 1.001f)) T.mapped = false; }
                    if (std::fabs((T.uv[1][0] - T.uv[0][0]) * (T.uv[2][1] - T.uv[0][1]) - (T.uv[1][1] - T.uv[0][1]) * (T.uv[2][0] - T.uv[0][0])) < 1e-9f) T.mapped = false;
                }
                T.bone = B[id[0]] == B[id[1]] || B[id[0]] == B[id[2]] ? B[id[0]] : B[id[1]];
                out.tris.push_back(T);
            }
        }
    }
    bool fits_list(size_t cut, size_t ib) const {
        const size_t x = cut + place(ib), have = bytes(ib);
        if (have < 32 || x + have > d.size()) return false;
        const uint32_t flags = u32(x); const uint64_t groups = flags & (flags & 0x40000000 ? 0xFFFF : 0x7FFFFFFF);
        const uint64_t want = 12 + groups * 16 + (uint64_t)u32(x + 4) * 4 + (uint64_t)u32(x + 8) * (flags & 0x80000000 ? 2 : 4);
        return groups > 0 && want <= have && have - want <= 32 + groups * 20;
    }
    // Positions start with how they are packed: where they begin, how fine they are, and the order of the axes.
    bool fits_corners(size_t cut, size_t vb) const {
        const size_t f = p(vb + 64), x = cut + place(vb), have = bytes(vb);
        if (x + have > d.size()) return false;
        if (u8(f + 0xD0) != 8 || u8(f + 0x104) != 16) return true;
        if (have < 128 || u32(x + 108) > 8) return false;
        for (int i = 0; i < 3; ++i) {
            const float low = get<float>(x + 96 + i * 4), step = get<float>(x + 112 + i * 4);
            if (!(std::fabs(low) < 200) || !(step >= 0 && step < 0.05f) || (low != 0 && std::fabs(low) < 1e-20f) || (step != 0 && step < 1e-20f)) return false;
        }
        return true;
    }
public:
    size_t after_meshes = 0;
    explicit Reader(const std::vector<uint8_t>& file) : d(file) {}
    CarModel read() {
        CarModel out;
        const size_t root = p(24);  // a fragment holds its drawable there
        struct Part { size_t vb, ib; int bone, shader; };
        std::vector<Part> parts;
        std::vector<size_t> lists;
        size_t need = 0;
        for (int lod = 0; lod < 4; ++lod) {
            const size_t q = root + 80 + lod * 8;
            if (!sys(q)) continue;
            const size_t l = p(q), list = p(l); const int count = u16(l + 8);
            for (int m = 0; m < count; ++m) {
                const size_t mo = p(list + m * 8), gs = p(mo + 8);
                const size_t kinds = sys(mo + 32) ? p(mo + 32) : 0;
                for (int g = 0, gc = u16(mo + 16); g < gc; ++g) {
                    const size_t ge = p(gs + g * 8), vb = p(ge + 8), ib = p(p(ge + 64));
                    if (lod == 0) parts.push_back({vb, ib, -1, kinds ? u16(kinds + g * 2) : 0});
                    lists.push_back(ib);
                    for (size_t b : {vb, ib}) need = std::max(need, place(b) + bytes(b));
                }
            }
        }
        if (parts.empty() || need > d.size()) bad("no meshes");
        std::sort(lists.begin(), lists.end());
        lists.erase(std::unique(lists.begin(), lists.end()), lists.end());
        // The second part of the file mostly ends with the last mesh, but some models have more after it.
        // Every index list says how long it is: only where the second part really starts do they all agree.
        size_t cut = (d.size() - need) & ~(size_t)15;  // it starts at a multiple of 16, and the file may end with a few spare bytes
        auto fits = [&](size_t c) { for (size_t ib : lists) if (!fits_list(c, ib)) return false; for (auto& q : parts) if (!fits_corners(c, q.vb)) return false; return true; };
        while (!fits(cut) && cut >= 16) cut -= 16;
        if (!fits(cut)) bad("can't tell where its meshes start");
        gfx = cut;
        after_meshes = d.size() - need - cut;
        if (sys(root + 24)) {
            const size_t a = p(root + 24), l = p(a + 40);
            for (int i = 0, n = u16(a + 108); i < n; ++i) { const size_t b = l + i * 80; out.bones.push_back({name(b + 48), (int16_t)u16(b + 70), f3(b + 16), {get<float>(b), get<float>(b + 4), get<float>(b + 8), get<float>(b + 12)}}); }
        }
        if (sys(root + 16)) { const size_t g = p(root + 16); if (const int c = u16(g + 24); c > 0 && c <= 512) { const size_t l = p(g + 16); for (int i = 0; i < c; ++i) out.shaders.push_back(u32(p(l + i * 8))); } }
        for (auto& q : parts) mesh(q.vb, q.ib, q.bone, q.shader, out);
        return out;
    }
};
