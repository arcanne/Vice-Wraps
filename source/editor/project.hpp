#pragma once
// A decal with everything still changeable, in one file: "My Stickers\Editable\<name>.vwd".
// It holds the check number of the PNG that was made of it. When that PNG was changed by something else, the file isn't used.
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
namespace project {
using std::wstring; using Bytes = std::vector<uint8_t>;
struct State { int w = 0, h = 0; Bytes from, px; bool had_checker = false, was_clear = false, plain = false; Rgb back; bool blank = false; double edge = 0; Rgb edge_color; Adjust adj; std::vector<layers::Layer> lay; wstring name; };
inline uint64_t check(const Bytes& b) { uint64_t h = 1469598103934665603ull; for (uint8_t c : b) h = (h ^ c) * 1099511628211ull; return h; }
struct Out {
    Bytes b;
    void raw(const void* p, size_t n) { const auto* q = (const uint8_t*)p; b.insert(b.end(), q, q + n); }
    void u(uint64_t v) { raw(&v, 8); }
    void d(std::initializer_list<double> l) { u(l.size()); for (double v : l) raw(&v, 8); }
    void s(const wstring& v) { u(v.size()); raw(v.data(), v.size() * 2); }
    void bytes(const Bytes& v) { u(v.size()); raw(v.data(), v.size()); }
};
struct In {
    const Bytes& b; size_t at = 0; bool ok = true;
    bool raw(void* p, size_t n) { if (!ok || n > b.size() - at) return ok = false; if (n) memcpy(p, &b[at], n); at += n; return true; }
    uint64_t u() { uint64_t v = 0; raw(&v, 8); return v; }
    std::vector<double> d(size_t least) { const uint64_t n = u(); if (n > 1000) ok = false; std::vector<double> v(ok ? (size_t)n : 0); for (double& x : v) { raw(&x, 8); if (!(std::fabs(x) < 1e9)) ok = false; } if (v.size() < least) { ok = false; v.resize(least); } return v; }
    wstring s() { const uint64_t n = u(); if (n > 4000) ok = false; wstring v(ok ? (size_t)n : 0, 0); raw(v.data(), v.size() * 2); return v; }
    Bytes bytes() { const uint64_t n = u(); if (n > b.size() - at) ok = false; Bytes v(ok ? (size_t)n : 0); raw(v.data(), v.size()); return v; }
};
constexpr uint64_t MAGIC = 0x31304457565F4349ull;
template <class Enc> Bytes save(const State& s, uint64_t png_check, Enc enc) {  // enc: pixels to a PNG
    Out o; o.u(MAGIC); o.u(png_check); o.s(s.name);
    o.d({(double)s.w, (double)s.h, (double)s.had_checker, (double)s.was_clear, (double)s.plain, (double)s.back.r, (double)s.back.g, (double)s.back.b, (double)s.blank, s.edge, (double)s.edge_color.r, (double)s.edge_color.g, (double)s.edge_color.b});
    const Adjust& a = s.adj; o.d({a.solid, a.hue, a.vivid, a.light, a.contrast, a.sharp, a.over, a.angle, a.middle, (double)a.from.r, (double)a.from.g, (double)a.from.b, (double)a.to.r, (double)a.to.g, (double)a.to.b, (double)a.round, (double)a.shaded});
    if (s.blank) { o.bytes({}); o.bytes({}); } else { o.bytes(enc(s.from, s.w, s.h)); o.bytes(s.px == s.from ? Bytes{} : enc(s.px, s.w, s.h)); }
    std::vector<const layers::Pic*> pics; for (auto& l : s.lay) if (l.pic && std::find(pics.begin(), pics.end(), l.pic.get()) == pics.end()) pics.push_back(l.pic.get());
    o.u(pics.size()); for (auto* p : pics) o.bytes(enc(p->px, p->w, p->h));
    o.u(s.lay.size());
    for (auto& l : s.lay) {
        o.d({(double)l.kind, l.x, l.y, l.w, l.h, l.turn, l.bend, l.wave, l.taper, l.slant, l.pull[0].x, l.pull[0].y, l.pull[1].x, l.pull[1].y, l.pull[2].x, l.pull[2].y, l.pull[3].x, l.pull[3].y, (double)l.flip_x, (double)l.flip_y,
             (double)l.fill.r, (double)l.fill.g, (double)l.fill.b, (double)l.fade.r, (double)l.fade.g, (double)l.fade.b, (double)l.line.r, (double)l.line.g, (double)l.line.b, l.solid, l.faded, l.width, l.seen, l.angle, l.glow, (double)l.bold, (double)l.italic, (double)l.hidden, (double)l.locked, (double)l.cut, l.paint});
        o.s(l.text); o.s(l.font); o.s(l.title); o.u(l.pic ? std::find(pics.begin(), pics.end(), l.pic.get()) - pics.begin() + 1 : 0);
        o.u(l.swaps.size()); for (auto& c : l.swaps) o.d({(double)c.r, (double)c.g, (double)c.b});
    }
    return o.b;
}
inline bool peek(const Bytes& b, uint64_t& png_check) { In i{b}; if (i.u() != MAGIC) return false; png_check = i.u(); return i.ok; }
template <class Dec> bool load(const Bytes& b, State& s, Dec dec) {  // dec: a PNG to pixels
    In i{b}; if (i.u() != MAGIC) return false; i.u(); s.name = i.s();
    const auto rgb = [](double r, double g, double q) { return Rgb{std::clamp((int)r, 0, 255), std::clamp((int)g, 0, 255), std::clamp((int)q, 0, 255)}; };
    auto d = i.d(13); s.w = (int)d[0]; s.h = (int)d[1]; if (s.w < 1 || s.h < 1 || s.w > 4096 || s.h > 4096) return false; s.had_checker = d[2]; s.was_clear = d[3]; s.plain = d[4]; s.back = rgb(d[5], d[6], d[7]); s.blank = d[8]; s.edge = d[9]; s.edge_color = rgb(d[10], d[11], d[12]);
    d = i.d(17); Adjust& a = s.adj; a.solid = d[0]; a.hue = d[1]; a.vivid = d[2]; a.light = d[3]; a.contrast = d[4]; a.sharp = d[5]; a.over = d[6]; a.angle = d[7]; a.middle = d[8]; a.from = rgb(d[9], d[10], d[11]); a.to = rgb(d[12], d[13], d[14]); a.round = d[15]; a.shaded = d[16];
    const Bytes f = i.bytes(), p = i.bytes(); if (!i.ok) return false; int w, h;
    if (s.blank) s.from = s.px = Bytes((size_t)s.w * s.h * 4, 0);
    else { if (!dec(f, s.from, w, h) || w != s.w || h != s.h) return false; if (p.empty()) s.px = s.from; else if (!dec(p, s.px, w, h) || w != s.w || h != s.h) return false; }
    std::vector<std::shared_ptr<const layers::Pic>> pics; const uint64_t np = i.u(); if (!i.ok || np > 500) return false;
    for (uint64_t k = 0; k < np; ++k) { auto q = std::make_shared<layers::Pic>(); const Bytes c = i.bytes(); if (!i.ok || !dec(c, q->px, q->w, q->h)) return false; layers::main_colors(*q); pics.push_back(q); }
    const uint64_t n = i.u(); if (!i.ok || n > 2000) return false;
    for (uint64_t k = 0; k < n; ++k) {
        layers::Layer l; d = i.d(41); if (!i.ok) return false; l.kind = (int)d[0]; if (!((l.kind >= 0 && l.kind < layers::SHAPES) || l.kind == layers::WORDS || l.kind == layers::PICTURE)) return false;
        l.x = d[1]; l.y = d[2]; l.w = std::max(d[3], .01); l.h = std::max(d[4], .01); l.turn = d[5]; l.bend = d[6]; l.wave = d[7]; l.taper = d[8]; l.slant = d[9]; for (int q = 0; q < 4; ++q) l.pull[q] = {d[10 + q * 2], d[11 + q * 2]}; l.flip_x = d[18]; l.flip_y = d[19];
        l.fill = rgb(d[20], d[21], d[22]); l.fade = rgb(d[23], d[24], d[25]); l.line = rgb(d[26], d[27], d[28]); l.solid = d[29]; l.faded = d[30]; l.width = d[31]; l.seen = d[32]; l.angle = d[33]; l.glow = d[34]; l.bold = d[35]; l.italic = d[36]; l.hidden = d[37]; l.locked = d[38]; l.cut = d[39]; l.paint = d[40];
        l.text = i.s(); l.font = i.s(); l.title = i.s(); const uint64_t q = i.u(); if (q > pics.size() || (l.kind == layers::PICTURE) != (q > 0)) return false; if (q) l.pic = pics[(size_t)q - 1];
        const uint64_t c = i.u(); if (c > 16) return false; for (uint64_t z = 0; z < c; ++z) { d = i.d(3); l.swaps.push_back(rgb(d[0], d[1], d[2])); } if (!i.ok) return false; if (l.pic && l.swaps.size() != l.pic->colors.size()) l.swaps = l.pic->colors;
        s.lay.push_back(std::move(l));
    }
    return i.ok;
}
}  // namespace project
