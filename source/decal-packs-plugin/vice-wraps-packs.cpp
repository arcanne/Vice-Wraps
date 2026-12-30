// The decal packs in the Decals menu of Vice Wraps (VISE, offline story mode). Files only: nothing here touches the game, and
// nothing goes online. The menu is scripts/decal_test.luau.
// "Decal Packs\\<pack>\\*.png": picking one copies it into "My Decals", where Vice Wraps.exe finds it.
#include <vise.hpp>
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <gdiplus.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace fs = std::filesystem;
using std::string; using std::wstring; using Bytes = std::vector<uint8_t>;
const vise_host_api_v1* host = nullptr;
fs::path home;  // the folder that has plugins, scripts and My Decals

// ---- words ----
string narrow(const wstring& w) { string o((size_t)WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), o.data(), (int)o.size(), nullptr, nullptr); return o; }
wstring low(wstring s) { CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }  // the way Vice Wraps does it: ids are made of it
bool only(const string& s, const char* these) { return !s.empty() && s.find_first_not_of(these) == string::npos; }
wstring clean(const wstring& s, size_t most = 60) {  // only what a file name can have, as Vice Wraps does it
    wstring o; for (wchar_t c : s) if (c >= 32 && !wcschr(L"<>:\"/\\|?*", c) && o.size() < most) o += c;
    while (!o.empty() && (o.back() == L' ' || o.back() == L'.')) o.pop_back();
    while (!o.empty() && o[0] == L' ') o.erase(0, 1);
    for (auto n : {L"con", L"prn", L"aux", L"nul"}) if (low(o) == n) o += L" decal";
    return o;
}
string quoted(const string& t) { string o; for (char c : t) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char)c >= 32) o += c; } return o; }

// ---- files ----
bool slurp(const fs::path& f, Bytes& b, size_t most = 60u << 20) {
    std::error_code e; const auto n = fs::file_size(f, e); if (e || n > most) return false;
    std::ifstream i(f, std::ios::binary); b.resize((size_t)n); return (n == 0 || i.read((char*)b.data(), (std::streamsize)n)) && i;
}
bool write_all(const fs::path& to, const Bytes& b) {  // whole or not at all
    std::error_code e; const fs::path half = fs::path(to).concat(L".tmp"); { std::ofstream o(half, std::ios::binary); o.write((const char*)b.data(), (std::streamsize)b.size()); if (!o) { o.close(); fs::remove(half, e); return false; } }
    fs::rename(half, to, e); if (e) { std::error_code e2; fs::remove(half, e2); } return !e;
}
bool same_file(const fs::path& a, const fs::path& b) { std::error_code e, e2; const auto n = fs::file_size(a, e), m = fs::file_size(b, e2); if (e || e2 || n != m) return false; Bytes x, y; return slurp(a, x) && slurp(b, y) && x == y; }
bool picture(const fs::path& f) { const wstring x = low(f.extension().wstring()); return x == L".png" || x == L".jpg" || x == L".jpeg" || x == L".bmp"; }
fs::path decals() { std::error_code e; const fs::path now = home / L"My Decals", old = home / L"My Stickers"; return !fs::exists(now, e) && fs::is_directory(old, e) ? old : now; }
fs::path thumbs() { return home / L"scripts" / L"vice_packs"; }
uint64_t mix(const void* p, size_t n, uint64_t h = 14695981039346656037ull) { for (size_t i = 0; i < n; ++i) h = (h ^ ((const uint8_t*)p)[i]) * 1099511628211ull; return h; }
bool png_size(const Bytes& b, uint32_t& w, uint32_t& h) { static const uint8_t M[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}; if (b.size() < 33 || memcmp(b.data(), M, 8) || memcmp(&b[12], "IHDR", 4)) return false; const auto q = [&](size_t i) { return (uint32_t)b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3]; }; w = q(16); h = q(20); return w && h; }

// ---- to the menu: made on the worker, sent in the game's own time ----
std::mutex out_lock; std::deque<string> out;
void tell(const string& json) { std::lock_guard<std::mutex> g(out_lock); out.push_back(json); }
string str(const char* k, const string& v) { return string(",\"") + k + "\":\"" + quoted(v) + "\""; }
string num(const char* k, long long v) { return string(",\"") + k + "\":" + std::to_string(v); }
string yes(const char* k, bool v) { return string(",\"") + k + "\":" + (v ? "true" : "false"); }
void log(const string& t) { const string s = "vice-wraps-packs: " + t; host->log(host->ctx, VISE_LOG_INFO, {s.data(), s.size()}); }
std::atomic<bool> stop{false};

// ---- decal packs ----
struct Decal { fs::path file; string pic; double ratio = 1; }; struct Pack { fs::path at; string name, by; std::vector<Decal> d; }; std::vector<Pack> packs;  // the worker's
fs::path there(const Pack& p, const Decal& d) {  // where it is in My Decals. Empty: it isn't
    for (const fs::path& f : {decals() / d.file.filename(), decals() / (d.file.stem().wstring() + L" (" + clean(p.at.filename().wstring()) + L")" + d.file.extension().wstring())}) if (same_file(f, d.file)) return f; return {};
}
CLSID png_kind() { return {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}}; }
bool small_picture(Decal& d) {  // a small one that the menu can draw; made once
    std::error_code e, e2; const auto t = fs::last_write_time(d.file, e).time_since_epoch().count(); const auto n = fs::file_size(d.file, e2); if (e || e2) return false;
    const wstring p = d.file.wstring(); uint64_t h = mix(p.data(), p.size() * 2); h = mix(&t, sizeof t, h); h = mix(&n, sizeof n, h); char b[40]; snprintf(b, sizeof b, "d_%016llx.png", (unsigned long long)h);
    const fs::path to = thumbs() / b; Bytes f; uint32_t w = 0, q = 0; if (slurp(to, f, 4 << 20) && png_size(f, w, q)) { d.pic = b; d.ratio = (double)w / q; return true; }
    Gdiplus::Bitmap in(p.c_str()); if (in.GetLastStatus() != Gdiplus::Ok || !in.GetWidth() || !in.GetHeight() || in.GetWidth() > 8192 || in.GetHeight() > 8192) return false;
    const double k = std::min({1., 360. / in.GetWidth(), 200. / in.GetHeight()}); const int sw = std::max(1, (int)(in.GetWidth() * k)), sh = std::max(1, (int)(in.GetHeight() * k));
    Gdiplus::Bitmap o(sw, sh, PixelFormat32bppARGB); { Gdiplus::Graphics g(&o); g.Clear(Gdiplus::Color(0, 0, 0, 0)); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality); Gdiplus::ImageAttributes a; a.SetWrapMode(Gdiplus::WrapModeTileFlipXY); g.DrawImage(&in, Gdiplus::Rect(0, 0, sw, sh), 0, 0, (int)in.GetWidth(), (int)in.GetHeight(), Gdiplus::UnitPixel, &a); }
    fs::create_directories(to.parent_path(), e); const CLSID c = png_kind(); const fs::path half = fs::path(to).concat(L".tmp"); if (o.Save(half.c_str(), &c, nullptr) != Gdiplus::Ok) return false; fs::rename(half, to, e); d.pic = b; d.ratio = (double)sw / sh; return !e;
}
void tell_pack(size_t k) {
    const Pack& p = packs[k]; int have = 0; for (size_t i = 0; i < p.d.size(); ++i) { const bool h = !there(p, p.d[i]).empty(); have += h; char r[24]; snprintf(r, sizeof r, "%.4f", p.d[i].ratio); tell("{\"kind\":\"decal\"" + num("pack", k + 1) + num("i", i + 1) + num("n", p.d.size()) + str("name", narrow(p.d[i].file.stem().wstring())) + str("pic", p.d[i].pic) + ",\"ratio\":" + r + yes("have", h) + "}"); }
    tell("{\"kind\":\"pack\"" + num("i", k + 1) + num("n", packs.size()) + str("name", p.name) + str("by", p.by) + num("count", p.d.size()) + num("have", have) + "}");
}
void list_packs() {
    std::error_code e; packs.clear(); std::vector<fs::path> dirs; for (auto& f : fs::directory_iterator(home / L"Decal Packs", e)) if (std::error_code e2; f.is_directory(e2)) dirs.push_back(f.path()); std::sort(dirs.begin(), dirs.end()); if (dirs.size() > 60) dirs.resize(60);
    std::vector<string> used; for (auto& at : dirs) {
        Pack p; p.at = at; p.name = narrow(at.filename().wstring()); std::ifstream t(at / L"pack.txt", std::ios::binary); for (string l; std::getline(t, l) && l.size() < 400;) { while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); if (l.rfind("by = ", 0) == 0) p.by = l.substr(5, 40); if (l.rfind("name = ", 0) == 0 && l.size() > 7) p.name = l.substr(7, 40); }
        std::vector<fs::path> v; std::error_code e2; for (auto& f : fs::directory_iterator(at, e2)) if (picture(f.path())) v.push_back(f.path()); std::sort(v.begin(), v.end()); if (v.size() > 200) v.resize(200);
        for (auto& f : v) { if (stop) return; Decal d; d.file = f; if (small_picture(d)) { used.push_back(d.pic); p.d.push_back(d); } } if (!p.d.empty()) packs.push_back(p);
    }
    std::vector<fs::path> gone; for (auto& f : fs::directory_iterator(thumbs(), e)) { const string n = narrow(f.path().filename().wstring()); if (n.rfind("d_", 0) == 0 && std::find(used.begin(), used.end(), n) == used.end()) gone.push_back(f.path()); } for (auto& f : gone) fs::remove(f, e);
    if (packs.empty()) tell("{\"kind\":\"pack\",\"i\":0,\"n\":0}"); for (size_t k = 0; k < packs.size(); ++k) tell_pack(k);
}
bool add(const Pack& p, const Decal& d) {
    if (!there(p, d).empty()) return true; std::error_code e; fs::create_directories(decals(), e); fs::path to = decals() / d.file.filename(); if (fs::exists(to, e)) to = decals() / (d.file.stem().wstring() + L" (" + clean(p.at.filename().wstring()) + L")" + d.file.extension().wstring()); if (fs::exists(to, e)) return false;
    Bytes b; return slurp(d.file, b) && write_all(to, b);
}
// The number Vice Wraps.exe gives a picture in My Decals: made of its name.
string id_of(const fs::path& f) { uint32_t h = 2166136261u; for (wchar_t c : low(f.stem().wstring())) h = (h ^ (uint32_t)c) * 16777619u; char o[12]; snprintf(o, sizeof o, "%07x", h >> 4); return o; }
void pick(size_t k, size_t i) {
    if (k < 1 || k > packs.size() || i < 1 || i > packs[k - 1].d.size()) { tell("{\"kind\":\"added\",\"ok\":false}"); return; }
    const Pack& p = packs[k - 1]; const Decal& d = p.d[i - 1]; const bool ok = add(p, d); if (ok) tell_pack(k - 1); else log("couldn't copy into My Decals");
    tell(string("{\"kind\":\"added\"") + yes("ok", ok) + str("id", ok ? id_of(there(p, d)) : "") + "}");
}

// ---- flipped and colored decals ----
// Vice Wraps.exe keeps whether a decal is flipped and the one color it is painted in, but an order to paint can't say either. So for a decal
// that is on a wrap already it is written into the wrap's file right before. A gradient, or a color that keeps the picture's light and
// dark, becomes a picture of its own in there. A new decal is painted from a copy in My Decals, which goes away again when it is on the
// wrap: wraps have their pictures inside. What a picture was before is kept in scripts\\vice_packs ("o_..."), to go back to.
using Bmp = std::unique_ptr<Gdiplus::Bitmap>;
struct Look {  // as text: which kind, two colors, 1 to keep the picture's light and dark, and which way in degrees
    int kind = 0, angle = 0; uint32_t a = 0, b = 0; bool keep = false;  // 0 as it is, 1 one color, 2 from one to the other, 3 from the middle out
    static bool read(const string& t, Look& o) {
        if (t.size() != 17 || !only(t, "0123456789abcdef") || t[0] > '3' || t[13] > '1' || !only(t.substr(14), "0123456789")) return false;
        o.kind = t[0] - '0'; o.a = (uint32_t)strtoul(t.substr(1, 6).c_str(), nullptr, 16); o.b = (uint32_t)strtoul(t.substr(7, 6).c_str(), nullptr, 16); o.keep = t[13] == '1'; o.angle = atoi(t.c_str() + 14) % 360; return true;
    }
    string text() const { char o[24]; snprintf(o, sizeof o, "%d%06x%06x%d%03d", kind, a & 0xFFFFFF, b & 0xFFFFFF, (int)keep, angle); return o; }
    Look flipped(int how) const { Look o = *this; if (how & 1) o.angle = (540 - o.angle) % 360; if (how & 2) o.angle = (360 - o.angle) % 360; return o; }  // the same on a picture that was flipped
};
void color(std::vector<uint32_t>& p, int w, int h, const Look& k) {  // dots: alpha, red, green, blue
    if (!k.kind || p.empty()) return; int x0 = w, y0 = h, x1 = -1, y1 = -1, most = 255; for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (p[(size_t)y * w + x] >> 24 > 8) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } if (x1 < 0) return;
    const auto light = [](uint32_t c) { return (int)((c >> 16 & 255) * 77 + (c >> 8 & 255) * 150 + (c & 255) * 29) >> 8; };
    if (k.keep) { size_t many[256] = {}, all = 0; for (uint32_t c : p) if (c >> 24 > 127) { ++many[light(c)]; ++all; } size_t over = 0; for (most = 255; most > 1; --most) if ((over += many[most]) * 50 > all) break; }  // the lightest of it is the color itself
    const double cx = (x0 + x1) / 2., cy = (y0 + y1) / 2., hw = std::max(.5, (x1 - x0) / 2.), hh = std::max(.5, (y1 - y0) / 2.), t = k.angle * 3.14159265358979 / 180, c = cos(t), n = sin(t), far_ = std::max(1e-6, hw * std::fabs(c) + hh * std::fabs(n)); const double A[3] = {(double)(k.a >> 16 & 255), (double)(k.a >> 8 & 255), (double)(k.a & 255)}, B[3] = {(double)(k.b >> 16 & 255), (double)(k.b >> 8 & 255), (double)(k.b & 255)};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        uint32_t& q = p[(size_t)y * w + x]; if (!(q >> 24)) continue; double m = k.kind == 2 ? ((x - cx) * c + (y - cy) * n) / far_ / 2 + .5 : k.kind == 3 ? std::sqrt((x - cx) * (x - cx) / hw / hw + (y - cy) * (y - cy) / hh / hh) : 0; m = std::clamp(m, 0., 1.);
        const double l = k.keep ? std::min(1., (double)light(q) / most) : 1, soft = k.kind > 1 ? ((x * 2 + y * 3 + (y & 1)) % 4 - 1.5) / 4 : 0; uint32_t o = q >> 24; for (int i = 0; i < 3; ++i) o = o << 8 | (uint32_t)std::clamp((int)std::lround((A[i] + (B[i] - A[i]) * m) * l + soft), 0, 255); q = o;  // soft: no steps in a slow gradient
    }
}
Bmp open_picture(const Bytes& f) {
    if (f.empty()) return nullptr; HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, f.size()); if (!g) return nullptr; memcpy(GlobalLock(g), f.data(), f.size()); GlobalUnlock(g); IStream* st = nullptr; if (CreateStreamOnHGlobal(g, TRUE, &st) != S_OK) { GlobalFree(g); return nullptr; } std::unique_ptr<IStream, void (*)(IStream*)> keep(st, [](IStream* x) { x->Release(); });
    Gdiplus::Bitmap in(st); if (in.GetLastStatus() != Gdiplus::Ok || !in.GetWidth() || !in.GetHeight() || in.GetWidth() > 16384 || in.GetHeight() > 16384) return nullptr; Bmp o(in.Clone(0, 0, (int)in.GetWidth(), (int)in.GetHeight(), PixelFormat32bppARGB)); if (!o || o->GetLastStatus() != Gdiplus::Ok) return nullptr;
    std::vector<uint32_t> p; const int w = (int)o->GetWidth(), h = (int)o->GetHeight(); Bmp own(new Gdiplus::Bitmap(w, h, PixelFormat32bppARGB)); Gdiplus::BitmapData a, b; Gdiplus::Rect all(0, 0, w, h); if (o->LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &a) != Gdiplus::Ok) return nullptr; const bool ok = own->LockBits(&all, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &b) == Gdiplus::Ok;
    if (ok) { for (int y = 0; y < h; ++y) memcpy((uint8_t*)b.Scan0 + (ptrdiff_t)y * b.Stride, (uint8_t*)a.Scan0 + (ptrdiff_t)y * a.Stride, (size_t)w * 4); own->UnlockBits(&b); } o->UnlockBits(&a); return ok ? std::move(own) : nullptr;  // it doesn't need the file's bytes anymore
}
bool dots(Gdiplus::Bitmap& o, std::vector<uint32_t>& p, bool back) {  // out of the picture, or back into it
    const int w = (int)o.GetWidth(), h = (int)o.GetHeight(); Gdiplus::BitmapData d; Gdiplus::Rect all(0, 0, w, h); if (o.LockBits(&all, back ? Gdiplus::ImageLockModeWrite : Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d) != Gdiplus::Ok) return false; if (!back) p.resize((size_t)w * h); for (int y = 0; y < h; ++y) { void* r = (uint8_t*)d.Scan0 + (ptrdiff_t)y * d.Stride; if (back) memcpy(r, &p[(size_t)y * w], (size_t)w * 4); else memcpy(&p[(size_t)y * w], r, (size_t)w * 4); } o.UnlockBits(&d); return true;
}
bool paint_look(Gdiplus::Bitmap& o, const Look& k) { std::vector<uint32_t> p; if (!k.kind) return true; if (!dots(o, p, false)) return false; color(p, (int)o.GetWidth(), (int)o.GetHeight(), k); return dots(o, p, true); }
void turn(Gdiplus::Bitmap& o, int how) { if (how) o.RotateFlip(how == 1 ? Gdiplus::RotateNoneFlipX : how == 2 ? Gdiplus::RotateNoneFlipY : Gdiplus::RotateNoneFlipXY); }
bool save_png(Gdiplus::Bitmap& o, const fs::path& to) { std::error_code e; const CLSID c = png_kind(); const fs::path half = fs::path(to).concat(L".tmp"); if (o.Save(half.c_str(), &c, nullptr) != Gdiplus::Ok) { fs::remove(half, e); return false; } fs::rename(half, to, e); if (e) { std::error_code e2; fs::remove(half, e2); } return !e; }

// What a colored picture was before: "o_<number of the colored one>_<how it was colored>.png"
bool before(const Bytes& now, Bytes& f, Look& k) {
    char b[24]; snprintf(b, sizeof b, "o_%016llx_", (unsigned long long)mix(now.data(), now.size())); std::error_code e; for (auto& q : fs::directory_iterator(thumbs(), e)) { const string n = narrow(q.path().filename().wstring()); if (n.rfind(b, 0) == 0 && n.size() == 19 + 17 + 4 && Look::read(n.substr(19, 17), k) && slurp(q.path(), f)) return true; } return false;
}
bool remember(const Bytes& now, const Bytes& was, const Look& k) { char b[60]; snprintf(b, sizeof b, "o_%016llx_%s.png", (unsigned long long)mix(now.data(), now.size()), k.text().c_str()); std::error_code e; fs::create_directories(thumbs(), e); return fs::exists(thumbs() / b, e) || write_all(thumbs() / b, was); }

// A wrap's file, and where in it everything is.
struct Vww {
    struct One { size_t at, pic_at; uint64_t k, pic; wstring title; }; Bytes b; bool all = false, ok = true; size_t at = 0, pics_at = 0, pics_end = 0; std::vector<std::pair<size_t, size_t>> pics; std::vector<One> d;
    uint64_t u() { uint64_t v = 0; if (!ok || b.size() - at < 8) { ok = false; return 0; } memcpy(&v, &b[at], 8); at += 8; return v; }
    void skip(uint64_t n) { if (!ok || n > b.size() - at) ok = false; else at += (size_t)n; }
    wstring text() { const uint64_t n = u(); wstring t; if (n > 4000) ok = false; if (ok && n && n * 2 <= b.size() - at) { t.resize((size_t)n); memcpy(t.data(), &b[at], (size_t)n * 2); } skip(n * 2); return t; }
    bool open(const fs::path& f) {
        if (!slurp(f, b, 400u << 20)) return false; const uint64_t kind = u(); all = kind == 0x3330575756565743ull; if (!all && kind != 0x3130575756565743ull) return false; skip(u()); text(); u(); if (all) { const uint64_t n = u(); if (n > 1000) return false; skip(n * 8); }
        pics_at = at; const uint64_t n = u(); if (!ok || n > 300) return false; for (uint64_t i = 0; ok && i < n; ++i) { const uint64_t m = u(); pics.push_back({at, (size_t)m}); skip(m); } pics_end = at; const uint64_t m = u(); if (!ok || m > 300) return false;
        for (uint64_t i = 0; ok && i < m; ++i) { One o; o.k = u(); if (!ok || o.k < 13 || o.k > 1000) return false; o.at = at; skip(o.k * 8); o.title = text(); if (all) { text(); text(); skip(u() * 4); } o.pic_at = at; o.pic = u(); if (o.pic >= pics.size()) ok = false; d.push_back(o); } return ok && at == b.size();
    }
    double get(size_t i, int n) const { double v = 0; if ((uint64_t)n < d[i].k) memcpy(&v, &b[d[i].at + n * 8], 8); return v; }
    void set(size_t i, int n, double v) { if ((uint64_t)n < d[i].k) memcpy(&b[d[i].at + n * 8], &v, 8); }
    Bytes picture(size_t i) const { const auto& p = pics[(size_t)d[i].pic]; return {b.begin() + p.first, b.begin() + p.first + p.second}; }
    bool inks(size_t i) const { return d[i].k >= 18; }  // whether it can say one color
    bool inked(size_t i, Look& k) const { if (!inks(i) || get(i, 14) == 0) return false; k = {}; k.kind = 1; for (int c = 0; c < 3; ++c) k.a = k.a << 8 | (uint32_t)std::clamp((int)(get(i, 15 + c) * 255 + .5), 0, 255); return true; }
};
string stamp_of(const fs::path& f) { std::error_code e, e2; const auto n = fs::file_size(f, e); const auto t = fs::last_write_time(f, e2); char o[60]; snprintf(o, sizeof o, "18-%llx-%llx", (unsigned long long)n, (unsigned long long)t.time_since_epoch().count()); return e || e2 ? "" : o; }  // the way Vice Wraps.exe does it
fs::path wrap_with(const string& id) { std::error_code e; if (id != "new") for (auto& q : fs::directory_iterator(decals() / L"Wraps", e)) if (low(q.path().extension().wstring()) == L".vww" && id_of(q.path()) == id) return q.path(); return {}; }
struct Change { int which, how; bool turned = false, colored = false; Look look; };
bool change_wrap(const fs::path& f, const std::vector<Change>& want) {  // its date stays: the program sees a new size only if a picture changed
    Vww v; if (!v.open(f)) return false; std::vector<Bytes> more; std::vector<uint64_t> pic; for (auto& o : v.d) pic.push_back(o.pic); const size_t old = v.pics.size();
    for (auto& c : want) {
        if (c.which < 0 || (size_t)c.which >= v.d.size()) return false; const size_t i = (size_t)c.which; if (c.turned) { v.set(i, 7, c.how & 1); v.set(i, 8, c.how >> 1 & 1); } if (!c.colored) continue;
        const Bytes now = v.picture(i); Bytes was; Look k; const bool had = before(now, was, k); if (!had) was = now; const Look& l = c.look; if (l.kind == 1 && !l.keep && v.inks(i)) { v.set(i, 14, 1); for (int q = 0; q < 3; ++q) v.set(i, 15 + q, (l.a >> (16 - q * 8) & 255) / 255.); continue; }
        v.set(i, 14, 0); if (!l.kind && !had) continue; Bytes to = was; if (l.kind) { const Bmp o = open_picture(was); const fs::path t = thumbs() / L"now.png"; std::error_code e; fs::create_directories(thumbs(), e); if (!o || !paint_look(*o, l) || !save_png(*o, t) || !slurp(t, to)) return false; fs::remove(t, e); if (!remember(to, was, l)) return false; }
        size_t at = 0; while (at < more.size() && more[at] != to) ++at; if (at == more.size()) more.push_back(std::move(to)); pic[i] = old + at;
    }
    Bytes out = v.b;
    if (!more.empty()) {  // only the pictures something still uses
        std::vector<uint64_t> used; for (uint64_t& p : pic) { size_t k = 0; while (k < used.size() && used[k] != p) ++k; if (k == used.size()) used.push_back(p); p = k; } for (size_t i = 0; i < pic.size(); ++i) memcpy(&v.b[v.d[i].pic_at], &pic[i], 8);
        out.assign(v.b.begin(), v.b.begin() + v.pics_at); const auto put = [&](uint64_t n) { out.insert(out.end(), (uint8_t*)&n, (uint8_t*)&n + 8); }; put(used.size()); for (uint64_t p : used) { if (p < old) { put(v.pics[p].second); out.insert(out.end(), v.b.begin() + v.pics[p].first, v.b.begin() + v.pics[p].first + v.pics[p].second); } else { const Bytes& q = more[p - old]; put(q.size()); out.insert(out.end(), q.begin(), q.end()); } } out.insert(out.end(), v.b.begin() + v.pics_end, v.b.end());
    }
    std::error_code e; const auto t = fs::last_write_time(f, e); if (e || !write_all(f, out)) return false; fs::last_write_time(f, t, e); return !e;
}
std::vector<fs::path> copies;
string copied(const Bytes& was, const wstring& title, const wchar_t* what, int how, const Look& look) {  // a picture in My Decals, flipped and colored. Its key
    const Bmp o = open_picture(was); if (!o) return ""; turn(*o, how); wstring name = title; for (const wchar_t* end : {L" (copy", L" (flipped", L" (color"}) if (const size_t k = name.rfind(end); k != wstring::npos && k && name.back() == L')') name.resize(k); name = clean(name, 50); if (name.empty()) name = L"Decal";
    std::error_code e; fs::create_directories(decals(), e); fs::create_directories(thumbs(), e); Bytes plain; const fs::path t = thumbs() / L"now.png"; if (look.kind) { if (how) { if (!save_png(*o, t) || !slurp(t, plain)) return ""; fs::remove(t, e); } else plain = was; if (!paint_look(*o, look.flipped(how))) return ""; }
    fs::path to; for (int i = 1; i < 300; ++i) { to = decals() / (name + L" (" + what + (i > 1 ? L" " + std::to_wstring(i) : L"") + L").png"); if (!fs::exists(to, e)) break; } if (!save_png(*o, to)) return ""; copies.push_back(to); if (Bytes now; look.kind && slurp(to, now)) remember(now, plain, look.flipped(how)); return id_of(to);
}
fs::path decal_with(const string& key) { std::error_code e; for (auto& f : fs::directory_iterator(decals(), e)) if (picture(f.path()) && id_of(f.path()) == key) return f.path(); return {}; }
string new_one(const string& key, int how, const Look& look) { const fs::path f = decal_with(key); Bytes b; return !f.empty() && slurp(f, b) ? copied(b, f.stem().wstring(), look.kind ? L"color" : L"flipped", how, look) : ""; }
// A copy of a decal that is on a wrap already: its picture is only inside the wrap's file. look: none for the way it looks there
string copy_of(const Vww& v, int which, int how, const Look* look) {
    if (which < 0 || (size_t)which >= v.d.size()) return ""; const size_t i = (size_t)which; const Bytes now = v.picture(i); Bytes was; Look k, ink; if (!before(now, was, k)) { was = now; k = {}; } if (v.inked(i, ink)) k = ink; return copied(was, v.d[i].title, L"copy", how, look ? *look : k);
}
void drop_copies() { std::error_code e; for (auto& f : copies) fs::remove(f, e); copies.clear(); }
string more_flips; struct { string id, was, now; } mine;  // mine: the last file this changed, to know it again
// "flip <wrap or new> <stamp or -> <op> <which> <flip> <look or -> ...". m: flip one that is on it, t: color one, a: a new one, c: a copy of one
// that is on it. flip: 1 left and right, 2 upside down. Long ones come in parts, "flipmore" first.
void flip(const string& s) {
    drop_copies(); std::istringstream i(s); string word, id, stamp, op, what, look; int how = 0; i >> word >> id >> stamp; string rest; std::getline(i, rest); std::istringstream q(more_flips + rest); more_flips.clear(); std::vector<Change> on; std::vector<string> keys(1); bool ok = true, known = true; const fs::path f = wrap_with(id); Vww v; bool open = false;
    if (id != "new") { const string now = f.empty() ? "" : stamp_of(f); known = !now.empty() && (now == stamp || (mine.id == id && mine.was == stamp && mine.now == now)); ok = known; }
    while (ok && q >> op >> what >> how >> look) {
        Look l; const bool plain = look == "-"; if (how < 0 || how > 3 || what.size() > 8 || (!plain && !Look::read(look, l))) { ok = false; break; } const bool number = only(what, "0123456789"); string key;
        if (op == "m" || op == "t") { ok = number; Change* c = nullptr; for (auto& x : on) if (x.which == atoi(what.c_str())) c = &x; if (!c) { on.push_back({atoi(what.c_str()), 0}); c = &on.back(); } if (op == "m") { c->turned = true; c->how = how; } else { ok = ok && !plain; c->colored = true; c->look = l; } continue; }
        else if (op == "a") key = new_one(what, how, l); else if (op == "c" && number && !f.empty()) { if (!open) open = v.open(f); if (open) key = copy_of(v, atoi(what.c_str()), how, plain ? nullptr : &l); }
        ok = !key.empty(); if (keys.back().size() > 2500) keys.push_back(""); keys.back() += (keys.back().empty() ? "" : " ") + (op == "c" ? "c" + what : what) + "z" + std::to_string(how) + (plain ? "" : look) + "=" + key;
    }
    if (ok && !on.empty()) { ok = !f.empty() && change_wrap(f, on); if (ok) mine = {id, stamp, stamp_of(f)}; }
    if (!ok) { log((known ? "couldn't do: " : "the wrap has changed: ") + s.substr(0, 60)); drop_copies(); keys.resize(1); keys[0].clear(); } for (size_t k = 0; k + 1 < keys.size(); ++k) tell("{\"kind\":\"keys\"" + str("keys", keys[k]) + "}"); tell(string("{\"kind\":\"flipped\"") + yes("ok", ok) + yes("known", known) + str("keys", keys.back()) + str("stamp", id == "new" || f.empty() ? "" : stamp_of(f)) + "}");
}

// ---- colors: how a decal will look, and how those on a wrap look now ----
fs::path live_folder() { return home / L"scripts" / L"vice_wraps"; }
struct Source { string key; int w = 0, h = 0; std::vector<uint32_t> p; }; std::vector<Source> sources; std::deque<fs::path> quick_ones, full_ones;
void half(Source& s) { const int w = std::max(1, s.w / 2), h = std::max(1, s.h / 2); std::vector<uint32_t> o((size_t)w * h); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { uint32_t c[3] = {}, a = 0; for (int k = 0; k < 4; ++k) { const uint32_t q = s.p[(size_t)std::min(y * 2 + k / 2, s.h - 1) * s.w + std::min(x * 2 + k % 2, s.w - 1)], z = q >> 24; a += z; for (int i = 0; i < 3; ++i) c[i] += (q >> (16 - i * 8) & 255) * z; } uint32_t r = (a + 2) / 4; for (int i = 0; i < 3; ++i) r = r << 8 | (a ? (c[i] + a / 2) / a : 0); o[(size_t)y * w + x] = r; } s.w = w; s.h = h; s.p = std::move(o); }
const Source* source(const string& id, const string& which, const string& pic) {  // the picture as it was made, for the car: nothing empty around it, 700 dots at most
    const fs::path f = which == "-" ? fs::path() : wrap_with(id); const string key = f.empty() ? pic : id + " " + which + " " + stamp_of(f); for (auto& s : sources) if (s.key == key) return &s; Source s; s.key = key;
    if (f.empty()) { Bytes b; uint32_t h[3]; if (!slurp(live_folder() / (L"wd_" + wstring(pic.begin(), pic.end()) + L".raw"), b) || b.size() < 12) return nullptr; memcpy(h, b.data(), 12); if (h[0] != 0x314C5756 || !h[1] || !h[2] || h[1] > 2048 || h[2] > 2048 || b.size() != 12 + (size_t)h[1] * h[2] * 4) return nullptr; s.w = (int)h[1]; s.h = (int)h[2]; s.p.resize((size_t)s.w * s.h); for (size_t i = 0; i < s.p.size(); ++i) { const uint8_t* q = &b[12 + i * 4]; s.p[i] = (uint32_t)q[3] << 24 | q[0] << 16 | q[1] << 8 | q[2]; } }
    else {
        Vww v; const size_t i = (size_t)atoi(which.c_str()); if (!v.open(f) || i >= v.d.size()) return nullptr; const Bytes now = v.picture(i); Bytes was; Look k; if (!before(now, was, k)) was = now; const Bmp o = open_picture(was); std::vector<uint32_t> p; if (!o || !dots(*o, p, false)) return nullptr; const int w = (int)o->GetWidth(), h = (int)o->GetHeight();
        int x0 = w, y0 = h, x1 = -1, y1 = -1; for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (p[(size_t)y * w + x] >> 24 > 8) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } if (x1 < 0) return nullptr; s.w = x1 - x0 + 1; s.h = y1 - y0 + 1; s.p.resize((size_t)s.w * s.h); for (int y = 0; y < s.h; ++y) memcpy(&s.p[(size_t)y * s.w], &p[(size_t)(y + y0) * w + x0], (size_t)s.w * 4); while (std::max(s.w, s.h) > 700) half(s);
    }
    if (sources.size() > 5) sources.erase(sources.begin()); sources.push_back(std::move(s)); return &sources.back();
}
bool write_look(Source s, const Look& k, const fs::path& raw, const fs::path& png) {  // "VWL1", how wide, how tall, the dots; and a small one for the list
    color(s.p, s.w, s.h, k); Bytes o(12 + s.p.size() * 4); const uint32_t head[3] = {0x314C5756, (uint32_t)s.w, (uint32_t)s.h}; memcpy(o.data(), head, 12); for (size_t i = 0; i < s.p.size(); ++i) { const uint32_t c = s.p[i]; uint8_t* q = &o[12 + i * 4]; if (c >> 24) { q[0] = c >> 16 & 255; q[1] = c >> 8 & 255; q[2] = c & 255; q[3] = c >> 24; } }
    if (!png.empty()) { constexpr int W = 264, H = 156; Gdiplus::Bitmap in(s.w, s.h, PixelFormat32bppARGB), t(W, H, PixelFormat32bppARGB); if (!dots(in, s.p, true)) return false; { const double z = std::min((double)W / s.w, (double)H / s.h); const int w = std::max(1, (int)(s.w * z + .5)), h = std::max(1, (int)(s.h * z + .5)); Gdiplus::Graphics g(&t); g.Clear(Gdiplus::Color(0, 0, 0, 0)); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality); Gdiplus::ImageAttributes a; a.SetWrapMode(Gdiplus::WrapModeTileFlipXY); g.DrawImage(&in, Gdiplus::Rect((W - w) / 2, (H - h) / 2, w, h), 0, 0, s.w, s.h, Gdiplus::UnitPixel, &a); } if (!save_png(t, png)) return false; }
    return write_all(raw, o);
}
void tint(const string& s) {  // "tint <wrap> <which or -> <number of its picture> <look> <1: quick, while a slider moves>"
    std::istringstream i(s); string word, id, which, pic, look; int quick = 0; i >> word >> id >> which >> pic >> look >> quick; Look k; bool ok = Look::read(look, k) && pic.size() == 8 && only(pic, "0123456789abcdef") && (which == "-" || (only(which, "0123456789") && which.size() < 4)); string name;
    if (static bool first = true; first) { first = false; std::error_code e; std::vector<fs::path> gone; for (auto& f : fs::directory_iterator(live_folder(), e)) if (narrow(f.path().filename().wstring()).rfind("vwc_", 0) == 0) gone.push_back(f.path()); for (auto& f : gone) fs::remove(f, e); }  // from the last time
    if (const Source* q = ok ? source(id, which, pic) : nullptr) {
        const string all = q->key + look; char b[40]; snprintf(b, sizeof b, "vwc_%s%016llx", quick ? "q" : "", (unsigned long long)mix(all.data(), all.size())); name = string(b) + ".png"; const fs::path raw = live_folder() / (string(b) + ".raw"), png = live_folder() / name; std::error_code e;
        if (!fs::exists(raw, e) || !(quick || fs::exists(png, e))) { Source t = *q; if (quick) while (std::max(t.w, t.h) > 360) half(t); ok = write_look(std::move(t), k, raw, quick ? fs::path() : png); auto& l = quick ? quick_ones : full_ones; l.push_back(raw); while (l.size() > (quick ? 12u : 150u)) { fs::remove(l.front(), e); fs::remove(fs::path(l.front()).replace_extension(L".png"), e); l.pop_front(); } }
    } else ok = false;
    tell(string("{\"kind\":\"tinted\"") + yes("ok", ok) + yes("quick", quick != 0) + str("src", id + " " + which + " " + pic) + str("look", look) + str("pic", name) + "}");
}
void tell_looks(const string& s) {  // "looks <wrap>": the color each decal on it has now
    const string id = s.substr(6); const fs::path f = wrap_with(id); Vww v; if (f.empty() || !v.open(f)) return; std::vector<int> known(v.pics.size(), 0); std::vector<Look> of(v.pics.size()); string l; const auto send = [&] { if (!l.empty()) tell("{\"kind\":\"looks\"" + str("id", id) + str("list", l) + "}"); l.clear(); };
    for (size_t i = 0; i < v.d.size(); ++i) { Look k; if (!v.inked(i, k)) { const size_t p = (size_t)v.d[i].pic; if (!known[p]) { Bytes was; known[p] = before(v.picture(i), was, of[p]) ? 2 : 1; } if (known[p] == 1) continue; k = of[p]; } l += (l.empty() ? "" : " ") + std::to_string(i) + "=" + k.text(); if (l.size() > 2500) send(); } send();
}
void forget() {  // pictures from before of decals that are on no wrap anymore. Once, before anything is colored
    std::error_code e; std::vector<fs::path> have, gone; for (auto& f : fs::directory_iterator(thumbs(), e)) if (narrow(f.path().filename().wstring()).rfind("o_", 0) == 0) have.push_back(f.path()); if (have.empty()) return; std::vector<string> used;
    for (auto& q : fs::directory_iterator(decals() / L"Wraps", e)) { if (low(q.path().extension().wstring()) != L".vww") continue; Vww v; if (!v.open(q.path())) return; for (auto& p : v.pics) { char b[24]; snprintf(b, sizeof b, "o_%016llx_", (unsigned long long)mix(&v.b[p.first], p.second)); used.push_back(b); } } if (e) return;
    for (auto& f : have) { const string n = narrow(f.filename().wstring()); if (std::none_of(used.begin(), used.end(), [&](const string& u) { return n.rfind(u, 0) == 0; })) fs::remove(f, e); }
}

// ---- the worker: files and pictures, never in the game's own time ----
std::thread* worker = nullptr; std::mutex jobs_lock; std::condition_variable jobs_go; std::deque<string> jobs;
void do_job(const string& s) { size_t a = 0, b = 0; if (s == "packs") { static bool first = true; if (first) forget(); first = false; list_packs(); } else if (s.rfind("tint ", 0) == 0) tint(s); else if (s.rfind("looks ", 0) == 0) tell_looks(s); else if (s.rfind("flipmore ", 0) == 0) more_flips += s.substr(8) + " "; else if (sscanf(s.c_str(), "add %zu %zu", &a, &b) == 2) pick(a, b); else if (s.rfind("flip ", 0) == 0) flip(s); else if (s == "painted") drop_copies(); }
void work() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); Gdiplus::GdiplusStartupInput in; ULONG_PTR tok = 0; Gdiplus::GdiplusStartup(&tok, &in, nullptr);
    for (;;) { string s; { std::unique_lock<std::mutex> g(jobs_lock); jobs_go.wait(g, [] { return stop || !jobs.empty(); }); if (stop) break; s = jobs.front(); jobs.pop_front(); } try { do_job(s); } catch (const std::exception& x) { log(x.what()); tell("{\"kind\":\"added\",\"ok\":false}"); } }
    Gdiplus::GdiplusShutdown(tok); CoUninitialize();
}
void VISE_CALL on_request(void*, vise_str_view_t, vise_str_view_t p) {
    string s(p.data ? p.data : "", p.data ? p.len : 0); if (s.size() < 3 || s.size() > (s.rfind("\"flip", 0) == 0 ? 3900u : 120u) || s.front() != '"' || s.back() != '"') return; s = s.substr(1, s.size() - 2); if (!only(s, "abcdefghijklmnopqrstuvwxyz0123456789- ")) return;
    std::lock_guard<std::mutex> g(jobs_lock); if (jobs.size() > 60 || std::find(jobs.begin(), jobs.end(), s) != jobs.end()) return; if (!worker) worker = new std::thread(work); jobs.push_back(s); jobs_go.notify_one();
}
void VISE_CALL on_painted(void*, vise_str_view_t, vise_str_view_t p) {  // from vice-wraps.asi
    const string s(p.data ? p.data : "", p.data ? std::min<size_t>(p.len, 400) : 0); if (s.find("\"ok\":true") == string::npos) return; std::lock_guard<std::mutex> g(jobs_lock); if (worker) { jobs.push_back("painted"); jobs_go.notify_one(); }
}
void VISE_CALL on_tick(void*, double) {
    static constexpr char name[] = "vwpacks:reply"; for (int i = 0; i < 24; ++i) { string s; { std::lock_guard<std::mutex> g(out_lock); if (out.empty()) return; s = std::move(out.front()); out.pop_front(); } host->emit_event(host->ctx, {name, sizeof name - 1}, {s.data(), s.size()}, VISE_EVENT_EMIT_EXCLUDE_SELF); }
}
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* h, vise_plugin_info_v1* info) {
    if (!h || !info || h->abi_major != VISE_ABI_MAJOR || h->abi_minor < 3 || h->size < offsetof(vise_host_api_v1, emit_event) + sizeof h->emit_event) return VISE_ERR_ABI_MISMATCH;
    if (const auto st = vise::fill_info(info, "vice-wraps-packs", "0.24.0", "arcanne"); st != VISE_OK) return st; info->abi_minor = 3; host = h;
    static wchar_t full[4096]; HMODULE me = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const wchar_t*)&host, &me); GetModuleFileNameW(me, full, 4096); home = fs::path(full).parent_path().parent_path();
    static constexpr char name[] = "vwpacks:order"; vise_handle_t t{}, e{}; if (const auto st = h->register_tick(h->ctx, &on_tick, nullptr, &t); st != VISE_OK) return st; if (const auto st = h->subscribe_event(h->ctx, {name, sizeof name - 1}, &on_request, nullptr, &e); st != VISE_OK) return st;
    static constexpr char done[] = "vicewraps:painted"; vise_handle_t q{}; h->subscribe_event(h->ctx, {done, sizeof done - 1}, &on_painted, nullptr, &q); return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) { { std::lock_guard<std::mutex> g(jobs_lock); stop = true; } jobs_go.notify_all(); if (worker) { worker->join(); delete worker; worker = nullptr; } }
