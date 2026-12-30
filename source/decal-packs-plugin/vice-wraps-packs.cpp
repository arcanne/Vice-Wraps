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

// ---- flipped decals ----
// Vice Wraps.exe keeps whether a decal is flipped, but an order to paint can't say it. So for one that is on a wrap already it is written
// into the wrap's file right before (its date stays, by which the program knows that it is the same file), and a new one is
// painted from a flipped copy in My Decals, which goes away again when it is on the wrap: wraps have their pictures inside.
std::vector<fs::path> copies;
bool set_flips(const fs::path& f, const std::vector<std::pair<int, int>>& want) {
    Bytes b; if (!slurp(f, b, 400u << 20)) return false; size_t at = 0; bool ok = true; const auto u = [&]() -> uint64_t { uint64_t v = 0; if (b.size() - at < 8) { ok = false; return 0; } memcpy(&v, &b[at], 8); at += 8; return v; }; const auto skip = [&](uint64_t n) { if (!ok || n > b.size() - at) ok = false; else at += (size_t)n; };
    const auto text = [&] { const uint64_t n = u(); if (n > 4000) ok = false; skip(n * 2); }; const uint64_t kind = u(); const bool all = kind == 0x3330575756565743ull; if (!all && kind != 0x3130575756565743ull) return false;
    skip(u()); text(); u(); if (all) { const uint64_t n = u(); if (n > 1000) return false; skip(n * 8); } const uint64_t pics = u(); if (pics > 300) return false; for (uint64_t i = 0; ok && i < pics; ++i) skip(u());
    const uint64_t n = u(); if (!ok || n > 300) return false; size_t done = 0;
    for (uint64_t i = 0; ok && i < n; ++i) { const uint64_t k = u(); if (!ok || k < 13 || k > 1000) return false; const size_t from = at; skip(k * 8); if (!ok) return false; for (auto& [which, how] : want) if ((uint64_t)which == i) { const double v[2] = {(double)(how & 1), (double)(how >> 1 & 1)}; memcpy(&b[from + 7 * 8], v, 16); ++done; } text(); if (all) { text(); text(); skip(u()); } u(); }
    if (!ok || at != b.size() || done != want.size()) return false;
    std::error_code e; const auto t = fs::last_write_time(f, e); if (e || !write_all(f, b)) return false; fs::last_write_time(f, t, e); return !e;
}
string flipped_copy(const string& key, int how) {
    std::error_code e; fs::path from; for (auto& f : fs::directory_iterator(decals(), e)) if (picture(f.path()) && id_of(f.path()) == key) from = f.path(); if (from.empty()) return "";
    std::unique_ptr<Gdiplus::Bitmap> o; { Gdiplus::Bitmap in(from.c_str()); if (in.GetLastStatus() != Gdiplus::Ok) return ""; const int w = (int)in.GetWidth(), h = (int)in.GetHeight(); o.reset(in.Clone(0, 0, w, h, PixelFormat32bppARGB)); } if (!o || o->GetLastStatus() != Gdiplus::Ok) return "";
    o->RotateFlip(how == 1 ? Gdiplus::RotateNoneFlipX : how == 2 ? Gdiplus::RotateNoneFlipY : Gdiplus::RotateNoneFlipXY); fs::path to; for (int i = 1; i < 100; ++i) { to = decals() / (from.stem().wstring() + L" (flipped" + (i > 1 ? L" " + std::to_wstring(i) : L"") + L").png"); if (!fs::exists(to, e)) break; }
    const CLSID c = png_kind(); const fs::path half = fs::path(to).concat(L".tmp"); if (o->Save(half.c_str(), &c, nullptr) != Gdiplus::Ok) { fs::remove(half, e); return ""; } fs::rename(half, to, e); if (e) return ""; copies.push_back(to); return id_of(to);
}
// A copy of a decal that is on a wrap already: its picture is only inside the wrap's file. In the one color it was given there, if any.
string copy_of(const fs::path& f, int which, int how) {
    Bytes b; if (!slurp(f, b, 400u << 20)) return ""; size_t at = 0; bool ok = true; const auto u = [&]() -> uint64_t { uint64_t v = 0; if (!ok || b.size() - at < 8) { ok = false; return 0; } memcpy(&v, &b[at], 8); at += 8; return v; }; const auto skip = [&](uint64_t n) { if (!ok || n > b.size() - at) ok = false; else at += (size_t)n; };
    const auto text = [&] { const uint64_t n = u(); if (n > 4000) ok = false; wstring t; if (ok && n * 2 <= b.size() - at) { t.resize((size_t)n); if (n) memcpy(t.data(), &b[at], (size_t)n * 2); } skip(n * 2); return t; }; const uint64_t kind = u(); const bool all = kind == 0x3330575756565743ull; if (!all && kind != 0x3130575756565743ull) return "";
    skip(u()); text(); u(); if (all) { const uint64_t n = u(); if (n > 1000) return ""; skip(n * 8); } const uint64_t pics = u(); if (!ok || pics > 300) return ""; std::vector<std::pair<size_t, size_t>> where; for (uint64_t i = 0; ok && i < pics; ++i) { const uint64_t n = u(); where.push_back({at, (size_t)n}); skip(n); }
    const uint64_t n = u(); if (!ok || n > 300 || which < 0 || (uint64_t)which >= n) return ""; wstring title; double ink[3] = {}; bool inked = false; uint64_t pic = ~0ull;
    for (int i = 0; ok && i <= which; ++i) { const uint64_t k = u(); if (!ok || k < 13 || k > 1000) return ""; const size_t from = at; skip(k * 8); if (!ok) return ""; if (i == which && k >= 18) { double v = 0; memcpy(&v, &b[from + 14 * 8], 8); inked = v != 0; memcpy(ink, &b[from + 15 * 8], 24); } title = text(); if (all) { text(); text(); skip(u()); } pic = u(); }
    if (!ok || pic >= where.size() || !where[(size_t)pic].second) return ""; const uint8_t* q = &b[where[(size_t)pic].first]; const size_t size = where[(size_t)pic].second;
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, size); if (!g) return ""; memcpy(GlobalLock(g), q, size); GlobalUnlock(g); IStream* st = nullptr; if (CreateStreamOnHGlobal(g, TRUE, &st) != S_OK) { GlobalFree(g); return ""; } std::unique_ptr<IStream, void (*)(IStream*)> keep(st, [](IStream* x) { x->Release(); });
    Gdiplus::Bitmap in(st); if (in.GetLastStatus() != Gdiplus::Ok || !in.GetWidth() || !in.GetHeight() || in.GetWidth() > 16384 || in.GetHeight() > 16384) return ""; const int w = (int)in.GetWidth(), h = (int)in.GetHeight(); std::unique_ptr<Gdiplus::Bitmap> o(in.Clone(0, 0, w, h, PixelFormat32bppARGB)); if (!o || o->GetLastStatus() != Gdiplus::Ok) return "";
    if (inked) { uint32_t c = 0; for (int i = 0; i < 3; ++i) c = c << 8 | (uint32_t)std::clamp((int)(ink[i] * 255 + .5), 0, 255); Gdiplus::BitmapData d; Gdiplus::Rect all_(0, 0, w, h); if (o->LockBits(&all_, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &d) != Gdiplus::Ok) return ""; for (int y = 0; y < h; ++y) { auto* p = (uint32_t*)((uint8_t*)d.Scan0 + (ptrdiff_t)y * d.Stride); for (int x = 0; x < w; ++x) p[x] = (p[x] & 0xFF000000u) | c; } o->UnlockBits(&d); }
    if (how) o->RotateFlip(how == 1 ? Gdiplus::RotateNoneFlipX : how == 2 ? Gdiplus::RotateNoneFlipY : Gdiplus::RotateNoneFlipXY);
    for (const wchar_t* end : {L" (copy", L" (flipped"}) if (const size_t k = title.rfind(end); k != wstring::npos && k && title.back() == L')') title.resize(k); wstring name = clean(title, 50); if (name.empty()) name = L"Decal"; std::error_code e; fs::create_directories(decals(), e); fs::path to; for (int i = 1; i < 100; ++i) { to = decals() / (name + L" (copy" + (i > 1 ? L" " + std::to_wstring(i) : L"") + L").png"); if (!fs::exists(to, e)) break; }
    const CLSID c = png_kind(); const fs::path half = fs::path(to).concat(L".tmp"); if (o->Save(half.c_str(), &c, nullptr) != Gdiplus::Ok) { fs::remove(half, e); return ""; } fs::rename(half, to, e); if (e) return ""; copies.push_back(to); return id_of(to);
}
void drop_copies() { std::error_code e; for (auto& f : copies) fs::remove(f, e); copies.clear(); }
void flip(const string& s) {  // "flip <wrap or new> m <which> <how> ... a <key> <how> ... c <which> <how> ...", a: a new one, c: a copy of one that is on it, how: 1 left and right, 2 upside down
    drop_copies(); std::istringstream i(s); string word, id, op, what; int how = 0; i >> word >> id; std::vector<std::pair<int, int>> on; string keys; bool ok = true; fs::path f; if (id != "new") { std::error_code e; for (auto& q : fs::directory_iterator(decals() / L"Wraps", e)) if (low(q.path().extension().wstring()) == L".vww" && id_of(q.path()) == id) f = q.path(); }
    while (ok && i >> op >> what >> how) { if (how < 0 || how > 3 || what.size() > 8) ok = false; else if (op == "m") { if (!only(what, "0123456789")) ok = false; else on.push_back({atoi(what.c_str()), how}); } else if (op == "a") { const string k = flipped_copy(what, how); if (k.empty()) ok = false; keys += (keys.empty() ? "" : " ") + what + "~" + std::to_string(how) + "=" + k; } else if (op == "c") { const string k = f.empty() || !only(what, "0123456789") ? "" : copy_of(f, atoi(what.c_str()), how); if (k.empty()) ok = false; keys += (keys.empty() ? "" : " ") + ("c" + what) + "~" + std::to_string(how) + "=" + k; } else ok = false; }
    if (ok && !on.empty()) ok = !f.empty() && set_flips(f, on);
    if (!ok) { log("couldn't flip: " + s.substr(0, 60)); drop_copies(); } tell(string("{\"kind\":\"flipped\"") + yes("ok", ok) + str("keys", keys) + "}");
}

// ---- the worker: files and pictures, never in the game's own time ----
std::thread* worker = nullptr; std::mutex jobs_lock; std::condition_variable jobs_go; std::deque<string> jobs;
void do_job(const string& s) { size_t a = 0, b = 0; if (s == "packs") list_packs(); else if (sscanf(s.c_str(), "add %zu %zu", &a, &b) == 2) pick(a, b); else if (s.rfind("flip ", 0) == 0) flip(s); else if (s == "painted") drop_copies(); }
void work() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); Gdiplus::GdiplusStartupInput in; ULONG_PTR tok = 0; Gdiplus::GdiplusStartup(&tok, &in, nullptr);
    for (;;) { string s; { std::unique_lock<std::mutex> g(jobs_lock); jobs_go.wait(g, [] { return stop || !jobs.empty(); }); if (stop) break; s = jobs.front(); jobs.pop_front(); } try { do_job(s); } catch (const std::exception& x) { log(x.what()); tell("{\"kind\":\"added\",\"ok\":false}"); } }
    Gdiplus::GdiplusShutdown(tok); CoUninitialize();
}
void VISE_CALL on_request(void*, vise_str_view_t, vise_str_view_t p) {
    string s(p.data ? p.data : "", p.data ? p.len : 0); if (s.size() < 3 || s.size() > (s.rfind("\"flip ", 0) == 0 ? 3900u : 120u) || s.front() != '"' || s.back() != '"') return; s = s.substr(1, s.size() - 2); if (!only(s, "abcdefghijklmnopqrstuvwxyz0123456789- ")) return;
    std::lock_guard<std::mutex> g(jobs_lock); if (jobs.size() > 40 || std::find(jobs.begin(), jobs.end(), s) != jobs.end()) return; if (!worker) worker = new std::thread(work); jobs.push_back(s); jobs_go.notify_one();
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
    if (const auto st = vise::fill_info(info, "vice-wraps-packs", "0.23.0", "arcanne"); st != VISE_OK) return st; info->abi_minor = 3; host = h;
    static wchar_t full[4096]; HMODULE me = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const wchar_t*)&host, &me); GetModuleFileNameW(me, full, 4096); home = fs::path(full).parent_path().parent_path();
    static constexpr char name[] = "vwpacks:order"; vise_handle_t t{}, e{}; if (const auto st = h->register_tick(h->ctx, &on_tick, nullptr, &t); st != VISE_OK) return st; if (const auto st = h->subscribe_event(h->ctx, {name, sizeof name - 1}, &on_request, nullptr, &e); st != VISE_OK) return st;
    static constexpr char done[] = "vicewraps:painted"; vise_handle_t q{}; h->subscribe_event(h->ctx, {done, sizeof done - 1}, &on_painted, nullptr, &q); return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) { { std::lock_guard<std::mutex> g(jobs_lock); stop = true; } jobs_go.notify_all(); if (worker) { worker->join(); delete worker; worker = nullptr; } }
