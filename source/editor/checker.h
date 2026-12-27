// Many "transparent" pictures on the web have the gray checkerboard painted in. This finds it and makes it see-through.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Changes the transparency of px (w x h, 4 bytes each). Returns false, with nothing changed, when there is no checkerboard.
static bool clear_checkerboard(uint8_t* px, int w, int h) {
    using std::vector;
    if (w < 32 || h < 32) return false;
    const size_t N = (size_t)w * h;
    size_t clear = 0;
    for (size_t i = 0; i < N; ++i) clear += px[i * 4 + 3] < 250;
    if (clear * 200 > N) return false;  // it has real transparency
    const auto gray = [&](size_t i) { return (px[i * 4] + px[i * 4 + 1] + px[i * 4 + 2]) / 3; };
    const auto neutral = [&](size_t i) {
        const int r = px[i * 4], g = px[i * 4 + 1], b = px[i * 4 + 2];
        return std::max({r, g, b}) - std::min({r, g, b}) <= 16;
    };
    // the pixels along the edge: two shades of gray, about as much of each
    vector<size_t> edge;
    vector<vector<size_t>> lines(4);
    for (int x = 2; x < w - 2; ++x) { lines[0].push_back((size_t)2 * w + x); lines[1].push_back((size_t)(h - 3) * w + x); }
    for (int y = 2; y < h - 2; ++y) { lines[2].push_back((size_t)y * w + 2); lines[3].push_back((size_t)y * w + w - 3); }
    for (auto& l : lines) edge.insert(edge.end(), l.begin(), l.end());
    int hist[256] = {}, all = 0;
    for (size_t i : edge) if (neutral(i)) { ++hist[gray(i)]; ++all; }
    if (all < (int)edge.size() * 0.8) return false;
    double best = -1; int cut = 0;
    for (int t = 1, n0 = 0; t < 256; ++t) {  // the split that parts them best
        n0 += hist[t - 1];
        double s0 = 0, s1 = 0; const int n1 = all - n0;
        if (!n0 || !n1) continue;
        for (int g = 0; g < 256; ++g) (g < t ? s0 : s1) += (double)g * hist[g];
        const double v = (double)n0 * n1 * std::pow(s0 / n0 - s1 / n1, 2);
        if (v > best) { best = v; cut = t; }
    }
    if (best < 0) return false;
    const auto middle = [&](int a, int b) {  // the median
        int n = 0, k = 0;
        for (int g = a; g < b; ++g) n += hist[g];
        for (int g = a; g < b; ++g) if ((k += hist[g]) * 2 >= n) return g;
        return a;
    };
    const int A = middle(0, cut), B = middle(cut, 256), D = B - A;
    if (D < 8 || D > 110) return false;
    const int tol = std::clamp((int)(D * 0.35), 3, 14);
    int na = 0, nb = 0;
    for (int g = 0; g < 256; ++g) { if (std::abs(g - A) <= tol) na += hist[g]; else if (std::abs(g - B) <= tol) nb += hist[g]; }
    if (na + nb < (int)edge.size() * 0.7 || std::min(na, nb) < (na + nb) * 0.3) return false;
    // they must take turns, along the top or bottom and along a side
    int cell = 0;
    const auto turns = [&](const vector<size_t>& l) {
        vector<int> runs;
        int last = -1, from = 0;
        for (int k = 0; k < (int)l.size(); ++k) {
            const int g = gray(l[k]), s = std::abs(g - A) <= tol ? 0 : std::abs(g - B) <= tol ? 1 : -1;
            if (s < 0 || !neutral(l[k])) continue;
            if (last >= 0 && s != last) { runs.push_back(k - from); from = k; }
            last = s;
        }
        if (runs.size() < 7) return false;
        runs.erase(runs.begin());  // the first one is cut off
        vector<int> sorted = runs;
        std::sort(sorted.begin(), sorted.end());
        const int m = sorted[sorted.size() / 2];  // all about as long
        int same = 0;
        for (int r : runs) same += std::abs(r - m) <= std::max(1.5, m * 0.25);
        cell = std::max(cell, m);
        return m >= 3 && same >= (int)runs.size() * 0.7;
    };
    if (!(turns(lines[0]) || turns(lines[1])) || !(turns(lines[2]) || turns(lines[3]))) return false;

    // everything of those shades that hangs together, from the edge inward
    vector<uint8_t> like(N), gone(N);
    for (size_t i = 0; i < N; ++i) { const int g = gray(i); like[i] = neutral(i) && g >= A - tol && g <= B + tol; }
    vector<size_t> todo;
    const auto spread = [&](vector<size_t>& part) {
        for (size_t k = 0; k < part.size(); ++k) {
            const size_t i = part[k]; const int x = (int)(i % w), y = (int)(i / w);
            const auto go = [&](size_t j) { if (like[j] && !gone[j]) { gone[j] = 1; part.push_back(j); } };
            if (x) go(i - 1);
            if (x < w - 1) go(i + 1);
            if (y) go(i - w);
            if (y < h - 1) go(i + w);
        }
    };
    for (int x = 0; x < w; ++x) for (int y : {0, h - 1}) { const size_t i = (size_t)y * w + x; if (like[i] && !gone[i]) { gone[i] = 1; todo.push_back(i); } }
    for (int y = 0; y < h; ++y) for (int x : {0, w - 1}) { const size_t i = (size_t)y * w + x; if (like[i] && !gone[i]) { gone[i] = 1; todo.push_back(i); } }
    spread(todo);
    if (todo.size() < N / 20) return false;
    // closed-in places, such as the inside of an O, when both shades show in them
    vector<uint8_t> keep(N);
    for (size_t s = 0; s < N; ++s) if (like[s] && !gone[s] && !keep[s]) {
        vector<size_t> part{s};
        gone[s] = 1;
        spread(part);
        size_t a = 0, b = 0;
        for (size_t i : part) { const int g = gray(i); a += std::abs(g - A) <= tol; b += std::abs(g - B) <= tol; }
        const bool hole = part.size() >= 24 && a * 10 >= part.size() * 9 && part.size() <= (size_t)cell * cell;  // a small one can sit inside one gray square
        if (!hole && (std::min(a, b) * 6 < part.size() || part.size() < 24)) for (size_t i : part) { keep[i] = 1; like[i] = 0; gone[i] = 0; }
    }
    // specks: a few pixels off by a bit, left over in the board by JPEG
    vector<uint8_t> seen(N);
    for (size_t s = 0; s < N; ++s) if (!gone[s] && !seen[s]) {
        vector<size_t> part{s};
        seen[s] = 1;
        bool faint = true;
        for (size_t k = 0; k < part.size(); ++k) {
            const int x = (int)(part[k] % w), y = (int)(part[k] / w), g = gray(part[k]);
            faint = faint && g >= A - tol - 12 && g <= B + tol + 12;
            for (int yy = std::max(0, y - 1); yy <= std::min(h - 1, y + 1); ++yy) for (int xx = std::max(0, x - 1); xx <= std::min(w - 1, x + 1); ++xx) {
                const size_t j = (size_t)yy * w + xx;
                if (!gone[j] && !seen[j]) { seen[j] = 1; part.push_back(j); }
            }
        }
        if (part.size() < 6 || (faint && part.size() < 40)) for (size_t i : part) gone[i] = 1;
    }
    // Soft edge. A pixel next to the cleared part is a mix of the board and the picture: how much of each comes from
    // the board's shade and the picture's own color a little further in.
    vector<uint8_t> rim(N);
    for (int ring = 1; ring <= 2; ++ring) for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const size_t i = (size_t)y * w + x;
        if (gone[i] || rim[i]) continue;
        for (int dy = -1; dy <= 1 && !rim[i]; ++dy) for (int dx = -1; dx <= 1; ++dx) {
            const int xx = x + dx, yy = y + dy;
            if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
            const size_t j = (size_t)yy * w + xx;
            if (ring == 1 ? gone[j] != 0 : rim[j] == 1) { rim[i] = (uint8_t)ring; break; }
        }
    }
    const vector<uint8_t> old(px, px + N * 4);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const size_t i = (size_t)y * w + x;
        if (gone[i]) { px[i * 4 + 3] = 0; continue; }
        if (!rim[i]) continue;
        double in[3] = {}, out[3] = {}, ni = 0, no = 0;
        for (int dy = -4; dy <= 4; ++dy) for (int dx = -4; dx <= 4; ++dx) {
            const int xx = x + dx, yy = y + dy;
            if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
            const size_t j = (size_t)yy * w + xx;
            const double f = 1.0 / (dx * dx + dy * dy + 1);
            if (gone[j]) { for (int c = 0; c < 3; ++c) out[c] += old[j * 4 + c] * f; no += f; }
            else if (!rim[j]) { for (int c = 0; c < 3; ++c) in[c] += old[j * 4 + c] * f; ni += f; }
        }
        if (!ni || !no) continue;  // a line too thin to say
        double up = 0, down = 0;
        for (int c = 0; c < 3; ++c) { in[c] /= ni; out[c] /= no; up += (old[i * 4 + c] - out[c]) * (in[c] - out[c]); down += (in[c] - out[c]) * (in[c] - out[c]); }
        if (down < 300) continue;
        const double a = std::clamp(up / down, 0.0, 1.0);
        if (a > 0.97) continue;
        px[i * 4 + 3] = (uint8_t)std::lround(a * 255);
        for (int c = 0; c < 3; ++c) px[i * 4 + c] = (uint8_t)std::lround(in[c]);
    }
    return true;
}
