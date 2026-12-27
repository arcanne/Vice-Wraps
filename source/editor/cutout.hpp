// A picture being cut into a sticker: background removal, brushes, undo and the vinyl border. No window code here.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "checker.h"

struct Rgb { int r = 0, g = 0, b = 0; bool operator==(const Rgb&) const = default; };
inline int apart(const uint8_t* p, Rgb c) { return std::max({std::abs(p[0] - c.r), std::abs(p[1] - c.g), std::abs(p[2] - c.b)}); }

class Cutout {
    struct Step { int x, y, w, h; std::vector<uint8_t> before, after; };
    std::vector<Step> done, undone;
    std::vector<uint8_t> held;  // the picture as it was before the change being made

    void copy(std::vector<uint8_t>& out, const std::vector<uint8_t>& from, int x, int y, int cw, int ch) const {
        out.resize((size_t)cw * ch * 4);
        for (int j = 0; j < ch; ++j) memcpy(&out[(size_t)j * cw * 4], &from[((size_t)(y + j) * w + x) * 4], (size_t)cw * 4);
    }
    void paste(const std::vector<uint8_t>& from, const Step& s) {
        for (int j = 0; j < s.h; ++j) memcpy(&px[((size_t)(s.y + j) * w + s.x) * 4], &from[(size_t)j * s.w * 4], (size_t)s.w * 4);
    }
    // Pixels at the edge are a mix of the background and the sticker: works out how much of each, and takes the background out.
    void soften(const std::vector<uint8_t>& gone, Rgb bg) {
        const int R = 3;
        std::vector<uint8_t> away(gone.size(), 255);  // steps from what was removed
        std::vector<int> ring, next;
        for (int i = 0; i < (int)gone.size(); ++i) if (gone[i]) away[i] = 0;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            if (away[i] != 255) continue;
            for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a)
                if (x + a >= 0 && x + a < w && y + b >= 0 && y + b < h && gone[i + b * w + a]) { away[i] = 1; }
            if (away[i] == 1) ring.push_back(i);
        }
        std::vector<int> close_by = ring;
        for (int d = 2; d <= R + 1; ++d) {
            next.clear();
            for (int i : ring) {
                const int x = i % w, y = i / w;
                for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a)
                    if (x + a >= 0 && x + a < w && y + b >= 0 && y + b < h && away[i + b * w + a] == 255) { away[i + b * w + a] = (uint8_t)d; next.push_back(i + b * w + a); }
            }
            if (d <= R) close_by.insert(close_by.end(), next.begin(), next.end());
            ring.swap(next);
        }
        struct New { int i; uint8_t c[4]; };
        std::vector<New> fresh;
        for (int i : close_by) {
            const int x = i % w, y = i / w;
            const uint8_t* p = &from[(size_t)i * 4];
            // the sticker's own color here: the closest place that is well inside it, or in thin lines the least like the background
            int best = -1, inside = 1 << 30, other = -1, most = 0;
            for (int b = -R - 1; b <= R + 1; ++b) for (int a = -R - 1; a <= R + 1; ++a) {
                if (x + a < 0 || x + a >= w || y + b < 0 || y + b >= h) continue;
                const int k = i + b * w + a;
                if (away[k] == 0 || px[(size_t)k * 4 + 3] == 0) continue;
                const int away_from = apart(&from[(size_t)k * 4], bg);
                if (away[k] > R && a * a + b * b < inside) { inside = a * a + b * b; best = k; }
                if (away_from > most) { most = away_from; other = k; }
            }
            if (best < 0 || apart(&from[(size_t)best * 4], bg) < 40) best = other;
            if (best < 0) continue;
            const uint8_t* f = &from[(size_t)best * 4];
            const double v[3] = {double(f[0] - bg.r), double(f[1] - bg.g), double(f[2] - bg.b)}, q[3] = {double(p[0] - bg.r), double(p[1] - bg.g), double(p[2] - bg.b)};
            const double l = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
            if (l < 30 * 30) continue;
            const double t = std::clamp((v[0] * q[0] + v[1] * q[1] + v[2] * q[2]) / l, 0., 1.);
            // only a mix if it lies between the two: another color of the sticker stays as it is
            double off = 0;
            for (int k = 0; k < 3; ++k) off = std::max(off, std::fabs(q[k] - t * v[k]));
            if (t > 0.93 || off > (away[i] == 1 ? 80 : 38)) continue;
            New n{i, {}};
            const int c0[3] = {bg.r, bg.g, bg.b};
            for (int k = 0; k < 3; ++k) n.c[k] = t < 0.04 ? f[k] : (uint8_t)std::clamp(std::lround(c0[k] + q[k] / t), 0l, 255l);
            n.c[3] = (uint8_t)std::min<int>(px[(size_t)i * 4 + 3], (int)std::lround(t * from[(size_t)i * 4 + 3]));
            fresh.push_back(n);
        }
        for (auto& n : fresh) memcpy(&px[(size_t)n.i * 4], n.c, 4);
    }
    void drop_specks(const std::vector<uint8_t>& gone) {  // leftovers of a few pixels
        std::vector<uint8_t> seen(gone.size(), 0);
        std::vector<int> stack, piece;
        for (int s = 0; s < (int)gone.size(); ++s) {
            if (seen[s] || px[(size_t)s * 4 + 3] < 8) continue;
            piece.clear(); stack.assign(1, s); seen[s] = 1;
            while (!stack.empty()) {
                const int i = stack.back(), x = i % w, y = i / w; stack.pop_back(); piece.push_back(i);
                for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) {
                    if (x + a < 0 || x + a >= w || y + b < 0 || y + b >= h) continue;
                    const int k = i + b * w + a;
                    if (!seen[k] && px[(size_t)k * 4 + 3] >= 8) { seen[k] = 1; stack.push_back(k); }
                }
            }
            if (piece.size() <= 20) for (int i : piece) px[(size_t)i * 4 + 3] = 0;
        }
    }
    size_t flood(std::vector<int> stack, Rgb bg, int tol, bool everywhere) {
        std::vector<uint8_t> gone((size_t)w * h, 0);
        size_t n = 0;
        if (everywhere) {
            for (int i = 0; i < w * h; ++i) if (apart(&from[(size_t)i * 4], bg) <= tol) gone[i] = 1;
        } else {
            std::vector<int> start; start.swap(stack);
            for (int i : start) if (!gone[i] && apart(&from[(size_t)i * 4], bg) <= tol) { gone[i] = 1; stack.push_back(i); }
            while (!stack.empty()) {
                const int i = stack.back(), x = i % w, y = i / w; stack.pop_back();
                const int to[4] = {x > 0 ? i - 1 : -1, x + 1 < w ? i + 1 : -1, y > 0 ? i - w : -1, y + 1 < h ? i + w : -1};
                for (int k : to) if (k >= 0 && !gone[k] && apart(&from[(size_t)k * 4], bg) <= tol) { gone[k] = 1; stack.push_back(k); }
            }
        }
        for (int i = 0; i < w * h; ++i) if (gone[i]) { n += px[(size_t)i * 4 + 3] != 0; px[(size_t)i * 4 + 3] = 0; }
        if (n) { soften(gone, bg); drop_specks(gone); }
        return n;
    }

public:
    int w = 0, h = 0;
    std::vector<uint8_t> from, px;  // as it was opened, and as it is now
    bool had_checker = false, was_clear = false, plain = false;
    Rgb back;

    bool empty() const { return w == 0; }
    static constexpr int MOST = 2048;  // the game's stickers are not larger than this

    // A picture that is drawn here: nothing to look for in it.
    void set(std::vector<uint8_t> p, int pw, int ph) { w = pw; h = ph; done.clear(); undone.clear(); held.clear(); dist.clear(); from = p; px.swap(p); had_checker = plain = false; was_clear = true; }
    void drop_redo() { undone.clear(); }
    void open(std::vector<uint8_t> p, int pw, int ph) {
        if (std::max(pw, ph) > MOST) {  // smaller: every new pixel is the average of the ones it covers
            const double s = (double)std::max(pw, ph) / MOST;
            const int nw = std::max(1, (int)std::lround(pw / s)), nh = std::max(1, (int)std::lround(ph / s));
            std::vector<uint8_t> q((size_t)nw * nh * 4);
            for (int y = 0; y < nh; ++y) for (int x = 0; x < nw; ++x) {
                const int x0 = (int)((int64_t)x * pw / nw), x1 = std::max(x0 + 1, (int)((int64_t)(x + 1) * pw / nw)), y0 = (int)((int64_t)y * ph / nh), y1 = std::max(y0 + 1, (int)((int64_t)(y + 1) * ph / nh));
                int64_t c[3] = {}, a = 0, n = 0;
                for (int j = y0; j < y1; ++j) for (int i = x0; i < x1; ++i) { const uint8_t* v = &p[((size_t)j * pw + i) * 4]; for (int k = 0; k < 3; ++k) c[k] += v[k] * v[3]; a += v[3]; ++n; }
                uint8_t* o = &q[((size_t)y * nw + x) * 4];
                for (int k = 0; k < 3; ++k) o[k] = a ? (uint8_t)((c[k] + a / 2) / a) : 0;
                o[3] = (uint8_t)((a + n / 2) / n);
            }
            p.swap(q); pw = nw; ph = nh;
        }
        w = pw; h = ph; done.clear(); undone.clear(); held.clear();
        size_t clear = 0;
        for (size_t i = 3; i < p.size(); i += 4) clear += p[i] < 128;
        was_clear = clear * 200 > p.size() / 4;
        from = p; px.swap(p);
        had_checker = !was_clear && clear_checkerboard(px.data(), w, h);
        find_back();
    }
    // Is the background one color? Goes by the pixels along the border.
    void find_back() {
        plain = false;
        if (was_clear || had_checker) return;
        std::vector<int> e = border();
        std::vector<int> count(4096, 0);
        for (int i : e) { const uint8_t* p = &from[(size_t)i * 4]; ++count[(p[0] >> 4) << 8 | (p[1] >> 4) << 4 | p[2] >> 4]; }
        const int c = (int)(std::max_element(count.begin(), count.end()) - count.begin());
        Rgb m{(c >> 8) * 16 + 8, (c >> 4 & 15) * 16 + 8, (c & 15) * 16 + 8};
        for (int round = 0; round < 3; ++round) {
            int64_t s[3] = {}, n = 0;
            for (int i : e) { const uint8_t* p = &from[(size_t)i * 4]; if (apart(p, m) <= 20) { for (int k = 0; k < 3; ++k) s[k] += p[k]; ++n; } }
            if (n) m = {(int)(s[0] / n), (int)(s[1] / n), (int)(s[2] / n)};
        }
        size_t same = 0;
        for (int i : e) same += apart(&from[(size_t)i * 4], m) <= 24;
        plain = same * 100 >= e.size() * 55;
        back = m;
    }
    std::vector<int> border() const {
        std::vector<int> e;
        for (int x = 0; x < w; ++x) { e.push_back(x); e.push_back((h - 1) * w + x); }
        for (int y = 1; y + 1 < h; ++y) { e.push_back(y * w); e.push_back(y * w + w - 1); }
        return e;
    }

    // ---- changes, each between begin() and end() ----
    void begin() { held = px; }
    bool end() {
        if (held.size() != px.size()) return false;
        int x0 = w, x1 = -1, y0 = h, y1 = -1;
        for (int y = 0; y < h; ++y) {
            const uint8_t *a = &held[(size_t)y * w * 4], *b = &px[(size_t)y * w * 4];
            if (!memcmp(a, b, (size_t)w * 4)) continue;
            int l = 0, r = w - 1;
            while (!memcmp(a + l * 4, b + l * 4, 4)) ++l;
            while (!memcmp(a + r * 4, b + r * 4, 4)) --r;
            x0 = std::min(x0, l); x1 = std::max(x1, r); y0 = std::min(y0, y); y1 = y;
        }
        if (x1 < 0) { held.clear(); return false; }
        Step s{x0, y0, x1 - x0 + 1, y1 - y0 + 1, {}, {}};
        copy(s.before, held, s.x, s.y, s.w, s.h); copy(s.after, px, s.x, s.y, s.w, s.h);
        done.push_back(std::move(s)); undone.clear(); held.clear();
        size_t all = 0;
        for (auto& d : done) all += d.before.size() * 2;
        while (done.size() > 1 && (all > (size_t)400 << 20 || done.size() > 60)) { all -= done[0].before.size() * 2; done.erase(done.begin()); }
        return true;
    }
    bool can_undo() const { return !done.empty(); }
    bool can_redo() const { return !undone.empty(); }
    void undo() { if (done.empty()) return; paste(done.back().before, done.back()); undone.push_back(std::move(done.back())); done.pop_back(); }
    void redo() { if (undone.empty()) return; paste(undone.back().after, undone.back()); done.push_back(std::move(undone.back())); undone.pop_back(); }

    // The background around the sticker; gaps: also what is enclosed, like the inside of an O.
    size_t remove_back(int tol, bool gaps) { return flood(border(), back, tol, gaps); }
    // What is the same color as the place that was clicked, as away_from as it is connected.
    size_t remove_at(int x, int y, int tol) {
        if (x < 0 || y < 0 || x >= w || y >= h) return 0;
        int s[3] = {}, n = 0;
        const uint8_t* m = &from[((size_t)y * w + x) * 4];
        const Rgb c0{m[0], m[1], m[2]};
        for (int j = std::max(0, y - 1); j <= std::min(h - 1, y + 1); ++j) for (int i = std::max(0, x - 1); i <= std::min(w - 1, x + 1); ++i) {
            const uint8_t* p = &from[((size_t)j * w + i) * 4];
            if (apart(p, c0) <= 24) { for (int k = 0; k < 3; ++k) s[k] += p[k]; ++n; }
        }
        return flood({y * w + x}, {s[0] / n, s[1] / n, s[2] / n}, tol, false);
    }
    void brush(double x0, double y0, double x1, double y1, double r, bool restore) {
        const double dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy;
        for (int y = std::max(0, (int)(std::min(y0, y1) - r - 1)); y <= std::min(h - 1, (int)(std::max(y0, y1) + r + 1)); ++y)
            for (int x = std::max(0, (int)(std::min(x0, x1) - r - 1)); x <= std::min(w - 1, (int)(std::max(x0, x1) + r + 1)); ++x) {
                const double a = x + .5 - x0, b = y + .5 - y0, t = l > 0 ? std::clamp((a * dx + b * dy) / l, 0., 1.) : 0;
                const double c = std::clamp(r + .5 - std::hypot(a - t * dx, b - t * dy), 0., 1.);
                if (c <= 0) continue;
                uint8_t *p = &px[((size_t)y * w + x) * 4]; const uint8_t* o = &from[((size_t)y * w + x) * 4];
                if (restore) { const uint8_t v = (uint8_t)std::lround(o[3] * c); if (v >= p[3]) { memcpy(p, o, 3); p[3] = v; } }
                else p[3] = (uint8_t)std::min<int>(p[3], (int)std::lround(255 * (1 - c)));
            }
    }

    // ---- the vinyl border ----
    int pad() const { return std::max(4, std::max(w, h) / 14); }  // the widest it can be
    std::vector<float> dist;                                       // how away_from each place is from the sticker, pad() pixels larger on all sides
    void measure() {
        const int P = pad(), W = w + 2 * P, H = h + 2 * P;
        const float away_from = 1e12f;
        dist.assign((size_t)W * H, away_from);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (px[((size_t)y * w + x) * 4 + 3] >= 128) dist[(size_t)(y + P) * W + x + P] = 0;
        std::vector<float> f, d; std::vector<int> v; std::vector<float> z;
        auto line = [&](size_t at, size_t step, int n) {  // exact distances, one line at a time (Felzenszwalb)
            f.resize(n); d.resize(n); v.resize(n); z.resize(n + 1);
            for (int i = 0; i < n; ++i) f[i] = dist[at + i * step];
            int k = -1;
            for (int q = 0; q < n; ++q) {
                if (f[q] >= away_from) continue;
                float s = -1e20f;
                while (k >= 0) { s = ((f[q] + (float)q * q) - (f[v[k]] + (float)v[k] * v[k])) / (2.f * (q - v[k])); if (s > z[k]) break; --k; }
                if (k < 0) s = -1e20f;
                v[++k] = q; z[k] = s; z[k + 1] = 1e20f;
            }
            if (k < 0) return;
            for (int q = 0, j = 0; q < n; ++q) { while (z[j + 1] < q) ++j; dist[at + q * step] = (float)(q - v[j]) * (q - v[j]) + f[v[j]]; }
        };
        for (int x = 0; x < W; ++x) line(x, W, H);
        for (int y = 0; y < H; ++y) line((size_t)y * W, 1, W);
        for (float& q : dist) q = q >= away_from ? 1e6f : std::sqrt(q);
    }
    static int cover(float d, float width) { return width <= 0 ? 0 : (int)std::lround(std::clamp(width - d + .5f, 0.f, 1.f) * 255); }

    // The finished sticker with nothing empty around it. False when there is nothing left.
    bool finish(float width, Rgb c, std::vector<uint8_t>& out, int& ow, int& oh) {
        if (width > 0) measure();
        const int P = width > 0 ? pad() : 0, W = w + 2 * P, H = h + 2 * P;
        std::vector<uint8_t> all((size_t)W * H * 4, 0);
        int x0 = W, x1 = -1, y0 = H, y1 = -1;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
            const int i = x - P, j = y - P;
            const uint8_t none[4] = {}, *p = i >= 0 && j >= 0 && i < w && j < h ? &px[((size_t)j * w + i) * 4] : none;
            const int b = P ? cover(dist[(size_t)y * W + x], width) : 0, a = p[3], t = a * 255 + b * (255 - a);  // out of 255 * 255
            uint8_t* o = &all[((size_t)y * W + x) * 4];
            const int bc[3] = {c.r, c.g, c.b};
            if (t) for (int k = 0; k < 3; ++k) o[k] = (uint8_t)((p[k] * a * 255 + bc[k] * b * (255 - a) + t / 2) / t);
            o[3] = (uint8_t)((t + 127) / 255);
            if (o[3] > 3) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
        }
        if (x1 < 0) return false;
        ow = x1 - x0 + 1; oh = y1 - y0 + 1;
        out.resize((size_t)ow * oh * 4);
        for (int y = 0; y < oh; ++y) memcpy(&out[(size_t)y * ow * 4], &all[((size_t)(y + y0) * W + x0) * 4], (size_t)ow * 4);
        return true;
    }
};
