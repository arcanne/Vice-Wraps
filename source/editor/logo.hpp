#pragma once
// The Vice Wraps logo: text art, drawn cell by cell in sunset colors. An original drawing.
// Blocks and lines are drawn as shapes, so that they join up whatever font the PC has; the rest is real letters.
#include <cmath>
#include <map>
#include <memory>
namespace logo {
namespace G = Gdiplus;
constexpr int W = 100, H = 26;
struct Cell { wchar_t c = L' '; uint32_t rgb = 0; };
struct Rgbf { float r, g, b; };
inline uint32_t mix(std::initializer_list<uint32_t> l, float t) {
    const int n = (int)l.size() - 1; t = std::clamp(t, 0.f, 1.f) * n; const int i = std::min((int)t, n - 1); t -= i;
    const uint32_t a = l.begin()[i], b = l.begin()[i + 1]; uint32_t o = 0;
    for (int s = 0; s < 24; s += 8) o |= (uint32_t)std::lround((a >> s & 255) * (1 - t) + (b >> s & 255) * t) << s;
    return o;
}
inline float noise(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return ((h ^ h >> 16) & 0xFFFF) / 65535.f; }
inline const wchar_t* const* word(int w) {
    static const wchar_t* const VICE[] = {
        L"██╗   ██╗██╗ ██████╗███████╗", L"██║   ██║██║██╔════╝██╔════╝", L"██║   ██║██║██║     █████╗  ",
        L"╚██╗ ██╔╝██║██║     ██╔══╝  ", L" ╚████╔╝ ██║╚██████╗███████╗", L"  ╚═══╝  ╚═╝ ╚═════╝╚══════╝"};
    static const wchar_t* const WRAPS[] = {
        L"██╗    ██╗██████╗  █████╗ ██████╗ ███████╗", L"██║    ██║██╔══██╗██╔══██╗██╔══██╗██╔════╝", L"██║ █╗ ██║██████╔╝███████║██████╔╝███████╗",
        L"██║███╗██║██╔══██╗██╔══██║██╔═══╝ ╚════██║", L"╚███╔███╔╝██║  ██║██║  ██║██║     ███████║", L" ╚══╝╚══╝ ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝     ╚══════╝"};
    return w ? WRAPS : VICE;
}
struct Art {
    int w, h; std::vector<Cell> cell;
    Art(int a, int b) : w(a), h(b), cell((size_t)a * b) {}
    void put(int x, int y, wchar_t c, uint32_t rgb) { if (x >= 0 && y >= 0 && x < w && y < h) cell[(size_t)y * w + x] = {c, rgb}; }
    void letters(int which, int x0, int y0, float from, float to) {
        const wchar_t* const* s = word(which); const int n = (int)wcslen(s[0]);
        for (int y = 0; y < 6; ++y) for (int x = 0; x < n; ++x) {
            const wchar_t c = s[y][x];
            if (c == L' ') { bool in = false; for (int d = -1; d <= 1; ++d) in |= x + d >= 0 && x + d < n && s[y][x + d] != L' '; if (in) put(x0 + x, y0 + y, L' ', 0); continue; }
            const float t = from + (to - from) * x / n;
            const uint32_t main = mix({0xFF2E93, 0xFF4F81, 0xFF7A5C, 0xFFB347, 0xFFE066}, std::clamp(t + (2.5f - y) * .035f, 0.f, 1.f));
            put(x0 + x, y0 + y, c, c == L'█' ? main : mix({0x7A2BD6, 0xB02BC8}, t));
        }
    }
};
inline Art scene() {
    Art a(W, H);
    const int horizon = 16; const float cx = 49.5f;
    // sky
    for (int y = 0; y < horizon; ++y) for (int x = 0; x < W; ++x) { const float n = noise(x, y); if (n > .945f) a.put(x, y, n > .994f ? L'+' : n > .985f ? L'*' : L'.', mix({0x5B4BA8, 0xC79BFF}, noise(y, x))); }
    // the sun, setting: a disc with stripes that get wider toward the water
    for (int y = 0; y < horizon; ++y) for (int x = 0; x < W; ++x) {
        const float dx = (x - cx) * .53f, dy = (float)(horizon - .5f - y), r = std::sqrt(dx * dx + dy * dy);
        if (r > 15.4f) continue;
        const float t = 1 - dy / 15.4f, edge = (15.4f - r) / 2.2f + noise(x, y) * .8f;
        if (y == 7 || y == 9) { a.put(x, y, L'-', mix({0x7A2BD6, 0xE0409A, 0x7A2BD6}, (dx + 16) / 32)); continue; }
        static const wchar_t* D = L":+*#%@"; const int k = std::clamp((int)(edge * 2.6f), 0, 5);
        a.put(x, y, D[k], mix({0xFFE27A, 0xFFB14A, 0xFF7D56, 0xFF4F86, 0xD935A8}, t * 1.15f));
    }
    // water, with the sun in it
    for (int y = horizon + 1; y < H; ++y) for (int x = 0; x < W; ++x) {
        const int d = y - horizon; const float n = noise(x / (2 + d / 3), y * 7), away = std::fabs(x - cx) / (30 - d * 1.7f);
        if (away < 1 && n > .28f + away * .35f) a.put(x, y, n > .75f ? L'=' : L'~', mix({0xFF9A56, 0xFF4F86, 0xB233C0, 0x5A2FA0}, d / 9.f + away * .25f));
        else if (n > .52f + d * .02f) a.put(x, y, n > .8f ? L'~' : L'-', mix({0x4C4FB8, 0x2C6FA8, 0x23406E}, d / 9.f));
    }
    // palm trees
    static const wchar_t* PALM[] = {
        L"      _..   .._      ", L"  .-=\"\"\\\\\\ ///\"\"=-.  ", L".=\" .-=\\\\\\V///=-. \"=.", L"/ .=\" .-=\\|/=-. \"=. \\", L" /\" .=\"/(@|@)\\\"=. \"\\ ", L"|  /\" / /|| \\ \"\\  | ", L"  |  |  |||  |  |    ",
        L"         ||]         ", L"        [||          ", L"        ||]          ", L"       [||           ", L"       ||]           ", L"       [||           ", L"       ||]           ", L"       [||           "};
    const auto palm = [&](int x0, int y0, bool flip, int len) {
        for (int y = 0; y < len; ++y) { const wchar_t* s = PALM[std::min(y, 14)]; const int n = (int)wcslen(s);
            for (int x = 0; x < n; ++x) { wchar_t c = s[flip ? n - 1 - x : x]; if (c == L' ') continue;
                if (flip) c = c == L'/' ? L'\\' : c == L'\\' ? L'/' : c == L'(' ? L')' : c == L')' ? L'(' : c == L'[' ? L']' : c == L']' ? L'[' : c;
                a.put(x0 + x, y0 + y, c, y < 7 ? mix({0x3DF2C8, 0x22C3D6, 0x3E8CF0}, y / 7.f) : mix({0x6E63E8, 0x8A3FD0, 0x5A2FA0}, (y - 7) / 9.f)); } }
    };
    palm(0, 2, false, 15); palm(W - 21, 2, true, 15);
    for (int x = 0; x < W; ++x) if (a.cell[(size_t)horizon * W + x].c == L' ') a.put(x, horizon, L'_', mix({0x5A2FA0, 0xFF4F86, 0x5A2FA0}, (float)x / W));
    // the name; a gap around it keeps it readable
    for (int y = 9; y < 17; ++y) for (int x = 13; x < 87; ++x) a.put(x, y, L' ', 0);
    a.letters(0, 13, 10, 0, .42f); a.letters(1, 44, 10, .46f, 1);
    return a;
}
inline Art small_one() { Art a(42, 12); a.letters(0, 7, 0, .0f, .75f); a.letters(1, 0, 6, .0f, 1.f); return a; }

inline std::unique_ptr<G::Bitmap> render(const Art& a, int pw, int ph) {
    auto b = std::make_unique<G::Bitmap>(pw, ph, PixelFormat32bppPARGB);
    G::Graphics g(b.get()); g.SetTextRenderingHint(G::TextRenderingHintAntiAlias);
    const float cw = (float)pw / a.w, ch = (float)ph / a.h;
    const wchar_t* face = L"Courier New";
    for (auto f : {L"Consolas", L"Lucida Console", L"DejaVu Sans Mono"}) { G::FontFamily q(f); if (q.IsAvailable()) { face = f; break; } }
    G::Font font(face, ch * .92f, G::FontStyleBold, G::UnitPixel);
    G::StringFormat o(G::StringFormat::GenericTypographic()); o.SetAlignment(G::StringAlignmentCenter); o.SetLineAlignment(G::StringAlignmentCenter); o.SetFormatFlags(G::StringFormatFlagsNoWrap | G::StringFormatFlagsNoClip);
    for (int y = 0; y < a.h; ++y) for (int x = 0; x < a.w; ++x) {
        const Cell c = a.cell[(size_t)y * a.w + x]; if (c.c == L' ') continue;
        G::SolidBrush s(G::Color(0xFF000000u | c.rgb));
        const int l = (int)std::lround(x * cw), r = (int)std::lround((x + 1) * cw), t = (int)std::lround(y * ch), d = (int)std::lround((y + 1) * ch);
        const auto fill = [&](int x0, int y0, int x1, int y1) { if (x1 > x0 && y1 > y0) g.FillRectangle(&s, x0, y0, x1 - x0, y1 - y0); };
        if (c.c == L'█') { fill(l, t, r, d); continue; }
        // double lines: which ways they go
        const bool up = wcschr(L"║╚╝", c.c), down = wcschr(L"║╔╗", c.c), left = wcschr(L"═╗╝", c.c), right = wcschr(L"═╔╚", c.c);
        if (up || down) {
            const int w = std::max(1, (int)std::lround(cw * .15f)), gap = std::max(1, (int)std::lround(cw * .17f)), mx = (l + r) / 2, my = (t + d) / 2;
            const int x1 = mx - gap - w, x2 = mx + gap, y1 = my - gap - w, y2 = my + gap;  // the four lines
            if (up && down) { fill(x1, t, x1 + w, d); fill(x2, t, x2 + w, d); continue; }
            const bool rt = right; // a corner: an outer and an inner one
            const int ox = rt ? x1 : x2, ix = rt ? x2 : x1, oy = down ? y1 : y2, iy = down ? y2 : y1;
            if (down) { fill(ox, oy, ox + w, d); fill(ix, iy, ix + w, d); } else { fill(ox, t, ox + w, oy + w); fill(ix, t, ix + w, iy + w); }
            if (rt) { fill(ox, oy, r, oy + w); fill(ix, iy, r, iy + w); } else { fill(l, oy, ox + w, oy + w); fill(l, iy, ix + w, iy + w); }
            continue;
        }
        if (left && right) { const int w = std::max(1, (int)std::lround(cw * .15f)), gap = std::max(1, (int)std::lround(cw * .17f)), my = (t + d) / 2; fill(l, my - gap - w, r, my - gap); fill(l, my + gap, r, my + gap + w); continue; }
        g.DrawString(&c.c, 1, &font, G::RectF(l - cw, (float)t, (r - l) + 2 * cw, (float)(d - t)), &o, &s);
    }
    return b;
}
// Drawn once for each size.
inline void draw(G::Graphics& g, bool whole, int x, int y, int w, int h) {
    static std::unique_ptr<G::Bitmap> kept[2]; auto& k = kept[whole];
    if (w < 40 || h < 20) return;
    if (!k || (int)k->GetWidth() != w || (int)k->GetHeight() != h) k = render(whole ? scene() : small_one(), w, h);
    g.DrawImage(k.get(), x, y, w, h);
}
// The small one, for the top of the window: the same as in the game's menus. c: a square's size in pixels.
inline int mini(G::Graphics& g, int x, int y, int c) {
    static const char* L = "#02$22%41&22'02)05+05,01,41-01-41.01.41005101121141201221241301341704841922:41;04=05>01>21?01?22@11@41B14C01C21D01D21E14G05H01H21I01I21J03L03L41M01M21M41N01N21N41O01O23"; const auto was = g.GetSmoothingMode(); g.SetSmoothingMode(G::SmoothingModeNone);
    const auto fill = [&](uint32_t rgb, int x0, int y0, int w, int h) { G::SolidBrush b(G::Color(0xFF000000u | rgb)); g.FillRectangle(&b, x0, y0, w, h); };
    const auto name = [](float t) { static const uint32_t C[] = {0xFF2E93, 0xFF6173, 0xFFA34D, 0xFFDB5C}; static const float A[] = {0, .333f, .667f, 1}; int i = 0; while (i < 2 && t > A[i + 1]) ++i; return mix({C[i], C[i + 1]}, (t - A[i]) / (A[i + 1] - A[i])); };
    const int lower = 6 * c + c / 2, high = lower + 5 * c, r = (int)std::lround(high / 2.f + c / 2.f), up = (int)std::lround(y + high / 2.f - r); const float step = r / 4.f; static const float thick[] = {1, 1, 1, 1, .8f, .65f, .5f, .4f};
    for (int i = 0; i < 8; ++i) { const float d = (i + .5f) * step - r; const int half = (int)std::lround(std::sqrt(std::max(r * r - d * d, 0.f))), a = (int)std::lround(i * step), b = (int)std::lround((i + 1) * step); fill(mix({0xFF2E93, 0xFF6173, 0xFFA34D, 0xFFDB5C}, 1 - i / 7.f), x + r - half, up + a, half * 2, i < 4 ? b - a : std::max(1, (int)std::lround(step * thick[i]))); }
    const int left = x + r * 2 + c * 2, drop = (c + 1) / 2;
    for (int pass = 0; pass < 2; ++pass) for (const char* p = L; *p; p += 3) {
        const int k = p[0] - 35, t = p[1] - '0', n = p[2] - '0', across = k >= 20 ? k - 20 : k, down = y + t * c + (k >= 20 ? lower : 0);
        if (!pass) fill(0x7A2BD6, left + across * c + drop, down + drop, c, n * c); else fill(name(across / (k >= 20 ? 24.f : 16.f)), left + across * c, down, c, n * c);
    }
    g.SetSmoothingMode(was); return r * 2 + 27 * c + drop;
}
// The name of the program in arcade letters (Press Start 2P, OFL). Its colors move through it, so it is drawn on its own into
// the pixels of the window (w0 wide). wide, high: the size of one square. Left, top, width, height of its rectangles in squares.
constexpr int NAME_W = 47, NAME_H = 7;
inline uint32_t flow(double t) {
    static const uint32_t C[] = {0x60D0FF, 0xB0E8D6, 0xFFDB5C, 0xFFA34D, 0xFF6173, 0xFF2E93, 0xA86BFF, 0x60D0FF}; static const double A[] = {0, .14, .28, .42, .56, .70, .86, 1};
    t -= std::floor(t); int i = 0; while (i < 6 && t > A[i + 1]) ++i; const double k = (t - A[i]) / (A[i + 1] - A[i]); uint32_t o = 0; for (int s = 0; s < 24; s += 8) { const int p = C[i] >> s & 255, q = C[i + 1] >> s & 255; o |= (uint32_t)std::lround(p + (q - p) * k) << s; } return o;
}
inline void name(uint32_t* px, int w0, int h0, int x, int y, double wide, double high, int drop, double seconds) {
    static const uint8_t R[][4] = {{0, 0, 2, 7}, {2, 0, 5, 1}, {2, 3, 4, 1}, {2, 6, 5, 1}, {8, 0, 2, 7}, {10, 0, 3, 1}, {10, 6, 3, 1}, {12, 1, 2, 1}, {12, 5, 2, 1}, {13, 2, 2, 3}, {17, 0, 2, 1}, {17, 6, 2, 1}, {19, 0, 2, 7}, {21, 0, 2, 1}, {21, 6, 2, 1}, {25, 0, 2, 1}, {27, 0, 2, 7}, {29, 0, 2, 1}, {32, 1, 2, 5}, {33, 0, 5, 1}, {33, 6, 5, 1}, {37, 1, 2, 5}, {40, 0, 2, 7}, {42, 0, 4, 1}, {42, 4, 2, 1}, {43, 5, 1, 1}, {44, 3, 1, 4}, {45, 1, 2, 3}, {45, 5, 1, 2}, {46, 6, 1, 1}};
    const auto at = [](int i, double z) { return (int)std::lround(i * z); };
    for (int pass = 0; pass < 2; ++pass) for (auto& r : R) {
        const int o = pass ? 0 : drop, x0 = x + o + at(r[0], wide), x1 = x + o + at(r[0] + r[2], wide), y0 = y + o + at(r[1], high), y1 = y + o + at(r[1] + r[3], high); if (x0 < 0 || y0 < 0 || x1 > w0 || y1 > h0) return;
        for (int X = x0; X < x1; ++X) { const uint32_t c = pass ? flow((X - x) / (NAME_W * wide) * .72 - seconds / 4.5) : 0x7A2BD6; for (int Y = y0; Y < y1; ++Y) px[(size_t)Y * w0 + X] = c; }
    }
}
}  // namespace logo
