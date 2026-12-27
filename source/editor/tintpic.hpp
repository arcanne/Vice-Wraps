// Pictures of one car for the tint menu: the car from the front and from the back with clear windows, and for every window and
// light a white shape on its own, that the menu colors in. Made on the person's own PC, out of the car's scan.
#pragma once
#include "car3d.hpp"
#include <map>
#include <string>
namespace tintpic {
using namespace car3d;
constexpr int W = 708, H = 312, SW = W / 3, SH = H / 3, M = 2, CELL = 12;
struct Pic { int w = 0, h = 0; std::vector<uint8_t> px; };
using Pics = std::map<std::string, Pic>;  // "0" the car, "0w" its windshield...; "s" in front: a third as large
inline Pic small(const Pic& p) {
    Pic o{SW, SH, std::vector<uint8_t>((size_t)SW * SH * 4)}; for (int y = 0; y < SH; ++y) for (int x = 0; x < SW; ++x) { int s[4] = {}; for (int k = 0; k < 9; ++k) { const uint8_t* q = &p.px[((size_t)(y * 3 + k / 3) * p.w + x * 3 + k % 3) * 4]; for (int i = 0; i < 3; ++i) s[i] += q[i] * q[3]; s[3] += q[3]; } uint8_t* t = &o.px[((size_t)y * SW + x) * 4]; for (int i = 0; i < 3; ++i) t[i] = s[3] ? (uint8_t)(s[i] / s[3]) : 255; t[3] = (uint8_t)(s[3] / 9); } return o;
}
inline std::vector<float> soft_edge(std::vector<float> a, int r) {  // three passes of a box: a glow
    std::vector<float> b(a.size()); for (int n = 0; n < 3; ++n) { for (int y = 0; y < H; ++y) { float s = 0; for (int x = -r; x < W; ++x) { if (x + r < W) s += a[(size_t)y * W + x + r]; if (x - r - 1 >= 0) s -= a[(size_t)y * W + x - r - 1]; if (x >= 0) b[(size_t)y * W + x] = s / (2 * r + 1); } } for (int x = 0; x < W; ++x) { float s = 0; for (int y = -r; y < H; ++y) { if (y + r < H) s += b[(size_t)(y + r) * W + x]; if (y - r - 1 >= 0) s -= b[(size_t)(y - r - 1) * W + x]; if (y >= 0) a[(size_t)y * W + x] = s / (2 * r + 1); } } } return a;
}
inline Pics make(const Car& car, std::string& map) {  // map: for each view what is where, W / CELL letters a line: w, f, r, b, l or .
    Pics o; const Mesh& m = car.m; map.clear(); const float len = m.hi.y - m.lo.y, high = m.hi.z - m.lo.z, half = (m.hi.x - m.lo.x) / 2, mx = (m.hi.x + m.lo.x) / 2;
    // where the front side windows end: the gap between them and the ones behind, or the middle of the car's glass
    float split = 0; { std::vector<float> on(200, 0); float a = 1e9f, b = -1e9f; for (size_t t = 0; t < m.T.size(); ++t) { if (m.kind[t] != GLASS || m.away[t]) continue; const F3 &A = m.P[m.T[t][0]], &B = m.P[m.T[t][1]], &C = m.P[m.T[t][2]]; const F3 n = cross(B - A, C - A); if (std::fabs(n.x) < std::fabs(n.y) || std::fabs(n.x) < std::fabs(n.z) * .9f) continue; const float z = std::max({A.z, B.z, C.z}); const F3 c = (A + B + C) * (1 / 3.f); if (z < car.skin.high.at(c.y) + .05f || std::fabs(c.x - mx) < half * .45f) continue; const float y0 = std::min({A.y, B.y, C.y}), y1 = std::max({A.y, B.y, C.y}); a = std::min(a, y0); b = std::max(b, y1); for (int i = std::max(0, (int)((y0 - m.lo.y) / len * 200)); i <= std::min(199, (int)((y1 - m.lo.y) / len * 200)); ++i) on[i] = 1; }
        if (b > a) { split = b - std::clamp((b - a) * .45f, .75f, 1.05f); if (b - a < 1.05f) split = a - 1; else { float best = 1e9f; const int lo = (int)((b - (b - a) * .72f - m.lo.y) / len * 200), hi = (int)((b - (b - a) * .28f - m.lo.y) / len * 200); for (int i = std::max(0, lo); i <= std::min(199, hi); ++i) if (!on[i]) { const float y = m.lo.y + (i + .5f) * len / 200, d = std::fabs(y - split); if (d < best) { best = d; } } if (best < 1e8f) for (int i = std::max(0, lo); i <= std::min(199, hi); ++i) if (!on[i]) { const float y = m.lo.y + (i + .5f) * len / 200; if (std::fabs(std::fabs(y - split) - best) < 1e-4f) { split = y; break; } } } } }
    for (int view = 0; view < 2; ++view) {
        Look k; for (int i = 0; i < 3; ++i) k.paint[i] = std::pow((i == 0 ? .69f : i == 1 ? .72f : .77f), 2.2f) * .92f + .004f; k.clear = true;
        Camera cam; cam.turn = view ? 215 : 150; cam.tilt = view ? 16 : 13; cam.fov = 22; cam.at = (m.lo + m.hi) * .5f; cam.far_ = len * 2;
        for (int n = 0; n < 14; ++n) { const auto l = lens(cam, W, H); float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (size_t i = 0; i < m.P.size(); i += 7) { float x, y; if (!project(l, m.P[i], x, y)) continue; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } if (x1 <= x0) return {}; const float most = std::max((x1 - x0) / (W - 10.f), (y1 - y0) / (H - 10.f)); cam.at = cam.at + l.r * (((x0 + x1) / 2 - W / 2.f) * cam.far_ / l.k) - l.u * (((y0 + y1) / 2 - H / 2.f) * cam.far_ / l.k); cam.far_ *= .3f + .7f * most; }
        Frame f; f.look(m, lens(cam, W * M, H * M), W * M, H * M); std::vector<uint32_t> px((size_t)W * H); draw(f, car, {}, k, px.data(), W, M);
        const int fw = W * M, fh = H * M; std::vector<uint8_t> is((size_t)fw * fh, 0);  // 1 windshield, 2 front sides, 3 rear sides, 4 rear, 5 maybe a light
        for (size_t c = 0; c < is.size(); ++c) { const int t = f.tri[c]; if (t < 0 || m.away[t] || m.kind[t] < GLASS || m.kind[t] > DARK) continue; const F3 P = f.spot(m, c); F3 N = f.faces(m, c); if (dot(N, f.l.eye - P) < 0) N = N * -1;
            if (m.kind[t] == GLASS && P.z > car.skin.high.at(P.y) - .04f && std::fabs(P.y - (m.lo.y + m.hi.y) / 2) < len * .46f) { is[c] = N.z > .94f && std::fabs(N.y) < .25f ? 0 : std::fabs(N.x) > std::fabs(N.y) ? (P.y > split ? 2 : 3) : N.y > 0 ? 1 : 4; continue; }
            const float end = view ? P.y - m.lo.y : m.hi.y - P.y, side = std::fabs(P.x - mx) / half, up = (P.z - m.lo.z) / high; if (end < len * .20f && side > .42f && up > .36f && up < .78f && N.z < .8f) is[c] = 5; }
        // the lights: on each side the largest dark piece in the corner of the car
        std::vector<int> id(is.size(), -1); struct Blob { int n = 0; double x = 0, up = 0; int x0 = 1 << 30, x1 = 0, y0 = 1 << 30, y1 = 0; }; std::vector<Blob> blobs; std::vector<int> go; for (size_t c = 0; c < is.size(); ++c) { if (is[c] != 5 || id[c] >= 0) continue; Blob b; const int me = (int)blobs.size(); go.assign(1, (int)c); id[c] = me; while (!go.empty()) { const int q = go.back(); go.pop_back(); const F3 P = f.spot(m, q); ++b.n; b.x += P.x - mx; b.up += P.z; const int x = q % fw, y = q / fw; b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x); b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y); for (int e = 0; e < 4; ++e) { const int X = x + (e == 0) - (e == 1), Y = y + (e == 2) - (e == 3); if (X < 0 || Y < 0 || X >= fw || Y >= fh) continue; const int to = Y * fw + X; if (is[to] == 5 && id[to] < 0) { id[to] = me; go.push_back(to); } } } blobs.push_back(b); }
        int pick[2] = {-1, -1}; for (int s = 0; s < 2; ++s) { double best = 0; for (size_t b = 0; b < blobs.size(); ++b) { const Blob& q = blobs[b]; if ((q.x > 0) != (s > 0) || q.n < 40 * M * M) continue; const double up = (q.up / q.n - m.lo.z) / high, full = (double)q.n / ((q.x1 - q.x0 + 1.) * (q.y1 - q.y0 + 1.)), v = std::sqrt((double)q.n) * (up > .44 ? 1 : .6) * (.4 + full); if (v > best) { best = v; pick[s] = (int)b; } } }
        const std::string v = std::to_string(view); Pic body{W, H, std::vector<uint8_t>((size_t)W * H * 4)}; std::vector<Pic> part(6, Pic{W, H, std::vector<uint8_t>((size_t)W * H * 4, 255)}); std::vector<float> glow((size_t)W * H); int sum[6] = {};
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { int s[6] = {}; for (int j = 0; j < M * M; ++j) { const size_t c = (size_t)(y * M + j / M) * fw + x * M + j % M; if (is[c] >= 1 && is[c] <= 4) { ++s[is[c]]; ++s[0]; } else if (is[c] == 5 && id[c] >= 0 && (id[c] == pick[0] || id[c] == pick[1])) ++s[5]; }
            const size_t i = (size_t)y * W + x; const uint32_t p = px[i]; const int a = p >> 24; uint8_t* q = &body.px[i * 4]; for (int e = 0; e < 3; ++e) { const float g = a ? std::min(255.f, (p >> (16 - 8 * e) & 255) * 255.f / a) : 0, see = (e == 0 ? 112.f : e == 1 ? 126.f : 140.f) + g * .5f, k2 = s[0] / (float)(M * M); q[e] = (uint8_t)std::clamp(g * (1 - k2) + see * k2, 0.f, 255.f); } q[3] = (uint8_t)a;
            for (int e = 0; e < 6; ++e) { part[e].px[i * 4 + 3] = (uint8_t)(s[e] * 255 / (M * M)); sum[e] += s[e]; } glow[i] = s[5] / (float)(M * M); }
        o[v] = body; const char* N = "awfrbl"; for (int e = 0; e < 6; ++e) if (sum[e] > 60) o[v + N[e]] = part[e];
        if (sum[5] > 60) { glow = soft_edge(glow, 7); Pic g{W, H, std::vector<uint8_t>((size_t)W * H * 4, 255)}; for (size_t i = 0; i < glow.size(); ++i) g.px[i * 4 + 3] = (uint8_t)std::clamp(glow[i] * 330, 0.f, 215.f); o[v + "g"] = g; }
        for (int y = 0; y < H / CELL; ++y) for (int x = 0; x < W / CELL; ++x) { int n[7] = {}; for (int j = 0; j < CELL * M; ++j) for (int i = 0; i < CELL * M; ++i) { const size_t c = (size_t)(y * CELL * M + j) * fw + x * CELL * M + i; ++n[is[c] == 5 ? (id[c] == pick[0] || id[c] == pick[1] ? 5 : 0) : is[c]]; } int best = 0; for (int e = 1; e < 6; ++e) if (n[e] > n[best] * (best ? 1 : .45)) best = e; map += best ? N[best] : '.'; }
        map += '\n';
    }
    Pics s; for (auto& [n, p] : o) s["s" + n] = small(p); o.insert(s.begin(), s.end()); return o;
}
}  // namespace tintpic
