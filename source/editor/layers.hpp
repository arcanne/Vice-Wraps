#pragma once
// Shapes and text that lie on top of the picture. Each is an outline that is stretched, slanted, narrowed, waved, bent,
// pulled at its corners and turned, in that order, so letters bend just like shapes. They stay changeable until merged.
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <vector>
#include <string>
namespace layers {
namespace G = Gdiplus;
using std::wstring;
constexpr double PI = 3.14159265358979323846;
struct Pt { double x = 0, y = 0; bool operator==(const Pt&) const = default; };
inline Pt operator+(Pt a, Pt b) { return {a.x + b.x, a.y + b.y}; }
inline Pt operator-(Pt a, Pt b) { return {a.x - b.x, a.y - b.y}; }
inline double dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }
inline Pt turned(Pt p, double deg) { const double a = deg * PI / 180, c = std::cos(a), s = std::sin(a); return {p.x * c - p.y * s, p.x * s + p.y * c}; }

enum Shape { RECT_, ROUNDED, CIRCLE, RING, HALF, TRIANGLE, DIAMOND, PENTAGON, HEXAGON, STAR, BURST, HEART, BOLT, ARROW, CHEVRON, STRIPES, FLAME, MOON, SHIELD, CHECKERS, SHAPES, WORDS = 100, PICTURE = 101 };
inline const wchar_t* shape_name(int k) {
    static const wchar_t* N[] = {L"Rectangle", L"Rounded", L"Circle", L"Ring", L"Half Circle", L"Triangle", L"Diamond", L"Pentagon", L"Hexagon", L"Star", L"Burst", L"Heart", L"Bolt", L"Arrow", L"Chevron", L"Stripes", L"Flame", L"Moon", L"Shield", L"Checkers"};
    return k == WORDS ? L"Text" : k == PICTURE ? L"Picture" : N[std::clamp(k, 0, SHAPES - 1)];
}
// How wide a shape is when it is as high as 1
inline double shape_aspect(int k) { return k == RECT_ || k == ROUNDED ? 1.6 : k == HALF || k == STRIPES || k == CHECKERS ? 2 : k == ARROW ? 1.5 : k == BOLT ? .62 : k == FLAME ? .78 : k == MOON ? .8 : k == SHIELD ? .85 : 1; }

// A picture that can be bent like a shape. colors: the ones it is mostly made of, which can be swapped for others.
struct Pic { int w = 0, h = 0; std::vector<uint8_t> px; std::vector<Rgb> colors; };
struct Layer {
    int kind = RECT_;
    double x = 0, y = 0, w = 100, h = 100, turn = 0;            // the middle and the size, in the picture's pixels
    double bend = 0, wave = 0, taper = 0, slant = 0;             // -100 to 100
    std::array<Pt, 4> pull{};                                    // corners that were pulled: top left, top right, bottom right, bottom left
    bool flip_x = false, flip_y = false;
    Rgb fill{255, 255, 255}, fade{255, 46, 147}, line{16, 16, 18};
    double solid = 100, faded = 0, width = 0, seen = 100, angle = 0, glow = 0;  // percent, percent, pixels; all of it in percent; the way it fades; pixels
    wstring text, font; bool bold = false, italic = false;
    bool hidden = false, locked = false, cut = false;            // cut: it is a hole in everything under it
    std::shared_ptr<const Pic> pic; wstring title; std::vector<Rgb> swaps; double paint = 0;  // of a picture: its new colors, and how much the fill covers it
    bool operator==(const Layer&) const = default;
};

// ---- fonts ----
struct Font { wstring name; const G::FontFamily* family; };
inline std::vector<Font>& fonts() { static std::vector<Font> f; return f; }
inline int own_fonts = 0;
inline wstring lower(wstring s) { CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }
inline void add_all(const G::FontCollection& c, std::vector<Font>& to) {
    const int n = c.GetFamilyCount(); if (n <= 0) return;
    auto* f = new G::FontFamily[n]; int got = 0; c.GetFamilies(n, f, &got);  // kept for as long as the program runs
    for (int i = 0; i < got; ++i) { wchar_t b[LF_FACESIZE] = {}; if (f[i].GetFamilyName(b) == G::Ok && b[0] && b[0] != L'@') to.push_back({b, &f[i]}); }
}
inline void load_fonts() {
    auto& all = fonts(); if (!all.empty()) return;
    static auto* own = new G::PrivateFontCollection;
    for (int i = 1; i <= 60; ++i) if (HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(300 + i), MAKEINTRESOURCEW(10))) own->AddMemoryFont(LockResource(LoadResource(nullptr, r)), (INT)SizeofResource(nullptr, r));
    const auto by_name = [](const Font& a, const Font& b) { return lower(a.name) < lower(b.name); };
    add_all(*own, all); std::sort(all.begin(), all.end(), by_name); own_fonts = (int)all.size();
    std::vector<Font> pc; static auto* sys = new G::InstalledFontCollection; add_all(*sys, pc); std::sort(pc.begin(), pc.end(), by_name);
    for (auto& f : pc) {
        const wstring l = lower(f.name); bool skip = false;
        for (auto w : {L"wingdings", L"webdings", L"symbol", L"marlett", L"mdl2", L"fluent icons", L"emoji", L"mt extra", L"barcode"}) skip |= l.find(w) != wstring::npos;  // pictures instead of letters
        for (int i = 0; i < own_fonts; ++i) skip |= lower(all[i].name) == l;
        if (!skip) all.push_back(f);
    }
}
inline const G::FontFamily* family(const wstring& n) { load_fonts(); for (auto& f : fonts()) if (f.name == n) return f.family; return fonts().empty() ? nullptr : fonts()[0].family; }
inline int style_of(const G::FontFamily* f, bool bold, bool italic) {  // the closest that the font has
    const int want = (bold ? G::FontStyleBold : 0) | (italic ? G::FontStyleItalic : 0);
    for (int s : {want, want & G::FontStyleItalic, want & G::FontStyleBold, (int)G::FontStyleRegular, (int)G::FontStyleBold, (int)G::FontStyleItalic, (int)G::FontStyleBoldItalic}) if (f->IsStyleAvailable(s)) return s;
    return G::FontStyleRegular;
}

// ---- outlines, in a box from -500 to 500 ----
struct Outline { std::vector<std::vector<Pt>> loops; double w = 1, h = 1; bool words = false; };
inline void add_poly(G::GraphicsPath& p, std::initializer_list<Pt> v) { std::vector<G::PointF> q; for (auto& a : v) q.push_back({(float)a.x, (float)a.y}); p.AddPolygon(q.data(), (int)q.size()); }
inline void regular(G::GraphicsPath& p, int n, double inner) {
    std::vector<G::PointF> q; const int m = inner > 0 ? n * 2 : n;
    for (int i = 0; i < m; ++i) { const double a = -PI / 2 + 2 * PI * i / m, r = inner > 0 && i & 1 ? 500 * inner : 500; q.push_back({(float)(std::cos(a) * r), (float)(std::sin(a) * r)}); }
    p.AddPolygon(q.data(), (int)q.size());
}
inline void build(int k, G::GraphicsPath& p) {
    switch (k) {
        case RECT_: add_poly(p, {{-500, -500}, {500, -500}, {500, 500}, {-500, 500}}); break;
        case ROUNDED: { const float a = 200, b = 320; p.AddArc(-500.f, -500.f, a, b, 180, 90); p.AddArc(500 - a, -500.f, a, b, 270, 90); p.AddArc(500 - a, 500 - b, a, b, 0, 90); p.AddArc(-500.f, 500 - b, a, b, 90, 90); p.CloseFigure(); break; }
        case CIRCLE: p.AddEllipse(-500, -500, 1000, 1000); break;
        case RING: p.AddEllipse(-500, -500, 1000, 1000); p.AddEllipse(-330, -330, 660, 660); break;
        case HALF: p.AddArc(-500, -500, 1000, 2000, 180, 180); p.CloseFigure(); break;
        case TRIANGLE: add_poly(p, {{0, -500}, {500, 500}, {-500, 500}}); break;
        case DIAMOND: add_poly(p, {{0, -500}, {500, 0}, {0, 500}, {-500, 0}}); break;
        case PENTAGON: regular(p, 5, 0); break;
        case HEXAGON: regular(p, 6, 0); break;
        case STAR: regular(p, 5, .42); break;
        case BURST: regular(p, 14, .72); break;
        case HEART: p.StartFigure(); p.AddBezier(0, 500, -190, 330, -500, 90, -500, -210); p.AddBezier(-500, -210, -500, -400, -370, -500, -240, -500); p.AddBezier(-240, -500, -130, -500, -40, -430, 0, -330);
            p.AddBezier(0, -330, 40, -430, 130, -500, 240, -500); p.AddBezier(240, -500, 370, -500, 500, -400, 500, -210); p.AddBezier(500, -210, 500, 90, 190, 330, 0, 500); p.CloseFigure(); break;
        case BOLT: add_poly(p, {{120, -500}, {-500, 90}, {-60, 90}, {-250, 500}, {500, -140}, {40, -140}, {330, -500}}); break;
        case ARROW: add_poly(p, {{-500, -190}, {90, -190}, {90, -500}, {500, 0}, {90, 500}, {90, 190}, {-500, 190}}); break;
        case CHEVRON: add_poly(p, {{-500, -500}, {-60, -500}, {500, 0}, {-60, 500}, {-500, 500}, {60, 0}}); break;
        case STRIPES: add_poly(p, {{-300, -500}, {500, -500}, {410, -240}, {-390, -240}}); add_poly(p, {{-210, -130}, {372, -130}, {282, 130}, {-300, 130}}); add_poly(p, {{-410, 240}, {244, 240}, {154, 500}, {-500, 500}}); break;
        case FLAME: p.StartFigure(); p.AddBezier(-60, -500, 40, -260, 300, -170, 380, 20); p.AddBezier(380, 20, 400, -60, 400, -130, 370, -200); p.AddBezier(370, -200, 470, -70, 500, 60, 500, 160);
            p.AddBezier(500, 160, 500, 370, 270, 500, 0, 500); p.AddBezier(0, 500, -290, 500, -500, 360, -500, 130); p.AddBezier(-500, 130, -500, -40, -420, -150, -360, -250); p.AddBezier(-360, -250, -350, -150, -320, -90, -270, -40); p.AddBezier(-270, -40, -250, -220, -40, -270, -60, -500); p.CloseFigure();
            p.StartFigure(); p.AddBezier(20, 20, 60, 130, 210, 180, 210, 300); p.AddBezier(210, 300, 210, 390, 110, 440, 10, 440); p.AddBezier(10, 440, -110, 440, -210, 380, -210, 280); p.AddBezier(-210, 280, -210, 160, 0, 150, 20, 20); p.CloseFigure(); break;
        case MOON: p.StartFigure(); p.AddBezier(330, -430, -60, -640, -500, -380, -500, 0); p.AddBezier(-500, 0, -500, 380, -60, 640, 500, 400); p.AddBezier(500, 400, -60, 330, -260, -170, 330, -430); p.CloseFigure(); break;
        case SHIELD: p.StartFigure(); p.AddBezier(0, -500, 150, -400, 330, -370, 500, -380); p.AddBezier(500, -380, 530, 60, 330, 370, 0, 500); p.AddBezier(0, 500, -330, 370, -530, 60, -500, -380); p.AddBezier(-500, -380, -330, -370, -150, -400, 0, -500); p.CloseFigure(); break;
        case CHECKERS: for (int y = 0; y < 4; ++y) for (int x = 0; x < 8; ++x) if (!((x + y) & 1)) { const double a = -500 + x * 125, b = -500 + y * 250; add_poly(p, {{a, b}, {a + 125, b}, {a + 125, b + 250}, {a, b + 250}}); } break;
    }
}
inline const Outline& outline(const Layer& l) {
    static std::map<wstring, Outline> kept;
    const bool words = l.kind == WORDS;
    const wstring key = words ? L"t" + std::to_wstring(l.bold + 2 * l.italic) + l.font + L"\n" + l.text : std::to_wstring(l.kind);
    if (auto i = kept.find(key); i != kept.end()) return i->second;
    if (kept.size() > 200) kept.clear();
    G::GraphicsPath p(words ? G::FillModeWinding : G::FillModeAlternate);
    if (!words) build(l.kind == PICTURE ? (int)RECT_ : l.kind, p);
    else if (const auto* f = family(l.font)) p.AddString(l.text.c_str(), (int)l.text.size(), f, style_of(f, l.bold, l.italic), 1000, G::PointF(0, 0), G::StringFormat::GenericTypographic());
    p.Flatten(nullptr, 1.2f);
    Outline o; o.words = words;
    G::PathData d; p.GetPathData(&d);
    for (int i = 0; i < d.Count; ++i) { if ((d.Types[i] & 7) == 0 || o.loops.empty()) o.loops.emplace_back(); o.loops.back().push_back({d.Points[i].X, d.Points[i].Y}); }
    double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    if (words) {
        for (auto& v : o.loops) for (auto& q : v) { x0 = min(x0, q.x); x1 = max(x1, q.x); y0 = min(y0, q.y); y1 = max(y1, q.y); }
        if (x1 <= x0 || y1 <= y0) { x0 = y0 = 0; x1 = 300; y1 = 1000; }  // only spaces
        o.w = x1 - x0; o.h = y1 - y0;
        for (auto& v : o.loops) for (auto& q : v) q = {(q.x - x0) / o.w * 1000 - 500, (q.y - y0) / o.h * 1000 - 500};
    }
    for (auto& v : o.loops) {  // short steps, so that straight lines can bend too
        if (v.size() > 1 && v.front() == v.back()) v.pop_back();
        std::vector<Pt> n;
        for (size_t i = 0; i < v.size(); ++i) { const Pt a = v[i], b = v[(i + 1) % v.size()]; const int k = std::clamp((int)std::ceil(std::hypot(b.x - a.x, b.y - a.y) / 25), 1, 60); for (int j = 0; j < k; ++j) n.push_back({a.x + (b.x - a.x) * j / k, a.y + (b.y - a.y) * j / k}); }
        v.swap(n);
    }
    return kept[key] = std::move(o);
}

// ---- where a place of the box (-0.5 to 0.5) ends up ----
inline Pt place(const Layer& l, double u, double v) {
    if (l.flip_x) u = -u;
    if (l.flip_y) v = -v;
    double x = u * l.w, y = v * l.h; const double t = l.taper / 100;
    x *= 1 - std::fabs(t) * (t > 0 ? .5 - v : v + .5);
    y += l.wave / 100 * .5 * l.h * std::sin(2 * PI * u);
    x -= l.slant / 100 * y;
    if (std::fabs(l.bend) > .5) {  // around a circle
        double a = l.bend / 100 * PI * 1.7; const double most = 1.8 * l.w / std::max(l.h, 1e-6); a = std::clamp(a, -most, most);
        const double r = l.w / a, f = x / r; x = (r - y) * std::sin(f); y = r - (r - y) * std::cos(f) - r * (1 - std::cos(a / 2)) / 2;
    }
    const double a = u + .5, b = v + .5; const Pt d[4] = {l.pull[0], l.pull[1], l.pull[2], l.pull[3]}; const double k[4] = {(1 - a) * (1 - b), a * (1 - b), a * b, (1 - a) * b};
    for (int i = 0; i < 4; ++i) { x += d[i].x * k[i]; y += d[i].y * k[i]; }
    const Pt q = turned({x, y}, l.turn); return {q.x + l.x, q.y + l.y};
}
// The four corners, the middles of the four sides: clockwise from the top left. For a flipped layer still by where they are seen.
inline Pt spot(int i) { static const Pt P[8] = {{-.5, -.5}, {.5, -.5}, {.5, .5}, {-.5, .5}, {0, -.5}, {.5, 0}, {0, .5}, {-.5, 0}}; return P[i]; }
inline Pt handle(const Layer& l, int i) { Pt p = spot(i); if (l.flip_x) p.x = -p.x; if (l.flip_y) p.y = -p.y; return place(l, p.x, p.y); }

struct View { double k = 1, x = 0, y = 0; };  // from the picture's pixels to where it is drawn
inline void path_of(const Layer& l, const View& v, G::GraphicsPath& p) {
    const Outline& o = outline(l); p.SetFillMode(o.words ? G::FillModeWinding : G::FillModeAlternate);
    std::vector<G::PointF> q;
    for (auto& s : o.loops) { if (s.size() < 3) continue; q.clear(); for (auto& a : s) { const Pt b = place(l, a.x / 1000, a.y / 1000); q.push_back({(float)(b.x * v.k + v.x), (float)(b.y * v.k + v.y)}); } p.AddPolygon(q.data(), (int)q.size()); }
}
inline void box_of(const Layer& l, const View& v, std::vector<G::PointF>& q) {  // the box around it, bent the same way
    q.clear(); const int n = 24;
    for (int s = 0; s < 4; ++s) for (int i = 0; i < n; ++i) { const Pt a = spot(s), b = spot((s + 1) % 4); const double t = (double)i / n; const Pt c = place(l, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t); q.push_back({(float)(c.x * v.k + v.x), (float)(c.y * v.k + v.y)}); }
}
inline G::Color color(Rgb c, double percent) { return G::Color((BYTE)std::lround(std::clamp(percent, 0., 100.) * 2.55), c.r, c.g, c.b); }
inline void draw_picture_layer(G::Graphics& g, const Layer& l, const View& v);
inline int picture_alpha(const Layer& l, Pt at);
inline void draw(G::Graphics& g, const Layer& l, const View& v) {
    if (l.kind == PICTURE) { draw_picture_layer(g, l, v); return; }
    G::GraphicsPath p; path_of(l, v, p); if (p.GetPointCount() < 3) return;
    if (l.seen < 99.5) {  // drawn by itself first, so that its line doesn't show through its fill
        G::RectF a, b, c; p.GetBounds(&a); const float m = (float)((l.width + l.glow) * v.k + 3); a.Inflate(m, m); g.GetVisibleClipBounds(&b); if (!G::RectF::Intersect(c, a, b) || l.seen < .5) return;
        const int x = (int)std::floor(c.X), y = (int)std::floor(c.Y), w = (int)std::ceil(c.GetRight()) - x, h = (int)std::ceil(c.GetBottom()) - y; if (w < 1 || h < 1) return;
        G::Bitmap t(w, h, PixelFormat32bppPARGB); Layer o = l; o.seen = 100;
        { G::Graphics q(&t); q.SetSmoothingMode(G::SmoothingModeAntiAlias); q.SetPixelOffsetMode(G::PixelOffsetModeHalf); draw(q, o, {v.k, v.x - x, v.y - y}); }
        G::ColorMatrix k = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, (float)(l.seen / 100), 0}, {0, 0, 0, 0, 1}}}; G::ImageAttributes at; at.SetColorMatrix(&k);
        g.DrawImage(&t, G::Rect(x, y, w, h), 0, 0, w, h, G::UnitPixel, &at); return;
    }
    if (l.glow > .3) {  // its shape, a little wider, blurred. Worked out small: it has no fine detail
        G::RectF r; p.GetBounds(&r); const float m = (float)((l.width + l.glow) * v.k + 4); r.Inflate(m, m); const float q = min(1.f, 320 / max(r.Width, r.Height));
        const int w = max(1, (int)std::ceil(r.Width * q)), h = max(1, (int)std::ceil(r.Height * q)); std::vector<uint8_t> b((size_t)w * h * 4, 0);
        { G::Bitmap t(w, h, w * 4, PixelFormat32bppARGB, b.data()); G::Graphics d(&t); d.SetSmoothingMode(G::SmoothingModeAntiAlias); d.SetPixelOffsetMode(G::PixelOffsetModeHalf); d.ScaleTransform(q, q); d.TranslateTransform(-r.X, -r.Y);
          G::SolidBrush f(G::Color(255, 255, 255, 255)); G::Pen n(G::Color(255, 255, 255, 255), (float)((l.width + l.glow * .3) * v.k * 2)); n.SetLineJoin(G::LineJoinRound); d.FillPath(&f, &p); d.DrawPath(&n, &p); }
        std::vector<float> c((size_t)w * h * 4, 0.f); for (size_t i = 3; i < b.size(); i += 4) c[i] = b[i];
        adjust::blur(c, w, h, (float)(l.glow * .7 * v.k * q / 3));
        for (size_t i = 0; i < b.size(); i += 4) { b[i] = (uint8_t)l.line.b; b[i + 1] = (uint8_t)l.line.g; b[i + 2] = (uint8_t)l.line.r; b[i + 3] = (uint8_t)std::clamp(c[i + 3] * 1.05f, 0.f, 255.f); }
        G::Bitmap t(w, h, w * 4, PixelFormat32bppARGB, b.data()); const auto was = g.GetInterpolationMode(); g.SetInterpolationMode(G::InterpolationModeHighQualityBilinear); G::ImageAttributes at; at.SetWrapMode(G::WrapModeTileFlipXY);
        g.DrawImage(&t, G::RectF(r.X, r.Y, w / q, h / q), 0, 0, (float)w, (float)h, G::UnitPixel, &at); g.SetInterpolationMode(was);
    }
    const bool under = l.solid > 99;  // the line lies outside a solid shape; a see-through one has it along its edge
    const auto line = [&] { if (l.width < .3) return; G::Pen n(color(l.line, 100), (float)(l.width * v.k * (under ? 2 : 1))); n.SetLineJoin(G::LineJoinRound); g.DrawPath(&n, &p); };
    if (under) line();
    if (l.solid > .5) {
        if (l.faded > .5) {  // from the top to the bottom, turning along
            const double t = l.angle * PI / 180, half = std::max((std::fabs(std::sin(t)) * l.w + std::fabs(std::cos(t)) * l.h) / 2, 1.); const Pt a = turned({0, -half}, l.turn + l.angle), b = turned({0, half}, l.turn + l.angle);
            const auto m = [&](int x, int y) { return (int)std::lround(x + (y - x) * l.faded / 100); };
            const Rgb e{m(l.fill.r, l.fade.r), m(l.fill.g, l.fade.g), m(l.fill.b, l.fade.b)};
            G::RectF r; p.GetBounds(&r); const double reach = std::hypot(r.Width, r.Height) + 4;  // long enough that the brush never repeats
            const Pt c{l.x * v.k + v.x, l.y * v.k + v.y}, dir{b.x - a.x, b.y - a.y}; const double len = max(std::hypot(dir.x, dir.y) * v.k, 1.), ux = dir.x / std::hypot(dir.x, dir.y), uy = dir.y / std::hypot(dir.x, dir.y), far_ = reach + len;
            G::LinearGradientBrush f(G::PointF((float)(c.x - ux * far_), (float)(c.y - uy * far_)), G::PointF((float)(c.x + ux * far_), (float)(c.y + uy * far_)), color(l.fill, l.solid), color(e, l.solid));
            const G::Color cs[4] = {color(l.fill, l.solid), color(l.fill, l.solid), color(e, l.solid), color(e, l.solid)}; const float at[4] = {0, (float)(.5 - len / far_ / 4), (float)(.5 + len / far_ / 4), 1};
            f.SetInterpolationColors(cs, at, 4); g.FillPath(&f, &p);
        } else { G::SolidBrush f(color(l.fill, l.solid)); g.FillPath(&f, &p); }
    }
    if (!under) line();
}
inline bool hit(const Layer& l, Pt at, double slack, bool whole_box) {
    if (l.kind == PICTURE && !whole_box) return picture_alpha(l, at) > 20;
    G::GraphicsPath p; const View one; path_of(l, one, p);
    if (p.IsVisible((float)at.x, (float)at.y)) return true;
    G::Pen n(G::Color(255, 0, 0, 0), (float)max(slack * 2, l.width * 2)); if (p.IsOutlineVisible((float)at.x, (float)at.y, &n)) return true;
    if (!whole_box && l.kind != WORDS) return false;
    std::vector<G::PointF> q; box_of(l, one, q); G::GraphicsPath b; b.AddPolygon(q.data(), (int)q.size()); return b.IsVisible((float)at.x, (float)at.y);
}
inline void bounds(const Layer& l, double& x0, double& y0, double& x1, double& y1) {
    const Outline& o = outline(l); const double m = l.width + l.glow + 1.5;
    for (auto& s : o.loops) for (auto& a : s) { const Pt b = place(l, a.x / 1000, a.y / 1000); x0 = min(x0, b.x - m); x1 = max(x1, b.x + m); y0 = min(y0, b.y - m); y1 = max(y1, b.y + m); }
}
// New words or another font: the letters keep their size
inline void reword(Layer& l, const Layer& was) {
    const Outline a = outline(was); const Outline& b = outline(l);
    const double kx = b.w / a.w, ky = b.h / a.h; l.w *= kx; l.h *= ky;
    for (auto& p : l.pull) { p.x *= kx; p.y *= ky; }
}
// ---- pictures ----
inline void main_colors(Pic& p) {
    struct Bin { double n = 0, r = 0, g = 0, b = 0; }; std::vector<Bin> bin(32768); double all = 0;
    for (size_t i = 0; i < p.px.size(); i += 4) { const uint8_t* c = &p.px[i]; if (c[3] < 200) continue; Bin& q = bin[(c[0] >> 3) << 10 | (c[1] >> 3) << 5 | c[2] >> 3]; q.n += 1; q.r += c[0]; q.g += c[1]; q.b += c[2]; all += 1; }
    std::vector<int> order; for (int i = 0; i < 32768; ++i) if (bin[i].n > 0) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return bin[a].n > bin[b].n; }); p.colors.clear();
    std::vector<uint8_t> used(32768, 0);
    for (int i : order) {
        if (used[i] || p.colors.size() >= 6) continue; const Bin m = bin[i]; const double r = m.r / m.n, g = m.g / m.n, b = m.b / m.n; Bin s;
        for (int j : order) { if (used[j]) continue; const Bin& q = bin[j]; if (std::max({std::fabs(q.r / q.n - r), std::fabs(q.g / q.n - g), std::fabs(q.b / q.n - b)}) <= 44) { used[j] = 1; s.n += q.n; } }
        if (s.n < all * .008) continue;
        p.colors.push_back({(int)std::lround(r), (int)std::lround(g), (int)std::lround(b)});
    }
}
// The same color with the picture's main colors swapped. Between two of them (soft edges) it is the same mix of the new ones.
inline void swap_color(const std::vector<Rgb>& a, const std::vector<Rgb>& b, const uint8_t* c, uint8_t* o) {
    double best = 1e18, t = 0; int bi = 0, bj = 0; const double p[3] = {(double)c[0], (double)c[1], (double)c[2]};
    const auto at = [](const Rgb& q, int k) { return (double)(k == 0 ? q.r : k == 1 ? q.g : q.b); };
    for (int i = 0; i < (int)a.size(); ++i) for (int j = i; j < (int)a.size(); ++j) {
        double l = 0, d = 0; for (int k = 0; k < 3; ++k) { const double v = at(a[j], k) - at(a[i], k); l += v * v; d += v * (p[k] - at(a[i], k)); }
        const double u = l > 0 ? std::clamp(d / l, 0., 1.) : 0; double e = i == j ? 0 : 30; for (int k = 0; k < 3; ++k) { const double v = p[k] - at(a[i], k) - (at(a[j], k) - at(a[i], k)) * u; e += v * v; }
        if (e < best) { best = e; t = u; bi = i; bj = j; }
    }
    for (int k = 0; k < 3; ++k) { const double was = at(a[bi], k) + (at(a[bj], k) - at(a[bi], k)) * t, now = at(b[bi], k) + (at(b[bj], k) - at(b[bi], k)) * t; o[k] = (uint8_t)std::clamp(std::lround(p[k] + now - was), 0l, 255l); }
}
struct Mip { int w, h; std::vector<uint8_t> px; };  // colors multiplied by alpha
struct Looks { const Pic* pic; std::vector<Rgb> swaps; double paint, faded, angle; Rgb fill, fade; std::shared_ptr<const Pic> keep; std::vector<Mip> m; };
inline const std::vector<Mip>& looks_of(const Layer& l) {
    static std::vector<std::unique_ptr<Looks>> kept;
    const double paint = l.paint, faded = paint > 0 ? l.faded : 0, angle = faded > 0 ? l.angle : 0; const Rgb fill = paint > 0 ? l.fill : Rgb{}, fade = faded > 0 ? l.fade : Rgb{};
    for (size_t i = 0; i < kept.size(); ++i) { Looks& k = *kept[i]; if (k.pic == l.pic.get() && k.swaps == l.swaps && k.paint == paint && k.faded == faded && k.angle == angle && k.fill == fill && k.fade == fade) { std::rotate(kept.begin() + i, kept.begin() + i + 1, kept.end()); return kept.back()->m; } }
    auto n = std::make_unique<Looks>(Looks{l.pic.get(), l.swaps, paint, faded, angle, fill, fade, l.pic, {}}); const Pic& p = *l.pic;
    Mip a{p.w, p.h, p.px}; const bool swap = l.swaps.size() == p.colors.size() && !(l.swaps == p.colors); uint8_t last[3] = {}, got[3] = {}; bool any = false;
    const double t = angle * PI / 180, gx = -std::sin(t), gy = std::cos(t), reach = std::max((std::fabs(gx) * p.w + std::fabs(gy) * p.h) / 2, 1.);
    for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) {
        uint8_t* c = &a.px[((size_t)y * p.w + x) * 4]; if (!c[3]) { c[0] = c[1] = c[2] = 0; continue; }
        if (swap) { if (!any || memcmp(last, c, 3)) { memcpy(last, c, 3); swap_color(p.colors, l.swaps, last, got); any = true; } memcpy(c, got, 3); }
        if (paint > 0) { const double s = faded > 0 ? std::clamp((((x + .5 - p.w / 2.) * gx + (y + .5 - p.h / 2.) * gy) / reach + 1) / 2, 0., 1.) * faded / 100 : 0; const double f[3] = {fill.r + (fade.r - fill.r) * s, fill.g + (fade.g - fill.g) * s, fill.b + (fade.b - fill.b) * s}; for (int k = 0; k < 3; ++k) c[k] = (uint8_t)std::lround(c[k] + (f[k] - c[k]) * paint / 100); }
        for (int k = 0; k < 3; ++k) c[k] = (uint8_t)((c[k] * c[3] + 127) / 255);
    }
    n->m.push_back(std::move(a));
    while (std::max(n->m.back().w, n->m.back().h) > 16) {  // half as large each time
        const Mip& b = n->m.back(); Mip q{std::max(1, b.w / 2), std::max(1, b.h / 2), {}}; q.px.resize((size_t)q.w * q.h * 4);
        for (int y = 0; y < q.h; ++y) for (int x = 0; x < q.w; ++x) for (int k = 0; k < 4; ++k) { const int x1 = std::min(x * 2 + 1, b.w - 1), y1 = std::min(y * 2 + 1, b.h - 1); q.px[((size_t)y * q.w + x) * 4 + k] = (uint8_t)((b.px[((size_t)y * 2 * b.w + x * 2) * 4 + k] + b.px[((size_t)y * 2 * b.w + x1) * 4 + k] + b.px[((size_t)y1 * b.w + x * 2) * 4 + k] + b.px[((size_t)y1 * b.w + x1) * 4 + k] + 2) / 4); }
        n->m.push_back(std::move(q));
    }
    if (kept.size() > 14) kept.erase(kept.begin());
    kept.push_back(std::move(n)); return kept.back()->m;
}
// The bent picture into a rectangle of pixels (left, top, w, h): blue, green, red, alpha, multiplied.
inline void bend_picture(const Layer& l, const View& v, int left, int top, int w, int h, std::vector<uint8_t>& out) {
    out.assign((size_t)w * h * 4, 0); if (!l.pic || l.pic->w < 1) return; const auto& mips = looks_of(l);
    const auto len = [&](Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y) * v.k; };
    const double sx = l.pic->w / std::max(len(handle(l, 7), handle(l, 5)), 1.), sy = l.pic->h / std::max(len(handle(l, 4), handle(l, 6)), 1.);
    const Mip& t = mips[std::clamp((int)std::lround(std::log2(std::max(std::sqrt(sx * sy), 1e-3))), 0, (int)mips.size() - 1)];
    bool flat = !(l.bend || l.wave || l.taper); for (auto& q : l.pull) flat = flat && q == Pt{};
    const int n = flat ? 1 : 28; const double mu = .5 + 1.5 / t.w, mv = .5 + 1.5 / t.h;
    struct V { double x, y, s, t; }; std::vector<V> g((size_t)(n + 1) * (n + 1));
    for (int j = 0; j <= n; ++j) for (int i = 0; i <= n; ++i) { const double a = -mu + 2 * mu * i / n, b = -mv + 2 * mv * j / n; const Pt q = place(l, a, b); g[(size_t)j * (n + 1) + i] = {q.x * v.k + v.x - left, q.y * v.k + v.y - top, (a + .5) * t.w - .5, (b + .5) * t.h - .5}; }
    const int seen = (int)std::lround(std::clamp(l.seen, 0., 100.) * 2.56);
    const auto tri = [&](const V& a, const V& b, const V& c) {
        const double d = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y); if (std::fabs(d) < 1e-9) return;
        const int x0 = std::max(0, (int)std::floor(std::min({a.x, b.x, c.x}) - .5)), x1 = std::min(w - 1, (int)std::ceil(std::max({a.x, b.x, c.x}))), y0 = std::max(0, (int)std::floor(std::min({a.y, b.y, c.y}) - .5)), y1 = std::min(h - 1, (int)std::ceil(std::max({a.y, b.y, c.y})));
        const double e = -1e-7, ux = (c.y - a.y) / d, uy = -(c.x - a.x) / d, wx = -(b.y - a.y) / d, wy = (b.x - a.x) / d;
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
            const double px = x + .5 - a.x, py = y + .5 - a.y, u = px * ux + py * uy, q = px * wx + py * wy; if (u < e || q < e || u + q > 1 - e) continue;
            const double s = a.s + (b.s - a.s) * u + (c.s - a.s) * q, r = a.t + (b.t - a.t) * u + (c.t - a.t) * q; const int ix = (int)std::floor(s), iy = (int)std::floor(r); if (ix < -1 || iy < -1 || ix >= t.w || iy >= t.h) continue;
            const int fx = (int)((s - ix) * 256), fy = (int)((r - iy) * 256); static const uint8_t none[4] = {};
            const auto at = [&](int X, int Y) { return X >= 0 && Y >= 0 && X < t.w && Y < t.h ? &t.px[((size_t)Y * t.w + X) * 4] : none; }; const uint8_t *p = at(ix, iy), *p1 = at(ix + 1, iy), *p2 = at(ix, iy + 1), *p3 = at(ix + 1, iy + 1);
            uint8_t* o = &out[((size_t)y * w + x) * 4]; for (int k = 0; k < 4; ++k) { const int z = ((p[k] * (256 - fx) + p1[k] * fx) * (256 - fy) + (p2[k] * (256 - fx) + p3[k] * fx) * fy + 32768) >> 16; o[k == 3 ? 3 : 2 - k] = (uint8_t)(z * seen >> 8); }
        }
    };
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) { const V &a = g[(size_t)j * (n + 1) + i], &b = g[(size_t)j * (n + 1) + i + 1], &c = g[(size_t)(j + 1) * (n + 1) + i + 1], &d = g[(size_t)(j + 1) * (n + 1) + i]; tri(a, b, c); tri(a, c, d); }
}
inline void draw_picture_layer(G::Graphics& g, const Layer& l, const View& v) {
    if (!l.pic || l.seen < .5) return; std::vector<G::PointF> q; box_of(l, v, q); float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; for (auto& p : q) { x0 = min(x0, p.X); y0 = min(y0, p.Y); x1 = max(x1, p.X); y1 = max(y1, p.Y); }
    G::RectF b, c; g.GetVisibleClipBounds(&b); if (!G::RectF::Intersect(c, {x0 - 2, y0 - 2, x1 - x0 + 4, y1 - y0 + 4}, b)) return;
    const int x = (int)std::floor(c.X), y = (int)std::floor(c.Y), w = (int)std::ceil(c.GetRight()) - x, h = (int)std::ceil(c.GetBottom()) - y; if (w < 1 || h < 1) return;
    std::vector<uint8_t> px; bend_picture(l, v, x, y, w, h, px); G::Bitmap t(w, h, w * 4, PixelFormat32bppPARGB, px.data()); const auto was = g.GetInterpolationMode(); const auto half = g.GetPixelOffsetMode(); g.SetInterpolationMode(G::InterpolationModeNearestNeighbor); g.SetPixelOffsetMode(G::PixelOffsetModeHalf); g.DrawImage(&t, G::Rect(x, y, w, h), 0, 0, w, h, G::UnitPixel); g.SetInterpolationMode(was); g.SetPixelOffsetMode(half);
}
inline int picture_alpha(const Layer& l, Pt at) { std::vector<uint8_t> o; Layer a = l; a.seen = 100; bend_picture(a, {1, -at.x + .5, -at.y + .5}, 0, 0, 1, 1, o); return o[3]; }
// A hole: takes away from the picture under it (blue, green, red, alpha; not multiplied) what the layer covers.
inline void cut_out(std::vector<uint8_t>& px, int w, int h, const Layer& l, const View& v) {
    std::vector<uint8_t> m((size_t)w * h * 4, 0); Layer a = l; a.cut = false; a.solid = 100; a.faded = 0; a.glow = 0; a.fill = a.line = {255, 255, 255};
    { G::Bitmap b(w, h, w * 4, PixelFormat32bppARGB, m.data()); G::Graphics g(&b); g.SetSmoothingMode(G::SmoothingModeAntiAlias); g.SetPixelOffsetMode(G::PixelOffsetModeHalf); draw(g, a, v); }
    for (size_t i = 3; i < px.size(); i += 4) if (m[i]) px[i] = (uint8_t)((px[i] * (255 - m[i]) + 127) / 255);
}
}  // namespace layers
