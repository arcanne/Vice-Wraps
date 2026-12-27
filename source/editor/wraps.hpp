// A whole car's decals in one file: "My Decals\Wraps\<car> - <name>.vww". The decals' pictures are inside, so it keeps
// working when one of them is changed or removed.
#pragma once
#include "car3d.hpp"
#include "project.hpp"
namespace wraps {
using std::wstring; using Bytes = std::vector<uint8_t>;
struct Wrap { std::string car; wstring name; std::vector<car3d::Decal> d; int paint = 2; Rgb body{70, 20, 90}; };  // paint: 0 is the color in body
constexpr uint64_t FIRST = 0x3130575756565743ull, MAGIC = 0x3330575756565743ull;  // FIRST: from the first try-out
inline Bytes save(const Wrap& w) {
    project::Out o; o.u(MAGIC); o.bytes(Bytes(w.car.begin(), w.car.end())); o.s(w.name); o.u((uint64_t)w.paint); o.d({(double)w.body.r, (double)w.body.g, (double)w.body.b});
    std::vector<const car3d::Image*> pics; for (auto& d : w.d) if (d.img && std::find(pics.begin(), pics.end(), d.img.get()) == pics.end()) pics.push_back(d.img.get());
    o.u(pics.size()); for (auto* p : pics) o.bytes(p->file);
    o.u(w.d.size()); for (auto& d : w.d) { o.d({(double)d.side, d.x, d.y, d.w, d.h, d.turn, d.solid, (double)d.flip_x, (double)d.flip_y, (double)d.hidden, (double)d.locked, (double)(d.all + d.glass * 2), (double)d.twin, (double)d.cut, (double)d.inked, d.ink[0], d.ink[1], d.ink[2], (double)d.shape, (double)d.bold, (double)d.italic, (double)d.group, (double)d.guide, d.path_w, d.path_h, d.line, (double)d.closed}); o.s(d.title); o.s(d.text); o.s(d.font); o.u(d.path.size()); if (!d.path.empty()) o.raw(d.path.data(), d.path.size() * 4); o.u(std::find(pics.begin(), pics.end(), d.img.get()) - pics.begin()); }
    return o.b;
}
inline bool peek(const Bytes& b, std::string& car, wstring& name) { project::In i{b}; if (const uint64_t m = i.u(); m != MAGIC && m != FIRST) return false; const Bytes c = i.bytes(); car.assign(c.begin(), c.end()); name = i.s(); return i.ok && car.size() < 60; }
template <class Read> bool load(const Bytes& b, Wrap& w, Read read) {  // read: a file's bytes to an Image
    project::In i{b}; const uint64_t kind = i.u(); if (kind != MAGIC && kind != FIRST) return false; const bool all = kind == MAGIC; const Bytes c = i.bytes(); w.car.assign(c.begin(), c.end()); w.name = i.s(); w.paint = (int)std::min<uint64_t>(i.u(), 6); if (all) { const auto v = i.d(3); if (!i.ok) return false; const auto q = [](double x) { return std::clamp((int)x, 0, 255); }; w.body = Rgb{q(v[0]), q(v[1]), q(v[2])}; }
    const uint64_t np = i.u(); if (!i.ok || np > 300 || w.car.size() > 60) return false; std::vector<std::shared_ptr<const car3d::Image>> pics;
    for (uint64_t k = 0; k < np; ++k) { const Bytes f = i.bytes(); if (!i.ok) return false; pics.push_back(read(f)); if (!pics.back()) return false; }
    const uint64_t n = i.u(); if (!i.ok || n > 300) return false; w.d.clear();
    for (uint64_t k = 0; k < n; ++k) {
        const auto v = i.d(all ? 27 : 13); if (!i.ok) return false; car3d::Decal d; const auto at = [](double x, double lo, double hi) { return (float)std::clamp(x, lo, hi); };
        d.side = (int)at(v[0], 0, car3d::SIDES - 1); d.x = at(v[1], -20, 20); d.y = at(v[2], -20, 20); d.w = at(v[3], .005, 40); d.h = at(v[4], .005, 40); d.turn = at(v[5], -360, 360); d.solid = at(v[6], 0, 100);
        d.flip_x = v[7]; d.flip_y = v[8]; d.hidden = v[9]; d.locked = v[10]; d.all = (int)v[11] & 1; d.glass = (int)v[11] & 2; d.twin = (int)at(v[12], 0, 3); d.title = i.s(); if (all) { d.cut = v[13]; d.inked = v[14]; for (int q = 0; q < 3; ++q) d.ink[q] = at(v[15 + q], 0, 1); d.shape = (int)at(v[18], -1, 1000); d.bold = v[19]; d.italic = v[20]; d.group = (int)at(v[21], 0, 1e6); d.guide = v[22]; d.path_w = at(v[23], 0, 100); d.path_h = at(v[24], 0, 100); d.line = at(v[25], 0, 10); d.closed = v[26]; d.text = i.s(); d.font = i.s(); const uint64_t m = i.u(); if (m > 4000 || m % 4) return false; d.path.resize((size_t)m); if (m) i.raw(d.path.data(), (size_t)m * 4); for (float& q : d.path) if (!(std::fabs(q) < 1000)) return false; } const uint64_t p = i.u(); if (!i.ok || p >= pics.size()) return false; d.img = pics[p]; w.d.push_back(std::move(d));
    }
    return i.ok;
}
}  // namespace wraps
