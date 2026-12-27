// A whole paint job as the two pictures the game wants: its colors and where it covers the paint (both BC7), each
// 4096 x 4096 with 11 sizes, laid out in 64 KB tiles the way the graphics card reads them, in a .dgtex for VISE.
#pragma once
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include "car3d.hpp"
namespace paintfile {
using Bytes = std::vector<uint8_t>; constexpr int N = car3d::GAME_SIZE, MIPS = 11; constexpr const char* POOL = "data\\ttdb\\props\\ttdb_props_1_3.ttpf";
// ---- 4 x 4 dots of color to 16 bytes (BC7, kind 6): two colors and sixteen steps from one to the other ----
// Where three colors meet (a black line between red and white) one pair of them isn't enough: kind 1 splits the 16 dots in two
// groups, each with a pair of its own and eight steps. Which dots go together is one of the 64 ways the format knows.
constexpr uint16_t WAYS[64] = {0xCCCC, 0x8888, 0xEEEE, 0xECC8, 0xC880, 0xFEEC, 0xFEC8, 0xEC80, 0xC800, 0xFFEC, 0xFE80, 0xE800, 0xFFE8, 0xFF00, 0xFFF0, 0xF000, 0xF710, 0x008E, 0x7100, 0x08CE, 0x008C, 0x7310, 0x3100, 0x8CCE, 0x088C, 0x3110, 0x6666, 0x366C, 0x17E8, 0x0FF0, 0x718E, 0x399C, 0xAAAA, 0xF0F0, 0x5A5A, 0x33CC, 0x3C3C, 0x55AA, 0x9696, 0xA55A, 0x73CE, 0x13C8, 0x324C, 0x3BDC, 0x6996, 0xC33C, 0x9966, 0x0660, 0x0272, 0x04E4, 0x4E40, 0x2720, 0xC936, 0x936C, 0x39C6, 0x639C, 0x9336, 0x9CC6, 0x817E, 0xE718, 0xCCF0, 0x0FCC, 0x7744, 0xEE22};
constexpr uint8_t SECOND[64] = {15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2, 15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6, 6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15};  // the first dot of the second group that has a bit less
struct Pair7 { int e[2][3], p, idx[16]; float wrong; };
inline Pair7 pair7(const float px[16][3], uint16_t in) {
    static const int W3[8] = {0, 9, 18, 27, 37, 46, 55, 64}; Pair7 best{}; best.wrong = 1e30f; float mean[3] = {}, cov[6] = {}; int n = 0; for (int i = 0; i < 16; ++i) if (in >> i & 1) { ++n; for (int c = 0; c < 3; ++c) mean[c] += px[i][c]; } for (float& m : mean) m /= n;
    for (int i = 0; i < 16; ++i) if (in >> i & 1) { const float r = px[i][0] - mean[0], g = px[i][1] - mean[1], b = px[i][2] - mean[2]; cov[0] += r * r; cov[1] += r * g; cov[2] += r * b; cov[3] += g * g; cov[4] += g * b; cov[5] += b * b; }
    float v[3] = {cov[0] + cov[1] + cov[2], cov[1] + cov[3] + cov[4], cov[2] + cov[4] + cov[5]}; if (std::fabs(v[0]) + std::fabs(v[1]) + std::fabs(v[2]) < 1e-3f) { v[0] = cov[0]; v[1] = cov[3]; v[2] = cov[5]; }
    for (int k = 0; k < 6; ++k) { const float u[3] = {cov[0] * v[0] + cov[1] * v[1] + cov[2] * v[2], cov[1] * v[0] + cov[3] * v[1] + cov[4] * v[2], cov[2] * v[0] + cov[4] * v[1] + cov[5] * v[2]}; const float l = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]); if (l < 1e-6f) break; for (int c = 0; c < 3; ++c) v[c] = u[c] / l; }
    float lo = 1e9f, hi = -1e9f; for (int i = 0; i < 16; ++i) if (in >> i & 1) { const float t = (px[i][0] - mean[0]) * v[0] + (px[i][1] - mean[1]) * v[1] + (px[i][2] - mean[2]) * v[2]; lo = std::min(lo, t); hi = std::max(hi, t); }
    float a[3], b[3]; for (int c = 0; c < 3; ++c) { a[c] = mean[c] + v[c] * lo; b[c] = mean[c] + v[c] * hi; }
    for (int turn = 0; turn < 2; ++turn) {
        const Pair7 before = best; for (int p = 0; p < 2; ++p) {
            Pair7 q{}; q.p = p; float full[2][3]; for (int k = 0; k < 2; ++k) for (int c = 0; c < 3; ++c) { const float want = k ? b[c] : a[c]; int near_ = std::clamp((int)std::lround((want * 127 / 255 - p) / 2), 0, 63); const auto open = [&](int e) { const int s = e << 1 | p; return (float)(s << 1 | s >> 6); }; for (int j : {near_ - 1, near_ + 1}) if (j >= 0 && j < 64 && std::fabs(open(j) - want) < std::fabs(open(near_) - want)) near_ = j; q.e[k][c] = near_; full[k][c] = open(near_); }
            for (int i = 0; i < 16; ++i) if (in >> i & 1) { float least = 1e30f; for (int k = 0; k < 8; ++k) { float o = 0; for (int c = 0; c < 3; ++c) { const float d = full[0][c] + (full[1][c] - full[0][c]) * W3[k] / 64 - px[i][c]; o += d * d; } if (o < least) { least = o; q.idx[i] = k; } } q.wrong += least; }
            if (q.wrong < best.wrong) best = q; }
        if (turn || best.wrong < 4 || best.wrong >= before.wrong) break; float aa = 0, ab = 0, bb = 0, x[3] = {}, y[3] = {}; for (int i = 0; i < 16; ++i) if (in >> i & 1) { const float w = W3[best.idx[i]] / 64.f, u = 1 - w; aa += u * u; ab += u * w; bb += w * w; for (int c = 0; c < 3; ++c) { x[c] += u * px[i][c]; y[c] += w * px[i][c]; } }
        const float det = aa * bb - ab * ab; if (std::fabs(det) < 1e-4f) break; for (int c = 0; c < 3; ++c) { a[c] = (x[c] * bb - y[c] * ab) / det; b[c] = (y[c] * aa - x[c] * ab) / det; }
    }
    return best;
}
inline float bc7_split(const float px[16][3], float under, uint8_t* out) {  // only if it comes out better than "under"
    std::pair<float, int> guess[64]; for (int w = 0; w < 64; ++w) { float s[2][3] = {}, q[2] = {}; int n[2] = {}; float left = 0; for (int i = 0; i < 16; ++i) { const int k = WAYS[w] >> i & 1; ++n[k]; for (int c = 0; c < 3; ++c) { s[k][c] += px[i][c]; q[k] += px[i][c] * px[i][c]; } }  // how far the dots are from the middle of their group, less what lies on its line
        for (int k = 0; k < 2; ++k) { float m[3], cov[6] = {}; for (int c = 0; c < 3; ++c) m[c] = s[k][c] / n[k]; for (int i = 0; i < 16; ++i) if ((WAYS[w] >> i & 1) == k) { const float r = px[i][0] - m[0], g = px[i][1] - m[1], b = px[i][2] - m[2]; cov[0] += r * r; cov[1] += r * g; cov[2] += r * b; cov[3] += g * g; cov[4] += g * b; cov[5] += b * b; }
            float v[3] = {cov[0] + cov[1] + cov[2] + 1e-3f, cov[1] + cov[3] + cov[4], cov[2] + cov[4] + cov[5]}, l = 0; for (int t = 0; t < 3; ++t) { const float u[3] = {cov[0] * v[0] + cov[1] * v[1] + cov[2] * v[2], cov[1] * v[0] + cov[3] * v[1] + cov[4] * v[2], cov[2] * v[0] + cov[4] * v[1] + cov[5] * v[2]}; l = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]); if (l < 1e-6f) break; for (int c = 0; c < 3; ++c) v[c] = u[c] / l; } left += std::max(0.f, cov[0] + cov[3] + cov[5] - l); } guess[w] = {left, w}; }
    std::partial_sort(guess, guess + 4, guess + 64); Pair7 a{}, b{}; int way = -1; for (int t = 0; t < 4; ++t) { const int w = guess[t].second; const Pair7 p = pair7(px, (uint16_t)~WAYS[w]); if (p.wrong >= under) continue; const Pair7 q = pair7(px, WAYS[w]); if (p.wrong + q.wrong < under) { under = p.wrong + q.wrong; a = p; b = q; way = w; } } if (way < 0) return 1e30f;
    const auto turn = [&](Pair7& p, uint16_t in, int first) { if (p.idx[first] < 4) return; std::swap(p.e[0], p.e[1]); for (int i = 0; i < 16; ++i) if (in >> i & 1) p.idx[i] = 7 - p.idx[i]; }; turn(a, (uint16_t)~WAYS[way], 0); turn(b, WAYS[way], SECOND[way]);
    memset(out, 0, 16); int at = 0; const auto bits = [&](int q, int n) { for (int i = 0; i < n; ++i, ++at) if (q >> i & 1) out[at / 8] |= 1 << at % 8; };
    bits(2, 2); bits(way, 6); for (int c = 0; c < 3; ++c) { bits(a.e[0][c], 6); bits(a.e[1][c], 6); bits(b.e[0][c], 6); bits(b.e[1][c], 6); } bits(a.p, 1); bits(b.p, 1); for (int i = 0; i < 16; ++i) bits(WAYS[way] >> i & 1 ? b.idx[i] : a.idx[i], i == 0 || i == SECOND[way] ? 2 : 3); return under;
}
inline void bc7_color(const float px[16][3], uint8_t* out) {
    static const int W[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
    float mean[3] = {}, cov[6] = {}; for (int i = 0; i < 16; ++i) for (int c = 0; c < 3; ++c) mean[c] += px[i][c] / 16;
    for (int i = 0; i < 16; ++i) { const float r = px[i][0] - mean[0], g = px[i][1] - mean[1], b = px[i][2] - mean[2]; cov[0] += r * r; cov[1] += r * g; cov[2] += r * b; cov[3] += g * g; cov[4] += g * b; cov[5] += b * b; }
    float v[3] = {cov[0] + cov[1] + cov[2], cov[1] + cov[3] + cov[4], cov[2] + cov[4] + cov[5]}; if (std::fabs(v[0]) + std::fabs(v[1]) + std::fabs(v[2]) < 1e-3f) { v[0] = cov[0]; v[1] = cov[3]; v[2] = cov[5]; }
    for (int n = 0; n < 8; ++n) { const float u[3] = {cov[0] * v[0] + cov[1] * v[1] + cov[2] * v[2], cov[1] * v[0] + cov[3] * v[1] + cov[4] * v[2], cov[2] * v[0] + cov[4] * v[1] + cov[5] * v[2]}; const float l = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]); if (l < 1e-6f) break; for (int c = 0; c < 3; ++c) v[c] = u[c] / l; }
    float lo = 1e9f, hi = -1e9f; for (int i = 0; i < 16; ++i) { const float t = (px[i][0] - mean[0]) * v[0] + (px[i][1] - mean[1]) * v[1] + (px[i][2] - mean[2]) * v[2]; lo = std::min(lo, t); hi = std::max(hi, t); }
    float a[3], b[3]; for (int c = 0; c < 3; ++c) { a[c] = mean[c] + v[c] * lo; b[c] = mean[c] + v[c] * hi; }
    int best[2][3] = {}, steps[16] = {}; float least = 1e30f;
    for (int turn = 0; turn < 2; ++turn) {
        int e[2][3], idx[16]; float p[3], d[3], len = 0, wrong = 0; for (int c = 0; c < 3; ++c) { e[0][c] = std::clamp((int)std::lround((a[c] - 1) / 2), 0, 127); e[1][c] = std::clamp((int)std::lround((b[c] - 1) / 2), 0, 127); p[c] = e[0][c] * 2 + 1.f; d[c] = e[1][c] * 2 + 1.f - p[c]; len += d[c] * d[c]; }
        for (int i = 0; i < 16; ++i) { const float t = len > 0 ? std::clamp(((px[i][0] - p[0]) * d[0] + (px[i][1] - p[1]) * d[1] + (px[i][2] - p[2]) * d[2]) / len, 0.f, 1.f) * 64 : 0; int k = std::clamp((int)std::lround(t * 15 / 64), 0, 15); for (int j : {k - 1, k + 1}) if (j >= 0 && j < 16 && std::fabs(W[j] - t) < std::fabs(W[k] - t)) k = j; idx[i] = k; for (int c = 0; c < 3; ++c) { const float o = p[c] + d[c] * W[k] / 64 - px[i][c]; wrong += o * o; } }
        if (wrong < least) { least = wrong; memcpy(best, e, sizeof best); memcpy(steps, idx, sizeof steps); } if (turn || wrong < 8) break;
        float aa = 0, ab = 0, bb = 0, x[3] = {}, y[3] = {}; for (int i = 0; i < 16; ++i) { const float w = W[idx[i]] / 64.f, u = 1 - w; aa += u * u; ab += u * w; bb += w * w; for (int c = 0; c < 3; ++c) { x[c] += u * px[i][c]; y[c] += w * px[i][c]; } }
        const float det = aa * bb - ab * ab; if (std::fabs(det) < 1e-4f) break; for (int c = 0; c < 3; ++c) { a[c] = (x[c] * bb - y[c] * ab) / det; b[c] = (y[c] * aa - x[c] * ab) / det; }
    }
    if (least > 400 && bc7_split(px, least, out) < 1e29f) return;
    if (steps[0] >= 8) { std::swap(best[0], best[1]); for (int& i : steps) i = 15 - i; }
    memset(out, 0, 16); int at = 0; const auto bits = [&](int q, int n) { for (int i = 0; i < n; ++i, ++at) if (q >> i & 1) out[at / 8] |= 1 << at % 8; };
    bits(64, 7); for (int c = 0; c < 3; ++c) { bits(best[0][c], 7); bits(best[1][c], 7); } bits(127, 7); bits(127, 7); bits(1, 1); bits(1, 1); for (int i = 0; i < 16; ++i) bits(steps[i], i ? 4 : 3);
}
// ---- soft edges ----
// Red in the mask goes from the paint (0) to a plain color (half) to our picture (full), and that plain color is one of the
// game's own, by name: "red" where nobody chose one. The plugin puts the car's own paint there. So the lower half is paint
// either way, and a see-through place is a mix of that and the picture: the upper half does all of it.
struct Named { uint32_t name; int r, g, b; };
constexpr Named NAMED[] = {  // the colors are what the names say, by eye
    {0x53A79C05, 12, 12, 13},  // pure black
    {0x26400A11, 30, 32, 36},  // graphite black
    {0xDE85C472, 56, 60, 66},  // anthracite grey
    {0x5FB8192B, 78, 81, 85},  // lead grey
    {0x9FA9F55E, 100, 105, 113},  // steel grey
    {0x8DBEA85E, 140, 142, 143},  // ash grey
    {0xDD3CA4E9, 170, 173, 176},  // cloud grey
    {0xD25F5DF8, 232, 230, 222},  // off white
    {0xA97AE068, 250, 250, 250},  // pure white
    {0x38139F69, 245, 232, 200},  // cream
    {0x12B0DDE8, 205, 190, 160},  // champagne
    {0x5AB8FE21, 214, 186, 145},  // honey beige
    {0xD0593798, 160, 138, 108},  // dark beige
    {0x9872324C, 200, 12, 22},  // red
    {0x3E4BA3A9, 226, 20, 30},  // bright red
    {0x7A608587, 118, 10, 16},  // dark red
    {0x2EAC1BCA, 78, 14, 26},  // wine red
    {0xC6674D1D, 98, 22, 34},  // maroon
    {0x8DD3E414, 240, 100, 20},  // orange
    {0x2C6F2288, 252, 130, 28},  // bright orange
    {0x8876F29C, 246, 118, 50},  // sunrise orange
    {0xA93EC7BD, 255, 208, 28},  // race yellow
    {0x23572607, 255, 232, 60},  // canary yellow
    {0xF4596ED4, 238, 178, 40},  // honey yellow
    {0xC1FF96AE, 200, 150, 40},  // mustard yellow
    {0x55CEA188, 10, 140, 50},  // green
    {0xB7D6EE91, 14, 62, 34},  // dark green
    {0x65DD5450, 0, 112, 74},  // emerald green
    {0xEC99C1AA, 132, 204, 42},  // lime green
    {0x6D1C4F3B, 90, 98, 50},  // olive green
    {0x1612B48F, 146, 162, 130},  // sage green
    {0x2B86C88A, 58, 146, 124},  // sea green
    {0xAB684335, 40, 190, 188},  // turquoise
    {0x8B5AA88D, 140, 222, 216},  // light turquoise
    {0x8A5573EA, 22, 62, 190},  // blue
    {0x8152667D, 26, 106, 232},  // bright blue
    {0x11540173, 20, 86, 250},  // electric blue
    {0x22E39407, 146, 196, 236},  // baby blue
    {0x7ABA35CC, 40, 140, 220},  // azure blue
    {0x7F02B5FF, 12, 22, 74},  // dark blue
    {0xC3522E93, 66, 92, 132},  // denim blue
    {0xE03493B9, 24, 36, 62},  // space blue
    {0x6909190D, 62, 42, 146},  // indigo
    {0x4EC91249, 124, 42, 204},  // pure violet
    {0x4490F969, 34, 18, 50},  // black purple
    {0x43F47D42, 112, 42, 146},  // purple met
    {0x48FD1864, 242, 32, 152},  // hot pink
    {0x73604A54, 246, 184, 208},  // baby pink
    {0x90D3813D, 242, 144, 132},  // salmon pink
    {0x456EBF8C, 82, 50, 30},  // brown
    {0xFAF1265A, 112, 72, 46},  // medium brown
    {0x66B9B4E9, 152, 106, 66},  // light brown
    {0x4ABC13EA, 50, 30, 22},  // choco brown
    {0x4D12DEE9, 190, 150, 62},  // gold
};
struct Lab { float l, a, b; };
inline Lab lab(float r, float g, float b) { const auto f = [](float v) { v = std::clamp(v / 255, 0.f, 1.f); return v * v; }; r = f(r); g = f(g); b = f(b); const float x = std::cbrt(.41f * r + .54f * g + .05f * b), y = std::cbrt(.21f * r + .68f * g + .11f * b), z = std::cbrt(.09f * r + .28f * g + .63f * b); return {.21f * x + .79f * y, 1.98f * x - 2.43f * y + .45f * z, .03f * x + .78f * y - .81f * z}; }
inline float away_from(const Lab& p, const Lab& q) { const float l = p.l - q.l, a = p.a - q.a, b = p.b - q.b; return l * l + 1.6f * (a * a + b * b); }
inline uint32_t nearest_paint(int r, int g, int b) { const Lab c = lab((float)r, (float)g, (float)b); uint32_t o = 0; float m = 1e9f; for (auto& n : NAMED) if (const float d = away_from(c, lab((float)n.r, (float)n.g, (float)n.b)); d < m) { m = d; o = n.name; } return o; }  // for when the car's own can't be read
inline float amount_of(float a) { a /= 255; constexpr float low = .05f; return (a < low ? a / low * (.5f + .5f * low) : .5f + .5f * a) * 255; }
// ---- 4 x 4 dots of the mask to 16 bytes (BC7, kind 6): red is how much it covers, green and blue nothing, the rest full ----
inline void bc7_mask(const float r[16], uint8_t* out) {
    float lo = 255, hi = 0; for (int i = 0; i < 16; ++i) { lo = std::min(lo, r[i]); hi = std::max(hi, r[i]); }
    // the last bit is shared by all four, and it is on, because the fourth is 255
    int e[2] = {std::clamp((int)std::lround((lo - 1) / 2), 0, 127), std::clamp((int)std::lround((hi - 1) / 2), 0, 127)}; static const int W[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64}; int idx[16]; const float a = e[0] * 2 + 1.f, b = e[1] * 2 + 1.f;
    for (int i = 0; i < 16; ++i) { const float t = b > a ? std::clamp((r[i] - a) / (b - a), 0.f, 1.f) * 64 : 0; int k = std::clamp((int)std::lround(t * 15 / 64), 0, 15); for (int j : {k - 1, k + 1}) if (j >= 0 && j < 16 && std::fabs(W[j] - t) < std::fabs(W[k] - t)) k = j; idx[i] = k; }
    if (idx[0] >= 8) { std::swap(e[0], e[1]); for (int& i : idx) i = 15 - i; }
    memset(out, 0, 16); int at = 0; const auto bits = [&](int v, int n) { for (int i = 0; i < n; ++i, ++at) if (v >> i & 1) out[at / 8] |= 1 << at % 8; };
    bits(64, 7); bits(e[0], 7); bits(e[1], 7); bits(0, 28); bits(127, 7); bits(127, 7); bits(1, 1); bits(1, 1); for (int i = 0; i < 16; ++i) bits(idx[i], i ? 4 : 3);
}
// ---- the order in memory ----
inline Bytes tiled(const std::vector<Bytes>& levels, int element, std::vector<uint32_t>& pieces) {  // element: bytes for each 4 x 4 dots
    static const int P8[16] = {0, 0, 0, 1, -1, 2, 3, -2, -3, 4, -4, 5, -5, 6, -6, 7}, P16[16] = {0, 0, 0, 0, 1, -1, 2, -2, -3, 3, -4, 4, -5, 5, -6, 6}; const int* pat = element == 8 ? P8 : P16;
    constexpr int TILE = 65536; const int tw = element == 8 ? 128 : 64, th = 64, n = (int)levels.size(), all = N / 4; const auto part = [&](int v, bool x) { int o = 0; for (int b = 0; b < 16; ++b) { const int s = pat[b]; if (x ? s > 0 : s < 0) o |= (v >> (std::abs(s) - 1) & 1) << b; } return o; };
    const auto size = [&](int i) { return std::max(1, (all + (1 << i) - 1) >> i); }; int tail = n; for (int i = 0; i < n; ++i) if (size(i) <= tw / 2 && size(i) <= th && n - i <= 12) { tail = i; break; }
    std::vector<size_t> offset(n); size_t end = tail < n ? TILE : 0; pieces.clear(); if (end) pieces.push_back(TILE); const auto across = [&](int i) { return (size(i) + tw - 1) / tw; };
    for (int i = tail - 1; i >= 0; --i) { offset[i] = end; size_t region = (size_t)across(i) * ((size(i) + th - 1) / th) * TILE; end += region; while (region) { const size_t t = std::min<size_t>(region, 1 << 20); pieces.push_back((uint32_t)t); region -= t; } }
    Bytes o(end);
    for (int i = 0; i < n; ++i) {
        int sx = 0, sy = 0; if (i >= tail) { const int entry = 11 - (i - tail), place = entry > 6 ? 16 << entry : entry << 8; for (int b = 0; b < 6; ++b) { sx |= (place >> (9 + 2 * b) & 1) << b; sy |= (place >> (8 + 2 * b) & 1) << b; } sx *= element == 8 ? 8 : 4; sy *= 4; }
        const int s = size(i); std::vector<int> px(s), py(s); for (int k = 0; k < s; ++k) { px[k] = part(k + sx, true); py[k] = part(k + sy, false); }
        for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) memcpy(&o[(i >= tail ? 0 : offset[i] + (size_t)(y / th * across(i) + x / tw) * TILE) + (px[x] | py[y])], &levels[i][((size_t)y * s + x) * element], element);
    }
    return o;
}
inline bool write(const std::filesystem::path& to, uint64_t key, const uint8_t record[16], const Bytes& data, const std::vector<uint32_t>& pieces) {
    Bytes h(512); const auto put = [&](size_t at, const void* p, size_t n) { memcpy(&h[at], p, n); }; const uint32_t v[3] = {2, 2, 65536}, size = (uint32_t)data.size(), count = (uint32_t)pieces.size(); const uint16_t len = (uint16_t)strlen(POOL);
    put(0, "DGTX", 4); put(4, v, 12); put(16, &key, 8); put(24, record, 16); uint32_t a; memcpy(&a, &h[32], 4); a &= ~0x1FFFFFu; put(32, &a, 4); put(40, &size, 4); put(44, &count, 4); put(48, pieces.data(), count * 4); put(176, &len, 2); put(178, POOL, len);
    const auto half = std::filesystem::path(to).concat(L".tmp"); { std::ofstream f(half, std::ios::binary); f.write((const char*)h.data(), 512); f.write((const char*)data.data(), (std::streamsize)data.size()); if (!f) return false; }
    std::error_code e; std::filesystem::rename(half, to, e); return !e;
}
// Two numbers in it say how the 11 sizes are loaded: how many come at once and stay (from bit 28), and how many of the largest only
// come close up (from bit 32). The game's own have 8 and 3, and then a car across the street wears a 1024 picture. Here 10 stay (up to 2048) and
// the largest comes close up. NOT all 11: the game reads 5636096 bytes of what stays and no more, and the largest is then empty (0.21.3).
constexpr uint8_t COLOR_RECORD[16] = {0xFF, 0xCF, 0xFF, 0xA3, 0x19, 0x03, 0x20, 0, 0x7F, 0x28, 0x06}, MASK_RECORD[16] = {0xFF, 0xCF, 0xFF, 0xA3, 0x11, 0x03, 0x20, 0, 0x95, 0x25, 0x0A};  // how the game describes such a picture
// Both pictures of a paint job.
inline void make(const car3d::Baked& b, Bytes& color, std::vector<uint32_t>& color_pieces, Bytes& mask, std::vector<uint32_t>& mask_pieces) {
    std::vector<float> c(b.color.size()), w(b.has.size()), s(b.solid.size()); for (size_t i = 0; i < w.size(); ++i) { w[i] = b.has[i] & 2 ? 1.f : 0; s[i] = b.solid[i] * 255; for (int k = 0; k < 3; ++k) c[i * 3 + k] = b.color[i * 3 + k] * 255 * w[i]; }  // colors times how much there is of them
    std::vector<Bytes> lc, lm; int n = N;
    for (int i = 0; i < MIPS; ++i) {
        const int q = std::max(1, n / 4); Bytes oc((size_t)q * q * 16), om((size_t)q * q * 16);
        car3d::each(q, [&](int y) { for (int x = 0; x < q; ++x) { float p[16][3], r[16], mean[3] = {}, all = 0; int none = 0; for (int k = 0; k < 16; ++k) { const size_t at = (size_t)std::min(y * 4 + k / 4, n - 1) * n + std::min(x * 4 + k % 4, n - 1); r[k] = amount_of(s[at]); all += w[at]; for (int j = 0; j < 3; ++j) { mean[j] += c[at * 3 + j]; p[k][j] = w[at] > 1e-4f ? c[at * 3 + j] / w[at] : -1; } none += w[at] <= 1e-4f; }
            if (none) for (int k = 0; k < 16; ++k) if (p[k][0] < 0) for (int j = 0; j < 3; ++j) p[k][j] = all > 0 ? mean[j] / all : 0; bc7_color(p, &oc[((size_t)y * q + x) * 16]); bc7_mask(r, &om[((size_t)y * q + x) * 16]); } });
        lc.push_back(std::move(oc)); lm.push_back(std::move(om)); if (n == 1) break; const int h = n / 2; std::vector<float> c2((size_t)h * h * 3), w2((size_t)h * h), s2((size_t)h * h);
        car3d::each(h, [&](int y) { for (int x = 0; x < h; ++x) { const size_t to = (size_t)y * h + x; for (int k = 0; k < 4; ++k) { const size_t at = (size_t)(y * 2 + k / 2) * n + x * 2 + k % 2; w2[to] += w[at] / 4; s2[to] += s[at] / 4; for (int j = 0; j < 3; ++j) c2[to * 3 + j] += c[at * 3 + j] / 4; } } }); c.swap(c2); w.swap(w2); s.swap(s2); n = h;
    }
    color = tiled(lc, 16, color_pieces); mask = tiled(lm, 16, mask_pieces);
}
}  // namespace paintfile
