// Pictures the way the game keeps them. Used by stickers.cpp and by the plugin; both have Image and Bytes.
// ---- BC7, mode 6: one line of 16 colors (with alpha) for each 4x4 block ----
static void bc7(const float px[16][4], uint8_t* out) {
    float mean[4] = {}, cov[4][4] = {}, v[4] = {.5f, .5f, .5f, .5f};
    for (int i = 0; i < 16; ++i) for (int c = 0; c < 4; ++c) mean[c] += px[i][c] / 16;
    for (int i = 0; i < 16; ++i) for (int a = 0; a < 4; ++a) for (int b = 0; b < 4; ++b) cov[a][b] += (px[i][a] - mean[a]) * (px[i][b] - mean[b]);
    int big = 0;
    for (int c = 1; c < 4; ++c) if (cov[c][c] > cov[big][big]) big = c;
    if (cov[big][big] > 0) for (int c = 0; c < 4; ++c) v[c] = cov[big][c];
    for (int it = 0; it < 10; ++it) {
        float u[4] = {}, len = 0;
        for (int a = 0; a < 4; ++a) { for (int b = 0; b < 4; ++b) u[a] += cov[a][b] * v[b]; len += u[a] * u[a]; }
        len = std::sqrt(len);
        if (len < 1e-6f) break;
        for (int a = 0; a < 4; ++a) v[a] = u[a] / len;
    }
    float len = 0;
    for (float a : v) len += a * a;
    len = std::sqrt(len);
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 16; ++i) {
        float t = 0;
        for (int c = 0; c < 4; ++c) t += (px[i][c] - mean[c]) * v[c] / len;
        lo = std::min(lo, t); hi = std::max(hi, t);
    }
    int e[2][4], p[2];
    float ends[2][4];
    for (int k = 0; k < 2; ++k) {
        float best = 1e30f;
        for (int bit = 0; bit < 2; ++bit) {
            int q[4];
            float err = 0;
            for (int c = 0; c < 4; ++c) {
                const float want = mean[c] + v[c] / len * (k ? hi : lo);
                q[c] = std::clamp((int)std::lround((want - bit) / 2), 0, 127);
                err += (q[c] * 2 + bit - want) * (q[c] * 2 + bit - want);
            }
            if (err < best) { best = err; p[k] = bit; memcpy(e[k], q, sizeof q); }
        }
        for (int c = 0; c < 4; ++c) ends[k][c] = (float)(e[k][c] * 2 + p[k]);
    }
    static const int W[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
    int idx[16];
    for (int i = 0; i < 16; ++i) {
        float best = 1e30f;
        for (int k = 0; k < 16; ++k) {
            float err = 0;
            for (int c = 0; c < 4; ++c) { const float d = ends[0][c] + (ends[1][c] - ends[0][c]) * W[k] / 64 - px[i][c]; err += d * d; }
            if (err < best) { best = err; idx[i] = k; }
        }
    }
    if (idx[0] >= 8) {  // the first index has no top bit
        for (int c = 0; c < 4; ++c) std::swap(e[0][c], e[1][c]);
        std::swap(p[0], p[1]);
        for (int& i : idx) i = 15 - i;
    }
    memset(out, 0, 16);
    int at = 0;
    auto bits = [&](int val, int n) { for (int i = 0; i < n; ++i, ++at) if (val >> i & 1) out[at / 8] |= 1 << at % 8; };
    bits(64, 7);
    for (int c = 0; c < 4; ++c) { bits(e[0][c], 7); bits(e[1][c], 7); }
    bits(p[0], 1); bits(p[1], 1);
    for (int i = 0; i < 16; ++i) bits(idx[i], i ? 4 : 3);
}
static Bytes encode(const Image& im) {
    const int bw = std::max(1, (im.w + 3) / 4), bh = std::max(1, (im.h + 3) / 4);
    Bytes o((size_t)bw * bh * 16);
    for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) {
        float px[16][4];
        for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i)
            memcpy(px[j * 4 + i], &im.px[((size_t)std::min(y * 4 + j, im.h - 1) * im.w + std::min(x * 4 + i, im.w - 1)) * 4], 16);
        bc7(px, &o[((size_t)y * bw + x) * 16]);
    }
    return o;
}
// The game's 4 KiB texture tiling for 16-byte blocks: 16 x 16 blocks to a tile, small versions share the first tile.
// With big: the 64 KiB kind, 64 x 64 blocks to a tile.
static Bytes tiled(const vector<Bytes>& levels, int w, int h, bool big = false) {
    static const int pat[16] = {0, 0, 0, 0, -1, -2, 1, 2, -3, 3, -4, 4, -5, 5, -6, 6};
    const int bits = big ? 16 : 12, side = big ? 64 : 16, most = big ? 12 : 8;
    const size_t tile = big ? 65536 : 4096;
    auto part = [&](int v, bool x) { int o = 0; for (int b = 0; b < bits; ++b) { const int s = pat[b]; if (x && s > 0) o |= (v >> (s - 1) & 1) << b; if (!x && s < 0) o |= (v >> (-s - 1) & 1) << b; } return o; };
    const int n = (int)levels.size(), across = (w + 3) / 4, down = (h + 3) / 4;
    auto wide = [&](int i) { return std::max(1, (across + (1 << i) - 1) >> i); };
    auto tall = [&](int i) { return std::max(1, (down + (1 << i) - 1) >> i); };
    int tail = n;
    for (int i = 0; i < n; ++i) if (n > 1 && wide(i) <= side / 2 && tall(i) <= side && n - i <= most) { tail = i; break; }
    vector<size_t> offset(n);
    size_t size = tail < n ? tile : 0;
    for (int i = tail - 1; i >= 0; --i) { offset[i] = size; size += (size_t)((wide(i) + side - 1) / side) * ((tall(i) + side - 1) / side) * tile; }
    Bytes out(size);
    for (int i = 0; i < n; ++i) {
        int sx = 0, sy = 0;
        if (i >= tail) {
            const int entry = most - 1 - (i - tail), place = entry > 6 ? 16 << entry : entry << 8;
            for (int b = 0; b < 6; ++b) { sx |= (place >> (9 + 2 * b) & 1) << b; sy |= (place >> (8 + 2 * b) & 1) << b; }
            sx *= 4; sy *= 4;
        }
        const int row = (wide(i) + side - 1) / side;
        for (int y = 0; y < tall(i); ++y) for (int x = 0; x < wide(i); ++x) {
            const size_t at = i >= tail ? (size_t)(part(x + sx, true) | part(y + sy, false))
                                        : offset[i] + (size_t)(y / side * row + x / side) * tile + (part(x, true) | part(y, false));
            memcpy(&out[at], &levels[i][((size_t)y * wide(i) + x) * 16], 16);
        }
    }
    return out;
}

