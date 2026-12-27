// Vice Wraps: makes stickers for the cars of GTA VI out of pictures, and gets them ready for the game.
//   Decal Designer (this file)   opens a picture, takes out its background and saves it in "My Stickers"
//   stickers.cpp                 turns those pictures into files for the game
//   shapes.cpp                   measures the cars, so that stickers follow their bodywork
// All of it happens in the background at low priority, without other windows. While the game runs nothing it uses is
// changed: new stickers wait until it is closed. Without the mod next to it, it just saves PNG pictures.
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define NOMINMAX
#include <algorithm>
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <wincodec.h>
#include <tlhelp32.h>
using std::min; using std::max;
#include <gdiplus.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <mutex>
#include "cutout.hpp"
#include "tools.hpp"
#include "logo.hpp"
#include "tintpic.hpp"
#include "icons.hpp"
#include "adjust.hpp"
#include "layers.hpp"
#include "project.hpp"
#define SIMPLEWEBP_IMPLEMENTATION
#include "simplewebp.h"
#undef TEXT  // a Windows shorthand; here it is the color of text
namespace fs = std::filesystem;
namespace G = Gdiplus;
using std::wstring;

static const wchar_t* const AUTOSAVE = L"autosave.vwd";
#define WINDOW_KIND L"DecalDesigner"
static const wchar_t* TITLE = L"Vice Wraps - Decal Designer";
static HWND win;
static double dpi = 1;
static int cw, ch;  // the window's inside
static int S(double v) { return (int)std::lround(v * dpi); }

// ---- colors, as in the game's menu ----
static const G::Color BACK(255, 16, 19, 28), PANEL(255, 23, 27, 39), CARD(255, 29, 34, 48), BOX(255, 37, 44, 61), HOVER(255, 54, 63, 86), BLUE(255, 255, 92, 143), WARM(255, 255, 138, 77), TINT(255, 72, 40, 62),
    TEXT(255, 236, 240, 246), DIM(255, 146, 156, 174), DARK(255, 12, 15, 23), RED(255, 255, 110, 100), GREEN(255, 96, 214, 140);  // BLUE: the color of what is on. It was blue once

// ---- state ----
static Cutout pic;
static fs::path home_, folder;       // where the program is, and "My Decals"
static wstring name = L"", opened;   // the sticker's name; opened: the file in My Stickers that is being changed
static bool dirty = false;           // changed since it was sent
enum { WAND, ERASE, RESTORE };
static int tool = WAND, paint = 0;   // paint: what is shown behind the sticker
static double tolerance = 26, brush_size = 40, edge = 0;
static bool gaps = false;
static Rgb edge_color{255, 255, 255};
static double zoom = 1, ox = 0, oy = 0;  // picture to screen: x * zoom + ox
static bool fitted = true;
static std::vector<uint8_t> once;        // the picture before the last removal, to do it again with another sensitivity
static std::function<size_t()> again;
static bool counted = false;             // whether that removal is a step that Undo takes back
static wstring status = L"Drop a picture anywhere in this window to start.";
static G::Color status_color = DIM;
static bool working = false, waiting = false;  // stickers are being made, or will be when the game is closed
static bool linked = false;                    // the mod is here
static bool on_top = false, hidden = false;
static std::thread worker, measurer;
static std::atomic<bool> stop_cars{false};
static bool measuring = false; static int cars_ready = 0, cars_all = 0;
static std::mutex guard; static double part = -1; static wstring part_text;  // how far the cars are
static bool dist_old = true;
// shapes and text on top of the picture
using layers::Layer; using layers::Pt;
static std::vector<Layer> lay, lay_was; static int sel = -1;
static Adjust adj, adj_was; static bool adjusting = false; static int grad_of = 0;  // the Adjust side; grad_of: which end of its gradient the colors are for
static bool create = false, blank = false, pulling = false;  // the Create side; no picture, only shapes; the corners move by themselves
static Cutout flat; static double flat_s = 1, flat_x = 0, flat_y = 0; static bool flat_old = true;  // all of it as one picture, for the border
static int fly = 0, font_from = 0, colors_of = 0;             // the open list: 1 shapes, 2 fonts; colors_of: 0 fill, 1 fade, 2 outline
static wstring last_font = L"Racing Sans One";
static bool panel_on = true, magnet = true; static int swap_of = 0, row_from = 0;  // the list of layers is shown; pieces snap to each other; which color of a picture is being swapped
static std::atomic<bool> autosaving{false}; static bool saved_since = true, autosave_wanted = false;
// What Undo takes back, in order: a change to the picture (the picture knows which), to the layers, or a merge.
struct Mark { int kind; std::vector<Layer> a, b; std::shared_ptr<Cutout> pic; bool blank = false; double border = 0; Adjust ja{}, jb{}; };
static std::vector<Mark> past, future;
static bool can_undo() { for (auto& m : past) if (m.kind || pic.can_undo()) return true; return false; }
static bool pic_end() { if (!pic.end()) return false; past.push_back({0, {}, {}, nullptr}); future.clear(); if (past.size() > 200) past.erase(past.begin()); return true; }
static void pic_back() { pic.undo(); if (!past.empty() && !past.back().kind) past.pop_back(); }  // the last step is about to be done another way

static bool ask(const wstring& q, bool yes = false) {
    return MessageBoxW(win, q.c_str(), TITLE, MB_YESNO | MB_ICONQUESTION | (yes ? MB_DEFBUTTON1 : MB_DEFBUTTON2)) == IDYES;
}
static void say(const wstring& s, G::Color c = DIM) { status = s; status_color = c; InvalidateRect(win, nullptr, FALSE); }
static wstring low(wstring s) { CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }

// ---- reading pictures ----
static bool take(G::Bitmap& b, std::vector<uint8_t>& out, int& w, int& h) {
    if (b.GetLastStatus() != G::Ok) return false;
    const UINT n = b.GetPropertyItemSize(0x112);  // photos say which way up they are
    if (b.GetLastStatus() == G::Ok && n) {
        std::vector<uint8_t> q(n); auto* p = (G::PropertyItem*)q.data();
        if (b.GetPropertyItem(0x112, n, p) == G::Ok && p->length >= 2) {
            static const G::RotateFlipType T[9] = {G::RotateNoneFlipNone, G::RotateNoneFlipNone, G::RotateNoneFlipX, G::Rotate180FlipNone, G::Rotate180FlipX, G::Rotate90FlipX, G::Rotate90FlipNone, G::Rotate270FlipX, G::Rotate270FlipNone};
            const int o = *(const uint16_t*)p->value;
            if (o > 1 && o < 9) b.RotateFlip(T[o]);
        }
    }
    w = (int)b.GetWidth(); h = (int)b.GetHeight();
    if (w < 1 || h < 1 || (int64_t)w * h > 200000000) return false;
    G::Rect r(0, 0, w, h); G::BitmapData d;
    if (b.LockBits(&r, G::ImageLockModeRead, PixelFormat32bppARGB, &d) != G::Ok) return false;
    out.resize((size_t)w * h * 4);
    for (int y = 0; y < h; ++y) { const uint8_t* s = (const uint8_t*)d.Scan0 + (ptrdiff_t)y * d.Stride; uint8_t* o = &out[(size_t)y * w * 4];
        for (int x = 0; x < w; ++x, s += 4, o += 4) { o[0] = s[2]; o[1] = s[1]; o[2] = s[0]; o[3] = s[3]; } }
    b.UnlockBits(&d);
    return true;
}
bool svg_picture(const std::vector<uint8_t>& file, std::vector<uint8_t>& out, int& w, int& h);  // svg.cpp
static bool decode(const std::vector<uint8_t>& file, std::vector<uint8_t>& out, int& w, int& h) {
    IStream* s = SHCreateMemStream(file.data(), (UINT)file.size());
    if (!s) return false;
    bool ok = false;
    { std::unique_ptr<G::Bitmap> b(G::Bitmap::FromStream(s)); ok = b && take(*b, out, w, h); }
    if (!ok && file.size() > 16 && !memcmp(&file[0], "RIFF", 4) && !memcmp(&file[8], "WEBP", 4)) {
        simplewebp* p = nullptr; size_t W = 0, H = 0;
        if (simplewebp_load_from_memory((void*)file.data(), file.size(), nullptr, &p) == SIMPLEWEBP_NO_ERROR) {
            simplewebp_get_dimensions(p, &W, &H);
            if (W && H && W * H < 200000000) { out.resize(W * H * 4); ok = simplewebp_decode(p, out.data(), nullptr) == SIMPLEWEBP_NO_ERROR; w = (int)W; h = (int)H; }
            simplewebp_unload(p);
        }
    }
    if (!ok) ok = svg_picture(file, out, w, h);
    if (!ok) {  // others that Windows itself knows
        LARGE_INTEGER z{}; s->Seek(z, STREAM_SEEK_SET, nullptr);
        IWICImagingFactory* f = nullptr; IWICBitmapDecoder* d = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* c = nullptr; UINT W = 0, H = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&f)) && SUCCEEDED(f->CreateDecoderFromStream(s, nullptr, WICDecodeMetadataCacheOnDemand, &d)) &&
            SUCCEEDED(d->GetFrame(0, &fr)) && SUCCEEDED(f->CreateFormatConverter(&c)) && SUCCEEDED(c->Initialize(fr, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(c->GetSize(&W, &H)) && W && H && (int64_t)W * H < 200000000) {
            out.resize((size_t)W * H * 4); w = (int)W; h = (int)H;
            ok = SUCCEEDED(c->CopyPixels(nullptr, W * 4, (UINT)out.size(), out.data()));
        }
        if (c) c->Release(); if (fr) fr->Release(); if (d) d->Release(); if (f) f->Release();
    }
    s->Release();
    return ok;
}
static bool slurp(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary | std::ios::ate); if (!f) return false;
    const auto n = f.tellg(); if (n <= 0 || n > (std::streamoff)400 << 20) return false;
    out.resize((size_t)n); f.seekg(0); f.read((char*)out.data(), n); return (bool)f;
}
static bool png(const fs::path& p, const std::vector<uint8_t>& px, int w, int h) {
    std::vector<uint8_t> q(px); for (size_t i = 0; i < q.size(); i += 4) std::swap(q[i], q[i + 2]);
    G::Bitmap b(w, h, w * 4, PixelFormat32bppARGB, q.data());
    CLSID id; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &id);
    fs::path t = p; t += L".tmp";  // whole or not at all
    if (b.Save(t.c_str(), &id, nullptr) != G::Ok) { DeleteFileW(t.c_str()); return false; }
    if (!MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(t.c_str()); return false; }
    return true;
}

// ---- layout ----
static int what_at(int x, int y); static bool shift_down(); static bool on_canvas(int x, int y);
static bool car_on = false; static wstring& car_field(); static void car_stop_typing(); static void car_typed(); static bool car_math();  // the Car side is shown
static bool panel() { if (car_on) return panel_on; return panel_on && !pic.empty() && !(blank && lay.empty()); }
static RECT canvas() { return {S(276), S(52), cw - S(panel() ? 232 : 12), ch - S(142)}; }
static void fit() {
    if (pic.empty()) return;
    const RECT r = canvas(); const double m = S(28), W = r.right - r.left - 2 * m, H = r.bottom - r.top - 2 * m;
    zoom = max(0.01, min({W / pic.w, H / pic.h, 8.}));
    ox = (r.left + r.right - pic.w * zoom) / 2; oy = (r.top + r.bottom - pic.h * zoom) / 2; fitted = true;
}
static void changed() { saved_since = false; dirty = true; dist_old = flat_old = true; InvalidateRect(win, nullptr, FALSE); }

// ---- shapes and text ----
static void snap() { lay_was = lay; adj_was = adj; }
static void commit() {
    if (lay == lay_was && adj == adj_was) return;
    past.push_back({1, lay_was, lay, nullptr, false, 0, adj_was, adj}); future.clear(); pic.drop_redo(); if (past.size() > 200) past.erase(past.begin());
    changed();
}
template <class T> static void edit(T f) { snap(); f(); commit(); }
static bool any_cut() { for (auto& l : lay) if (l.cut && !l.hidden) return true; return false; }
static Layer* chosen() { return create && sel >= 0 && sel < (int)lay.size() ? &lay[sel] : nullptr; }
// The picture with everything on it, at the scale s or smaller. x, y: where its corner is on the picture.
static void compose(double s, Cutout& out, double& got, double& x, double& y) {
    double x0 = blank ? 1e9 : 0, y0 = x0, x1 = blank ? -1e9 : pic.w, y1 = blank ? -1e9 : pic.h;
    for (auto& l : lay) if (!l.hidden && !l.cut) layers::bounds(l, x0, y0, x1, y1);
    if (x1 < x0) { x0 = y0 = 0; x1 = pic.w; y1 = pic.h; }
    const double bx0 = x0, by0 = y0, bx1 = x1, by1 = y1, m = edge + 2 + adj.soft() * 1.2 * max(x1 - x0, y1 - y0);
    x0 = std::floor(max(x0, -4. * pic.w) - m); y0 = std::floor(max(y0, -4. * pic.h) - m); x1 = min(x1, 5. * pic.w) + m; y1 = min(y1, 5. * pic.h) + m;
    const double big = max(max(x1 - x0, y1 - y0), 1.); if (big * s > Cutout::MOST) s = Cutout::MOST / big;
    const int w = max(1, (int)std::ceil((x1 - x0) * s)), h = max(1, (int)std::ceil((y1 - y0) * s));
    std::vector<uint8_t> px((size_t)w * h * 4, 0);
    { G::Bitmap b(w, h, w * 4, PixelFormat32bppARGB, px.data()); G::Graphics g(&b); g.SetSmoothingMode(G::SmoothingModeAntiAlias); g.SetPixelOffsetMode(G::PixelOffsetModeHalf);
      if (!blank) {
          std::vector<uint8_t> q(pic.px); for (size_t i = 0; i < q.size(); i += 4) std::swap(q[i], q[i + 2]);
          G::Bitmap a(pic.w, pic.h, pic.w * 4, PixelFormat32bppARGB, q.data()); g.SetInterpolationMode(s == 1 ? G::InterpolationModeNearestNeighbor : G::InterpolationModeHighQualityBicubic);
          G::ImageAttributes at; at.SetWrapMode(G::WrapModeTileFlipXY);
          g.DrawImage(&a, G::RectF((float)(-x0 * s), (float)(-y0 * s), (float)(pic.w * s), (float)(pic.h * s)), 0, 0, (float)pic.w, (float)pic.h, G::UnitPixel, &at);
      }
      for (auto& l : lay) if (!l.hidden) { if (l.cut) { g.Flush(G::FlushIntentionSync); layers::cut_out(px, w, h, l, {s, -x0 * s, -y0 * s}); } else layers::draw(g, l, {s, -x0 * s, -y0 * s}); } }
    for (size_t i = 0; i < px.size(); i += 4) std::swap(px[i], px[i + 2]);
    adjust::apply(adj, px, w, h, (bx0 - x0) * s, (by0 - y0) * s, (bx1 - x0) * s, (by1 - y0) * s);
    out.set(std::move(px), w, h); got = s; x = x0; y = y0;
}
static double good_scale() { const double b = max(pic.w, pic.h); return lay.empty() ? 1 : blank ? min(Cutout::MOST / b, 4.) : b < 1024 ? min(1024 / b, 3.) : 1; }
static bool finish_all(std::vector<uint8_t>& o, int& w, int& h) {
    bool ok;
    if (lay.empty() && !adj.colors()) ok = pic.finish((float)edge, edge_color, o, w, h);
    else { Cutout c; double s, x, y; compose(good_scale(), c, s, x, y); ok = c.finish((float)(edge * s), edge_color, o, w, h); }
    if (ok) adjust::thin(o, adj.solid);
    return ok;
}
static void new_layer(int kind);
static void undo() {
    while (!past.empty()) {
        Mark m = std::move(past.back()); past.pop_back();
        if (m.kind == 0) { if (!pic.can_undo()) continue; pic.undo(); }
        else if (m.kind == 1) { lay = m.a; adj = m.ja; }
        else { auto now = std::make_shared<Cutout>(std::move(pic)); pic = std::move(*m.pic); m.pic = now; lay = m.a; adj = m.ja; std::swap(blank, m.blank); std::swap(edge, m.border); fit(); }
        future.push_back(std::move(m)); break;
    }
    sel = min(sel, (int)lay.size() - 1); if (fitted) fit();
}
static void redo() {
    if (future.empty()) return;
    Mark m = std::move(future.back()); future.pop_back();
    if (m.kind == 0) pic.redo(); else if (m.kind == 1) { lay = m.b; adj = m.jb; }
    else { auto now = std::make_shared<Cutout>(std::move(pic)); pic = std::move(*m.pic); m.pic = now; lay = m.b; adj = m.jb; std::swap(blank, m.blank); std::swap(edge, m.border); fit(); }
    past.push_back(std::move(m)); sel = min(sel, (int)lay.size() - 1);
}

// ---- the stickers in the folder ----
struct Thumb { fs::path file; std::unique_ptr<G::Bitmap> small; bool open = false; };  // open: everything in it can still be changed
static fs::path editable(const fs::path& f) { return folder / L"Editable" / (f.stem().wstring() + L".vwd"); }
static bool still_open(const fs::path& f, const std::vector<uint8_t>& file) {
    std::ifstream i(editable(f), std::ios::binary); std::vector<uint8_t> b(16); uint64_t c = 0; return i.read((char*)b.data(), 16) && project::peek(b, c) && c == project::check(file);
}
static std::vector<Thumb> thumbs;
static int thumb_from = 0;
static void list_stickers() {
    thumbs.clear();
    std::error_code e;
    std::vector<fs::path> all;
    for (auto& f : fs::directory_iterator(folder, e)) {
        const wstring x = low(f.path().extension().wstring());
        if (x == L".png" || x == L".jpg" || x == L".jpeg" || x == L".bmp") all.push_back(f.path());
    }
    std::sort(all.begin(), all.end());
    for (auto& f : all) {
        Thumb t{f, nullptr};
        std::vector<uint8_t> d, p; int w, h;
        if (slurp(f, d) && decode(d, p, w, h)) {
            t.open = still_open(f, d);
            const int W = S(92), H = S(48); const double s = min({(double)W / w, (double)H / h, 1.});
            const int a = max(1, (int)(w * s)), b = max(1, (int)(h * s));
            for (size_t i = 0; i < p.size(); i += 4) std::swap(p[i], p[i + 2]);
            G::Bitmap big(w, h, w * 4, PixelFormat32bppARGB, p.data());
            t.small = std::make_unique<G::Bitmap>(a, b, PixelFormat32bppPARGB);
            G::Graphics g(t.small.get()); g.SetInterpolationMode(G::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(G::PixelOffsetModeHalf);
            g.DrawImage(&big, G::Rect(0, 0, a, b), 0, 0, w, h, G::UnitPixel);
        }
        thumbs.push_back(std::move(t));
    }
    thumb_from = std::clamp(thumb_from, 0, max(0, (int)thumbs.size() - 1));
}

// ---- names ----
static wstring clean(const wstring& s) {  // only what a file name can have
    wstring o;
    for (wchar_t c : s) if (c >= 32 && !wcschr(L"<>:\"/\\|?*", c)) o += c;
    while (!o.empty() && (o.back() == L' ' || o.back() == L'.')) o.pop_back();
    while (!o.empty() && o[0] == L' ') o.erase(0, 1);
    static const wchar_t* NO[] = {L"con", L"prn", L"aux", L"nul"};
    for (auto n : NO) if (low(o) == n) o += L" decal";
    return o.substr(0, 60);
}
static wstring free_name(wstring n) {
    n = clean(n); if (n.empty()) n = L"Decal";
    std::error_code e; wstring t = n;
    for (int i = 2; fs::exists(folder / (t + L".png"), e) && i < 1000; ++i) t = n + L" " + std::to_wstring(i);
    return t;
}

// ---- actions ----
static void remember(std::function<size_t()> f) { again = std::move(f); }
static void forget() { again = nullptr; once.clear(); }
static size_t run_removal() {  // the last removal, on the picture as it was before it
    pic.begin(); pic.px = once; const size_t n = again(); return n;
}
static void remove_back() {
    if (pic.empty()) return;
    if (!pic.plain) { say(pic.was_clear || pic.had_checker ? L"This picture's background is already see-through." : L"The background isn't one color. Click its parts to remove them, or use the eraser.", TEXT); return; }
    once = pic.px;
    remember([] { return pic.remove_back((int)tolerance, gaps); });
    const size_t n = run_removal(); counted = pic_end();
    if (!n) { say(L"There was no background left to remove."); return; }
    changed(); say(L"Background removed. If some is left, raise the first slider or click it.", GREEN);
}
static std::vector<uint8_t> encode(const std::vector<uint8_t>& px, int w, int h) {
    std::vector<uint8_t> q(px), o; for (size_t i = 0; i < q.size(); i += 4) std::swap(q[i], q[i + 2]);
    G::Bitmap b(w, h, w * 4, PixelFormat32bppARGB, q.data()); CLSID id; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &id); IStream* st = nullptr;
    if (CreateStreamOnHGlobal(nullptr, TRUE, &st) != S_OK) return o;
    if (b.Save(st, &id, nullptr) == G::Ok) { STATSTG z{}; st->Stat(&z, STATFLAG_NONAME); LARGE_INTEGER at{}; st->Seek(at, STREAM_SEEK_SET, nullptr); o.resize((size_t)z.cbSize.QuadPart); ULONG got = 0; st->Read(o.data(), (ULONG)o.size(), &got); o.resize(got); }
    st->Release(); return o;
}
static project::State state() { return {pic.w, pic.h, pic.from, pic.px, pic.had_checker, pic.was_clear, pic.plain, pic.back, blank, edge, edge_color, adj, lay, name}; }
static bool write_all(const fs::path& to, const std::vector<uint8_t>& b) {  // whole or not at all
    std::error_code e; fs::create_directories(to.parent_path(), e); fs::path t = to; t += L".tmp"; { std::ofstream o(t, std::ios::binary); if (!o.write((const char*)b.data(), (std::streamsize)b.size())) return false; }
    if (MoveFileExW(t.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) return true; DeleteFileW(t.c_str()); return false;
}
static bool open_state(project::State& s) {
    pic.set(std::move(s.from), s.w, s.h); pic.px = std::move(s.px); pic.had_checker = s.had_checker; pic.was_clear = s.was_clear; pic.plain = s.plain; pic.back = s.back; forget();
    lay = std::move(s.lay); past.clear(); future.clear(); sel = -1; blank = s.blank; create = blank || !lay.empty(); adjusting = false; fly = 0; adj = s.adj; edge = s.edge; edge_color = s.edge_color; tool = WAND; dist_old = flat_old = true; brush_size = std::clamp(max(s.w, s.h) / 25., 6., 200.); fit(); return true;
}
static void drop_autosave() { autosave_wanted = false; std::error_code e; if (!autosaving) fs::remove(folder / L"Editable" / AUTOSAVE, e); saved_since = true; }
static void autosave() {  // in the background, a moment after the last change
    if (!linked || saved_since || autosaving || pic.empty() || !dirty) return;
    autosaving = true; saved_since = autosave_wanted = true;
    std::thread([s = state(), to = folder / L"Editable" / AUTOSAVE] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); write_all(to, project::save(s, 0, encode)); std::error_code e; if (!autosave_wanted) fs::remove(to, e); autosaving = false; if (win) InvalidateRect(win, nullptr, FALSE); }).detach();
}
static bool may_lose() {
    return !dirty || pic.empty() || !can_undo() || ask(L"You haven't saved this decal yet. Leave it?");
}
static void start(std::vector<uint8_t> p, int w, int h, const wstring& n, const wstring& from_folder) {
    drop_autosave();
    pic.open(std::move(p), w, h); forget(); edge = 0; dist_old = flat_old = true; tool = WAND;
    lay.clear(); past.clear(); future.clear(); sel = -1; create = blank = adjusting = false; fly = 0; adj = {};
    opened = from_folder; name = opened.empty() ? free_name(n) : clean(n); dirty = opened.empty(); fit();
    brush_size = std::clamp(max(w, h) / 25., 6., 200.);
    if (pic.had_checker) say(L"Took out the gray checkerboard that was painted into this picture.", GREEN);
    else if (pic.was_clear) say(L"This picture already has a see-through background. It's ready to send.", GREEN);
    else if (pic.plain) { const bool d = dirty; if (opened.empty()) remove_back(); else say(L"Opened. Press Background if it needs cutting out."); dirty = d; }
    else say(L"The background isn't one color. Click its parts to remove them, or use the eraser.", TEXT);
}
static void new_blank() {  // a see-through board to put shapes and text on
    drop_autosave(); pic.set(std::vector<uint8_t>((size_t)1200 * 700 * 4, 0), 1200, 700); forget(); edge = 0; dist_old = flat_old = true; tool = WAND; brush_size = 40;
    lay.clear(); past.clear(); future.clear(); sel = -1; create = blank = true; adjusting = false; fly = 0; adj = {}; opened.clear(); name = free_name(L"My Decal"); dirty = false; fit();
    say(L"A blank decal. Add shapes and text; only what you add ends up on the car.");
}
static void merge() {
    if (lay.empty()) return;
    const Adjust was = adj;
    auto now = std::make_shared<Cutout>(); double s, x, y; compose(good_scale(), *now, s, x, y);
    adj = {}; adj.solid = was.solid;  // the colors are part of the picture from here on
    std::swap(*now, pic); past.push_back({2, lay, {}, now, blank, edge, was, adj}); future.clear(); lay.clear(); sel = -1; blank = false; forget(); edge = min(edge * s, pic.pad() - 2.); fit(); changed();
    say(L"Merged into one picture. Cut Out now works on all of it, and Undo takes it apart again.", GREEN);
}
static std::shared_ptr<layers::Pic> crop(const std::vector<uint8_t>& px, int w, int h, int& x0, int& y0) {  // nothing empty around it
    int x1 = -1, y1 = -1; x0 = w; y0 = h; for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (px[((size_t)y * w + x) * 4 + 3] > 3) { x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y); }
    if (x1 < 0) return nullptr;
    auto p = std::make_shared<layers::Pic>(); p->w = x1 - x0 + 1; p->h = y1 - y0 + 1; p->px.resize((size_t)p->w * p->h * 4); for (int y = 0; y < p->h; ++y) memcpy(&p->px[(size_t)y * p->w * 4], &px[((size_t)(y + y0) * w + x0) * 4], (size_t)p->w * 4);
    layers::main_colors(*p); return p;
}
static void add_picture(std::vector<uint8_t> px, int w, int h, const wstring& n) {
    Cutout c; c.open(std::move(px), w, h); if (c.plain) c.remove_back(26, false); int x, y; auto p = crop(c.px, c.w, c.h, x, y); if (!p) { say(L"That picture is empty.", RED); return; }
    if (pic.empty()) new_blank();
    create = true; adjusting = false; fly = 0; snap(); const RECT r = canvas(); const double vw = min((r.right - r.left) / zoom, (double)pic.w), vh = min((r.bottom - r.top) / zoom, (double)pic.h), k = min({vw * .6 / p->w, vh * .6 / p->h, 4.});
    Layer l; l.kind = layers::PICTURE; l.pic = p; l.swaps = p->colors; l.title = n.empty() ? L"Picture" : n.substr(0, 40); l.w = p->w * k; l.h = p->h * k; l.x = std::clamp(((r.left + r.right) / 2. - ox) / zoom, 0., (double)pic.w); l.y = std::clamp(((r.top + r.bottom) / 2. - oy) / zoom, 0., (double)pic.h);
    lay.push_back(l); sel = (int)lay.size() - 1; pulling = false; colors_of = 0; swap_of = 0; commit(); say(L"Stretch it, bend it or press Distort. To change one of its colors, press the third tab.", GREEN);
}
static void add_picture_file(const fs::path& f) {
    std::vector<uint8_t> d, p; int w, h; if (!slurp(f, d) || !decode(d, p, w, h)) { say(L"I couldn't open that file. It works with PNG, JPG, BMP, GIF and WebP pictures.", RED); return; }
    add_picture(std::move(p), w, h, f.stem().wstring());
}
static void lift() {  // the picture becomes a layer like the shapes
    if (pic.empty() || blank) return; int x, y; auto p = crop(pic.px, pic.w, pic.h, x, y); if (!p) return;
    Layer l; l.kind = layers::PICTURE; l.pic = p; l.swaps = p->colors; l.title = clean(name).empty() ? L"Picture" : clean(name); l.w = p->w; l.h = p->h; l.x = x + p->w / 2.; l.y = y + p->h / 2.;
    std::vector<Layer> now = lay; now.insert(now.begin(), l); auto was = std::make_shared<Cutout>(); was->set(std::vector<uint8_t>(pic.px.size(), 0), pic.w, pic.h); std::swap(*was, pic);
    past.push_back({2, lay, now, was, blank, edge, adj, adj}); future.clear(); lay = now; blank = true; sel = 0; pulling = false; colors_of = swap_of = 0; forget(); changed();
    say(L"The picture is a layer now: stretch it, bend it, distort it or swap its colors.", GREEN);
}
static void open_file(const fs::path& f) {
    if (!may_lose()) return;
    std::vector<uint8_t> d, p; int w, h;
    if (!slurp(f, d) || !decode(d, p, w, h)) { say(L"I couldn't open that file. It works with PNG, JPG, BMP, GIF and WebP pictures.", RED); return; }
    std::error_code e;
    const bool ours = fs::equivalent(f.parent_path(), folder, e) && !e;
    if (ours && still_open(f, d)) {
        std::vector<uint8_t> b; project::State s; if (slurp(editable(f), b) && project::load(b, s, decode)) { drop_autosave(); open_state(s); opened = f.wstring(); name = clean(f.stem().wstring()); dirty = false; say(lay.empty() ? L"Opened the way you left it." : L"Opened with all its layers. Click one to change it.", GREEN); return; }
    }
    start(std::move(p), w, h, f.stem().wstring(), ours ? f.wstring() : L"");
}
static void ask_open(bool as_layer = false) {
    static wchar_t b[4096]; b[0] = 0;
    OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFile = b; o.nMaxFile = 4096; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    o.lpstrFilter = L"Pictures\0*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.gif;*.svg\0All files\0*.*\0";
    if (GetOpenFileNameW(&o)) { if (as_layer) add_picture_file(b); else open_file(b); }
}
static void paste() {
    const bool onto = create && !pic.empty();  // while creating it joins the decal
    if (!onto && !may_lose()) return;
    if (!OpenClipboard(win)) return;
    std::vector<uint8_t> p; int w = 0, h = 0; bool ok = false; fs::path file;
    static const UINT PNG = RegisterClipboardFormatW(L"PNG");
    if (HANDLE a = GetClipboardData(PNG)) { if (auto* m = (const uint8_t*)GlobalLock(a)) { ok = decode({m, m + GlobalSize(a)}, p, w, h); GlobalUnlock(a); } }
    if (!ok) if (HANDLE a = GetClipboardData(CF_HDROP)) { wchar_t b[4096]; if (DragQueryFileW((HDROP)a, 0, b, 4096)) file = b; }
    if (!ok && file.empty()) if (HANDLE a = GetClipboardData(CF_DIB)) {
        const size_t size = GlobalSize(a);
        if (auto* m = (BITMAPINFO*)GlobalLock(a)) {
            const auto& i = m->bmiHeader;
            size_t skip = i.biSize + (i.biBitCount <= 8 ? (i.biClrUsed ? i.biClrUsed : 1u << i.biBitCount) * 4 : i.biCompression == BI_BITFIELDS && i.biSize == 40 ? 12 : 0);
            const size_t need = (size_t)((i.biWidth * (int64_t)i.biBitCount + 31) / 32 * 4) * (size_t)std::abs((int64_t)i.biHeight);
            if (i.biSize >= 40 && i.biWidth > 0 && skip + need <= size) { G::Bitmap b(m, (uint8_t*)m + skip); ok = take(b, p, w, h); if (ok) for (size_t k = 3; k < p.size(); k += 4) p[k] = 255; }
            GlobalUnlock(a);
        }
    }
    CloseClipboard();
    if (!file.empty()) { if (onto) add_picture_file(file); else { dirty = false; open_file(file); } }
    else if (ok && onto) add_picture(std::move(p), w, h, L"Pasted");
    else if (ok) start(std::move(p), w, h, L"Pasted decal", L"");
    else say(L"There's no picture on the clipboard. Copy one first (right-click, Copy image).", RED);
}
static wstring wide(const std::string& t) { wstring o((size_t)MultiByteToWideChar(CP_UTF8, 0, t.data(), (int)t.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, t.data(), (int)t.size(), o.data(), (int)o.size()); return o; }
// Is anything running from the game's folder besides this?
static uint64_t game_since = 0;  // when it was started, by the clock of files. 0: not known
static bool game_running() {
    const wstring base = low(home_.wstring()) + L"\\";
    game_since = 0; bool on = false; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e{}; e.dwSize = sizeof e;
    for (BOOL b = Process32FirstW(s, &e); b; b = Process32NextW(s, &e)) {
        if (e.th32ProcessID == GetCurrentProcessId()) continue;
        const bool runner = low(e.szExeFile) == L"vodka.exe"; if (runner) on = true;
        if (HANDLE q = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID)) {
            wchar_t b[2048]; DWORD n = 2048;
            if (QueryFullProcessImageNameW(q, 0, b, &n)) { const wstring p = low(wstring(b, n)); if (runner || p.compare(0, base.size(), base) == 0) { on = true; FILETIME a, b2, c, d; if (GetProcessTimes(q, &a, &b2, &c, &d)) if (const uint64_t t = (uint64_t)a.dwHighDateTime << 32 | a.dwLowDateTime; !game_since || t < game_since) game_since = t; } }
            CloseHandle(q);
        }
    }
    CloseHandle(s); return on;
}
static void tray(bool on) {
    NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = win; n.uID = 1; n.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE; n.uCallbackMessage = WM_APP + 3;
    n.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1)); wcscpy(n.szTip, L"Vice Wraps: adds your new decals when you close the game");
    Shell_NotifyIconW(on ? NIM_ADD : NIM_DELETE, &n);
}
static void quietly() {  // the game comes first
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
}
static wstring after;  // what to say when the stickers are made
static bool gave_up = false, live = false;  // live: the game runs and gets the wrap now
static bool make_wraps(const fs::path& root, Report& r); static bool wraps_are_old(const fs::path& root); static void look_at_wrap();
static void update_stickers(const wstring& what) {
    after = what; if (!what.empty()) gave_up = false;
    if (working) { waiting = true; SetTimer(win, 1, 2000, nullptr); return; }
    if (game_running()) {
        const bool later = stickers_are_old(home_), now = !gave_up && wraps_are_old(home_); if (later) { waiting = true; SetTimer(win, 1, 2000, nullptr); } else { waiting = false; KillTimer(win, 1); }
        if (now) {  // a wrap can change while you play
            if (!what.empty()) say(L"Painting it. Your game gets it in a moment.", GREEN); live = working = true; InvalidateRect(win, nullptr, FALSE); if (worker.joinable()) worker.join();
            worker = std::thread([] { auto* r = new Report; bool ok = false; try { ok = make_wraps(home_, *r); } catch (const std::exception& e) { r->problem = e.what(); } PostMessageW(win, WM_APP, ok, (LPARAM)r); }); return;
        }
        if (!what.empty()) say(what + (later ? L" The game gets it when you close it, so keep playing." : L" Your game has it."), GREEN); return;
    }
    if (!what.empty()) say(what, GREEN);
    waiting = false; KillTimer(win, 1); working = true; InvalidateRect(win, nullptr, FALSE);
    if (worker.joinable()) worker.join();
    worker = std::thread([] {
        quietly(); auto* r = new Report; bool ok = false;
        try { ok = make_stickers(home_, *r) && make_wraps(home_, *r); } catch (const std::exception& e) { r->problem = e.what(); }
        PostMessageW(win, WM_APP, ok, (LPARAM)r);
    });
}
static void quit() { if (hidden) tray(false); DestroyWindow(win); }
static bool told_ready = true; static void ready_words(const wchar_t* how);
static void finished(bool ok, Report* r) {
    working = false; if (worker.joinable()) worker.join(); const bool was_live = live; live = false;
    gave_up = !ok;
    if (!r->problem.empty()) { wstring p = wide(r->problem); for (wchar_t& c : p) if (c == L'\n') c = L' '; say((ok ? L"Some pictures were left out: " : L"") + p, RED); }
    else if (was_live) say(L"Your game has it now. If the wrap is on the car, it changes by itself.", GREEN);
    else if (!after.empty() && !waiting) say(after + L" It takes effect the next time you start the game.", GREEN);
    else if (!told_ready && !waiting) { told_ready = true; ready_words(L"Done"); }
    delete r; if (!waiting) after.clear(); list_stickers(); InvalidateRect(win, nullptr, FALSE);
    if (waiting) return;  // another one came in meanwhile: the timer does it
    if (hidden) quit();
}
static void fresh_icon() {  // Windows keeps the picture a program had before. Once for each new icon it is told to look again.
    std::error_code e; const fs::path did = own_folder() / L"icon_2.txt"; if (fs::exists(did, e)) return; wchar_t me[2048]; if (!GetModuleFileNameW(nullptr, me, 2048)) return;
    SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, me, nullptr); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr); fs::create_directories(did.parent_path(), e); std::ofstream(did) << "The icon was shown to Windows.\n";
}
static void old_decals() {  // the files of the decals that were stuck on in tiles, before 0.21. Asked once.
    std::error_code e; const fs::path no = home_ / L"scripts" / L"vice_wraps" / L"keep_old_decals.txt"; if (!fs::exists(home_ / L"scripts" / L"decal_test.luau", e) || fs::exists(no, e) || game_running()) return; const auto v = old_tiles(home_); if (v.empty()) return;
    if (!ask(L"There are " + std::to_wstring(v.size()) + L" files of the old stick-on decals here (vst_... in mods\\stream\\addon and mods\\textures).\n\nNothing uses them since 0.21, but they take up most of the room the game has for new models, and it can crash when that runs out.\n\nDelete them? Your decals and wraps in My Decals stay.", true)) { fs::create_directories(no.parent_path(), e); std::ofstream(no) << "Delete this file to be asked again.\n"; return; }
    size_t n = 0; for (auto& f : v) n += fs::remove(f, e); say(L"The old stick-on decals are gone: " + std::to_wstring(n) + L" files.", GREEN);
}
static bool have_tool() {  // is the mod here?
    std::error_code e;
    return fs::exists(home_ / L"scripts" / L"decal_test.luau", e);
}
static void ready_words(const wchar_t* how) { std::error_code e; int n = 0; for (auto& f : fs::directory_iterator(folder / L"Wraps", e)) n += f.path().extension() == L".vww"; say(std::wstring(how) + L": " + (n == 0 ? std::wstring(L"no wraps yet. Make one here or in the game.") : (n == 1 ? std::wstring(L"your wrap is") : L"all " + std::to_wstring(n) + L" wraps are") + L" ready in the game. You can close this."), GREEN); }
static void look_around() {  // when the window opens or comes to the front
    linked = have_tool(); if (!working) look_at_wrap();
    if (linked && !working && !waiting && !gave_up && (stickers_are_old(home_) || wraps_are_old(home_))) { list_stickers(); update_stickers(L""); if (working) { say(L"Getting your wraps ready for the game. Keep this open until it says Done.", TEXT); told_ready = false; } }
    else if (static bool first = true; first && linked && !working && !waiting) { first = false; ready_words(L"Nothing to do"); }
}
static void count_cars() { if (linked) count_shapes(home_, cars_ready, cars_all); }
static void measure_cars() {
    if (measuring) { if (ask(L"Stop scanning cars? The ones that are done are kept.")) stop_cars = true; return; }
    if (game_running()) { say(L"Close the game first. Scanning the cars reads its files and keeps your PC busy for a few minutes.", TEXT); return; }
    const bool all = cars_all && cars_ready == cars_all;
    if (!ask(all ? L"Every car is scanned. Scan them again? Only needed after a game update. It takes about 10 minutes." : L"Scan every car in the game in 3D? After that each one opens right away, and decals fit it exactly.\n\nIt takes about 10 minutes and 1 GB on your drive, and you can keep using this window. It only reads the game, and gets OpenRAGE (free) from GitHub if it isn't there yet.")) return;
    measuring = true; stop_cars = false; { std::lock_guard<std::mutex> l(guard); part = -1; part_text = L"Starting"; }
    if (measurer.joinable()) measurer.join();
    measurer = std::thread([all] {
        quietly(); auto* r = new Report; bool ok = false; r->stop = &stop_cars;
        r->progress = [](double p, const std::string& t) { { std::lock_guard<std::mutex> l(guard); part = p; part_text = wide(t); } PostMessageW(win, WM_APP + 1, 0, 0); };
        try { ok = make_shapes(home_, all, *r); } catch (const std::exception& e) { r->problem = e.what(); }
        PostMessageW(win, WM_APP + 2, ok, (LPARAM)r);
    });
    InvalidateRect(win, nullptr, FALSE);
}
static void measured(bool ok, Report* r) {
    measuring = false; if (measurer.joinable()) measurer.join(); count_cars();
    if (stop_cars) say(L"Stopped. The cars that were done are kept.");
    else if (!ok) say(wide(r->problem), RED);
    else if (r->made < r->all) say(L"Scanned " + std::to_wstring(r->made) + L" of " + std::to_wstring(r->all) + L" cars. The rest keep the rough fit; \"Car Shapes log.txt\" says why.", TEXT);
    else say(r->scans ? L"Every car is scanned. \"Car Scans 1.zip\"" + wstring(r->scans > 1 ? L" to " + std::to_wstring(r->scans) : L"") + L" are in your game folder." : wstring(L"Every car is scanned."), GREEN);
    delete r; InvalidateRect(win, nullptr, FALSE);
}
static void to_bin(const std::vector<fs::path>& v) {
    wstring d; for (auto& p : v) d += p.wstring() + wstring(1, L'\0'); d += L'\0';
    SHFILEOPSTRUCTW op{}; op.hwnd = win; op.wFunc = FO_DELETE; op.pFrom = d.c_str(); op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    SHFileOperationW(&op);
}
static void old_programs() {  // this one replaces them
    if (!linked) return;
    std::vector<fs::path> v; wstring names; std::error_code e;
    for (auto n : {L"Make Stickers.exe", L"Make Car Shapes.exe", L"Decal Designer.exe", L"Sticker Studio.exe", L"Vice Wraps Car Try-Out.exe"}) if (fs::exists(home_ / n, e)) { v.push_back(home_ / n); names += wstring(L"\n   ") + n; }
    if (!v.empty() && ask(L"This program now does everything these did:" + names + L"\n\nMove them to the Recycle Bin?")) to_bin(v);
}
static void save_as() {  // without the mod: a PNG, anywhere
    static wchar_t b[4096]; const wstring n = clean(name); wcsncpy(b, (n.empty() ? L"Decal" : n).c_str(), 4000);
    OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFile = b; o.nMaxFile = 4096; o.lpstrDefExt = L"png"; o.lpstrFilter = L"PNG picture\0*.png\0"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&o)) return;
    std::vector<uint8_t> q; int w, h;
    if (!finish_all(q, w, h)) { say(blank ? L"The decal is still empty. Add a shape or text first." : L"There's nothing left of the picture. Press Undo.", RED); return; }
    dist_old = true;
    if (!png(b, q, w, h)) { say(L"I couldn't save it there.", RED); return; }
    dirty = false; say(L"Saved \"" + fs::path(b).filename().wstring() + L"\".", GREEN);
}
static void stop_typing();
static void send() {
    stop_typing();
    if (pic.empty()) return;
    if (!linked) { save_as(); return; }
    const wstring n = clean(name);
    if (n.empty()) { say(L"Give the decal a name first.", RED); return; }
    const fs::path to = folder / (n + L".png");
    std::error_code e;
    const bool same = !opened.empty() && low(fs::path(opened).stem().wstring()) == low(n);
    if (!same && fs::exists(to, e) && !ask(L"There's already a decal called \"" + n + L"\". Replace it?")) return;
    if (!same && !fs::exists(to, e) && thumbs.size() >= 24) { say(L"You have 24 decals, the most the game has room for. Remove one first.", RED); return; }
    std::vector<uint8_t> o; int w, h;
    if (!finish_all(o, w, h)) { say(blank ? L"The decal is still empty. Add a shape or text first." : L"There's nothing left of the picture. Press Undo.", RED); return; }
    dist_old = true;
    fs::create_directories(folder, e);
    if (!png(to, o, w, h)) { say(L"I couldn't save into My Decals.", RED); return; }
    if (same && low(fs::path(opened).extension().wstring()) != L".png") DeleteFileW(opened.c_str());  // a JPG with this name is now a PNG
    { std::vector<uint8_t> made; if (slurp(to, made)) write_all(editable(to), project::save(state(), project::check(made), encode)); }  // to change it again later
    if (same) if (const fs::path was = editable(fs::path(opened)); was != editable(to)) DeleteFileW(was.c_str());
    opened = to.wstring(); dirty = false; name = n; drop_autosave();
    list_stickers(); update_stickers(L"\"" + n + L"\" is saved.");
}
static void remove_sticker(int i) {
    if (i < 0 || i >= (int)thumbs.size() || !linked) return;
    const fs::path f = thumbs[i].file;
    if (!ask(L"Remove \"" + f.stem().wstring() + L"\" from the game? The picture goes to the Recycle Bin.")) return;
    { std::vector<fs::path> gone{f}; std::error_code x; if (fs::exists(editable(f), x)) gone.push_back(editable(f)); to_bin(gone); }
    std::error_code e;
    if (fs::exists(f, e)) { say(L"I couldn't remove that decal.", RED); return; }
    if (low(opened) == low(f.wstring())) opened.clear();
    const wstring n = f.stem().wstring();
    list_stickers(); update_stickers(L"\"" + n + L"\" is in the Recycle Bin.");
}

// ---- drawing: every control is drawn and answers clicks from the same list ----
struct Hit { G::RectF r; int id; double lo = 0, hi = 0; double* value = nullptr; };
static int grip = -1; static Pt grip_at; static Layer grip_was;  // what is being dragged: 0..7 a handle, 8 turning, 9 the whole thing
static std::vector<Hit> hits; static bool stroking = false, panning = false;
struct Tip { G::RectF r; wstring t; };
static std::vector<Tip> tips; static int tip_now = -1;  // names of icons, and which one the mouse is on
static int over = -1, held = -1; static double* held_value = nullptr; static double held_lo, held_hi; static G::RectF held_r;
static POINT mouse{-1, -1};
static bool typing = false; static size_t caret = 0;
enum { B_OPEN = 1, B_PASTE, B_REMOVE, B_GAPS, B_WAND, B_ERASE, B_RESTORE, B_UNDO, B_REDO, B_FIT, B_SEND, B_NAME, S_TOL, S_BRUSH, S_EDGE, B_LEFT, B_RIGHT, B_FOLDER, B_CARS, B_TOP,
    B_LAYERS, B_PICTURE, B_LIFT, B_MAGNET, B_LINE_UP, B_LINE_UP_LAST = B_LINE_UP + 5, B_NEW, B_CUT, B_CREATE, B_SHAPE, B_TEXT, B_WORDS, B_FONT, B_BOLD, B_ITALIC, B_PULL, B_FLIPX, B_FLIPY, B_COPY, B_DELETE, B_UP, B_DOWN, B_MERGE, B_STRAIGHT, B_FILL, B_FADE, B_LINE, B_HOLE, B_NOTHING, B_FONTS_UP, B_FONTS_DOWN,
    S_COLOR, S_MORE, S_BEND, S_WAVE, S_TAPER, S_SLANT, S_TURN,
    B_ADJUST = 82, B_ROUND, B_SHADED, B_PLAIN, B_FROM, B_TO, S_SOLID, S_HUE, S_VIVID, S_LIGHT, S_CONTRAST, S_SHARP, S_OVER, S_ANGLE, S_MIDDLE, P_PAINT = 100, P_EDGE = 120, P_COLOR = 140, P_PAIR = 160, P_SWAP = 170, L_SHAPE = 200, L_FONT = 3000, L_ROW = 5000, L_EYE = 5500, L_LOCK = 6000, T_OPEN = 1000, T_REMOVE = 2000 };
static const struct { const wchar_t* n; Rgb c; } PAINTS[] = {{L"Checkerboard", {}}, {L"White", {236, 236, 234}}, {L"Silver", {150, 155, 162}}, {L"Black", {22, 22, 25}}, {L"Red", {165, 18, 26}}, {L"Blue", {20, 58, 140}}, {L"Yellow", {236, 178, 20}}};
static const Rgb EDGES[] = {{255, 255, 255}, {16, 16, 18}, {214, 32, 36}, {30, 96, 210}, {246, 200, 36}};

static const Rgb COLORS[] = {{255, 255, 255}, {190, 196, 204}, {110, 116, 126}, {16, 16, 18}, {214, 32, 36}, {255, 106, 26}, {255, 190, 30}, {255, 236, 90},
    {90, 200, 60}, {20, 130, 80}, {30, 210, 200}, {60, 160, 255}, {30, 74, 200}, {122, 43, 214}, {255, 46, 147}};
static Rgb custom{255, 122, 92};
static bool words = false, fresh = false; static wstring words_now;  // typing on a text layer; fresh: the first key replaces what is there
static wstring& field() { return car_on ? car_field() : words ? words_now : name; }
static void stop_typing() {
    if (car_on) { typing = false; car_stop_typing(); return; }
    if (words) { words = false; if (sel >= 0 && sel < (int)lay.size() && lay[sel].kind == layers::WORDS && lay[sel].text.find_first_not_of(L' ') == wstring::npos) { lay.erase(lay.begin() + sel); sel = -1; } commit(); }
    typing = false;
}
static void retype() { if (Layer* l = chosen()) { const Layer was = *l; l->text = words_now; layers::reword(*l, was); changed(); } }
static void type_words(bool new_one) { if (Layer* l = chosen(); l && l->kind == layers::WORDS) { if (!new_one) snap(); words = typing = true; fresh = new_one; words_now = l->text; caret = words_now.size(); } }

static const wchar_t* font_name() {
    static const wchar_t* n = [] { for (auto f : {L"Segoe UI", L"Tahoma", L"Arial"}) { G::FontFamily q(f); if (q.IsAvailable()) return f; } return L"Arial"; }();
    return n;
}
struct Painter {
    G::Graphics& g;
    static void path(G::GraphicsPath& p, G::RectF r, float q) { q = min({q, r.Width / 2, r.Height / 2}); const float d = max(q * 2, .1f); p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90); p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90); p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90); p.CloseFigure(); }
    void box(G::RectF r, G::Color c, double q = 7) { G::GraphicsPath p; path(p, r, (float)(q * dpi)); G::SolidBrush b(c); g.FillPath(&b, &p); }
    void ring(G::RectF r, G::Color c, double q, double w) { G::GraphicsPath p; path(p, r, (float)(q * dpi)); G::Pen b(c, (float)(w * dpi)); g.DrawPath(&b, &p); }
    void text(const wstring& s, G::RectF r, double size, G::Color c, int align = 0, bool bold = false) {
        G::Font f(font_name(), (float)(size * dpi), bold ? G::FontStyleBold : G::FontStyleRegular, G::UnitPixel);
        G::StringFormat o(G::StringFormat::GenericTypographic()); o.SetFormatFlags(G::StringFormatFlagsNoWrap); o.SetTrimming(G::StringTrimmingEllipsisCharacter);
        o.SetAlignment(align == 1 ? G::StringAlignmentCenter : align == 2 ? G::StringAlignmentFar : G::StringAlignmentNear); o.SetLineAlignment(G::StringAlignmentCenter);
        G::SolidBrush b(c); g.DrawString(s.c_str(), (int)s.size(), &f, r, &o, &b);
    }
    float width(const wstring& s, double size) {
        if (s.empty()) return 0;
        G::Font f(font_name(), (float)(size * dpi), G::FontStyleRegular, G::UnitPixel); G::StringFormat o(G::StringFormat::GenericTypographic()); o.SetFormatFlags(G::StringFormatFlagsNoWrap | G::StringFormatFlagsMeasureTrailingSpaces);
        G::RectF q; g.MeasureString(s.c_str(), (int)s.size(), &f, G::PointF(0, 0), &o, &q); return q.Width;
    }
    void icon(int n, float x, float y, double size, G::Color c, double thick = 2) {  // its middle
        const float k = (float)(size * dpi / 480); const short* p = icons::LINES[n]; G::GraphicsPath q; std::vector<G::PointF> l;
        for (;;) {
            if (*p == -1 && l.empty()) break;
            if (*p == -1) { if (l.size() == 1 || (l.size() == 2 && l[0].Equals(l[1]))) l = {l[0], {l[0].X + .01f, l[0].Y}}; q.StartFigure(); q.AddLines(l.data(), (int)l.size()); if (l.size() > 2 && std::hypot(l[0].X - l.back().X, l[0].Y - l.back().Y) < .1f) q.CloseFigure(); l.clear(); ++p; continue; }
            l.push_back({x + (p[0] - 240) * k, y + (p[1] - 240) * k}); p += 2;
        }
        G::Pen n2(c, (float)(thick * size / 24 * dpi)); n2.SetLineJoin(G::LineJoinRound); n2.SetStartCap(G::LineCapRound); n2.SetEndCap(G::LineCapRound); g.DrawPath(&n2, &q);
    }
    void icon(int n, G::RectF r, double size, G::Color c) { icon(n, r.X + r.Width / 2, r.Y + r.Height / 2, size, c); }
    void pill(G::RectF r, double q = 11, bool light = true) {  // what is on: pink to orange, with light around it
        if (light) for (int i = 4; i >= 1; --i) { const float o = (float)(i * 1.9 * dpi); box({r.X - o, r.Y - o, r.Width + 2 * o, r.Height + 2 * o}, G::Color(15, 255, 70, 140), q + i * 1.9); }
        G::GraphicsPath p; path(p, r, (float)(q * dpi)); G::LinearGradientBrush b(G::PointF(r.X - 1, r.Y), G::PointF(r.GetRight() + 1, r.Y + r.Height * .3f), G::Color(255, 255, 46, 147), WARM); b.SetWrapMode(G::WrapModeTileFlipXY); g.FillPath(&b, &p);
    }
    // A button with an icon, words or both. name: what shows when the mouse is on it.
    enum { PLAIN, ON, SOFT, DANGER };
    void ib(int id, int n, G::RectF r, const wchar_t* name, int kind = PLAIN, bool can = true, const wstring& words = L"", double size = 18, double q = 11) {
        const bool h = can && over == id; const G::Color c = !can ? G::Color(255, 74, 84, 104) : kind == ON ? G::Color(255, 255, 255, 255) : kind == SOFT ? (h ? G::Color(255, 255, 255, 255) : BLUE) : kind == DANGER ? (h ? G::Color(255, 255, 255, 255) : RED) : h ? TEXT : G::Color(255, 197, 206, 222);
        if (kind == ON) pill(r, q, can); else box(r, !can ? G::Color(255, 28, 33, 46) : kind == SOFT ? (h ? G::Color(255, 112, 48, 82) : TINT) : kind == DANGER ? (h ? G::Color(255, 205, 58, 62) : G::Color(255, 51, 34, 43)) : h ? HOVER : BOX, q);
        if (words.empty()) icon(n, r, size, c);
        else {
            const double t = size > 19 ? 14.5 : 12.5; const float w = width(words, t) * 1.06f, all = w + S(size + 7), x = r.X + (r.Width - all) / 2;
            icon(n, x + S(size / 2), r.Y + r.Height / 2, size, c); text(words, {x + S(size + 7), r.Y, w + S(8), r.Height}, t, c, 0, true);
        }
        if (can) hits.push_back({r, id}); if (name) tips.push_back({r, name});
    }
    // An icon, a slider and its value. act: it isn't where it started, so its icon lights up.
    void line_slider(int id, int n, const wchar_t* name, const wstring& v, double y0, double lo, double hi, double* value, bool act) {
        const G::RectF q((float)S(32), (float)S(y0), (float)S(22), (float)S(22)); box(q, act ? TINT : BOX, 7); icon(n, q.X + q.Width / 2, q.Y + q.Height / 2, 15, act ? BLUE : G::Color(255, 160, 172, 194), 2.3); tips.push_back({q, name});
        text(v, {(float)S(204), (float)S(y0), (float)S(40), (float)S(22)}, 11.5, DIM, 2);
        const G::RectF r((float)S(60), (float)S(y0), (float)S(146), (float)S(22)); const float y = r.Y + r.Height / 2, k = (float)S(6.5), kk = (float)S(7), span = r.Width - 2 * kk;
        const float x = r.X + kk + span * (float)std::clamp((*value - lo) / (hi - lo), 0., 1.), z = r.X + kk + span * (float)std::clamp(-lo / (hi - lo), 0., 1.);
        box({r.X, y - S(2), r.Width, (float)S(4)}, G::Color(255, 48, 56, 75), 2); if (std::fabs(x - z) > 1) box({min(x, z), y - S(2), std::fabs(x - z), (float)S(4)}, BLUE, 2);
        const bool h = over == id || held == id; box({x - k - S(3), y - k - S(3), 2 * k + 2 * S(3), 2 * k + 2 * S(3)}, G::Color(h ? 90 : 45, 255, 92, 143), 20); G::SolidBrush w(G::Color(255, 255, 255, 255)); g.FillEllipse(&w, x - k, y - k, 2 * k, 2 * k);
        hits.push_back({r, id, lo, hi, value});
    }
    // Two to four icons in a groove, one of them on and with its name.
    struct Tab { int id, icon; const wchar_t* name; bool on; };
    void tabs(double y, double h, std::initializer_list<Tab> l, bool names = true) {
        box({(float)S(24), (float)S(y), (float)S(228), (float)S(h)}, DARK, h / 2.9); const double wide = names ? 102 : 0, each = names ? (228 - 6 - wide - 3 * (l.size() - 1)) / (l.size() - 1) : (228 - 6 - 3 * (l.size() - 1.)) / l.size(); double x = 27;
        for (auto& t : l) { const double w = names && t.on ? wide : each; const G::RectF b((float)S(x), (float)S(y + 3), (float)S(w), (float)S(h - 6)); x += w + 3;
            if (t.on) ib(t.id, t.icon, b, nullptr, ON, true, names ? t.name : L"", 17, h / 3.6); else { if (over == t.id) box(b, BOX, h / 3.6); icon(t.icon, b, 18, over == t.id ? TEXT : DIM); hits.push_back({b, t.id}); tips.push_back({b, t.name}); }
        }
    }
    void tips_add(G::RectF r, const wchar_t* t) { tips.push_back({r, t}); }
    void card(double y, double h) { box({(float)S(24), (float)S(y), (float)S(228), (float)S(h)}, CARD, 11); }
    void field(int id, const wstring& s, G::RectF b, bool on, const wchar_t* none, bool marked) {
        box(b, DARK, 10); ring(b, on ? BLUE : over == id ? HOVER : BOX, 10, 1.5);
        const float mark = id == B_NAME ? (float)S(22) : 0; if (mark > 0) icon(icons::I_STICKER, b.X + S(18), b.Y + b.Height / 2, 15, DIM);
        const G::RectF in(b.X + S(11) + mark, b.Y, b.Width - S(22) - mark, b.Height); if (on) caret = min(caret, s.size());
        if (s.empty() && !on) text(none, in, 13.5, DIM);
        else { size_t from = 0; while (on && from < caret && width(s.substr(from, caret - from), 13.5) > in.Width - S(4)) ++from;
               if (on && marked) { G::SolidBrush c(G::Color(255, 118, 46, 84)); g.FillRectangle(&c, in.X - S(2), b.Y + S(6), min(width(s, 13.5) + S(4), in.Width), b.Height - S(12)); }
               text(s.substr(from), in, 13.5, TEXT); if (on && !marked) { const float cx = in.X + width(s.substr(from, caret - from), 13.5); G::SolidBrush c(BLUE); g.FillRectangle(&c, cx, b.Y + S(8), (float)max(1, S(1.5)), b.Height - S(16)); } }
        hits.push_back({b, id});
    }
};

static std::vector<uint32_t> bits; static HBITMAP dib; static uint32_t* dib_px; static HDC mem; static int dw, dh;
static void ready_dib() {
    if (dib && dw == cw && dh == ch) return;
    if (!mem) mem = CreateCompatibleDC(nullptr);
    BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), max(1, cw), -max(1, ch), 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    HBITMAP n = CreateDIBSection(nullptr, &b, DIB_RGB_COLORS, (void**)&dib_px, nullptr, 0); SelectObject(mem, n); if (dib) DeleteObject(dib); dib = n; dw = cw; dh = ch;
}
// The picture on the chosen paint, straight into the window's pixels.
static bool busy();
static void draw_picture() {
    const RECT r = canvas();
    const bool ring = edge > 0;
    const bool live = adj.colors() || (adj.solid < 99.5 && !lay.empty()) || any_cut(), whole = live || (ring && !lay.empty());  // the border goes around the shapes too
    if (whole && flat_old) { compose(min(1., (live && !busy() ? 1600. : 1000.) / max(pic.w, pic.h)), flat, flat_s, flat_x, flat_y); flat_old = false; dist_old = true; }
    Cutout& src = whole ? flat : pic; const double z = whole ? zoom / flat_s : zoom, X0 = whole ? ox + flat_x * zoom : ox, Y0 = whole ? oy + flat_y * zoom : oy, E = whole ? edge * flat_s : edge;
    if (ring && dist_old) { src.measure(); dist_old = false; }
    const int P = src.pad(), W = src.w + 2 * P, H = src.h + 2 * P, cell = S(9);
    const int n = z < 0.75 ? (z < 0.34 ? 4 : 2) : 1;
    const Rgb pc = PAINTS[paint].c; const int op = whole || lay.empty() ? (int)std::lround(adj.solid * 2.56) : 256;
    for (int y = r.top; y < r.bottom; ++y) for (int x = r.left; x < r.right; ++x) {
        const int q = ((x - r.left) / cell + (y - r.top) / cell) & 1 ? 52 : 40;
        int bg[3] = {pc.r, pc.g, pc.b}; if (paint == 0) { bg[0] = q; bg[1] = q + 4; bg[2] = q + 12; }
        int64_t s[3] = {}, sa = 0;
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
            const double u = (x + (i + .5) / n - X0) / z, v = (y + (j + .5) / n - Y0) / z;
            const int px = (int)std::floor(u), py = (int)std::floor(v);
            int c[3] = {}, a = 0;
            if (px >= 0 && py >= 0 && px < src.w && py < src.h) {
                if (z > 1 && z < 4) {  // smooth between pixels
                    const double fu = u - .5, fv = v - .5; const int x0 = (int)std::floor(fu), y0 = (int)std::floor(fv); const double tx = fu - x0, ty = fv - y0; double m[4] = {};
                    for (int b = 0; b < 2; ++b) for (int e = 0; e < 2; ++e) { const uint8_t* p = &src.px[((size_t)std::clamp(y0 + b, 0, src.h - 1) * src.w + std::clamp(x0 + e, 0, src.w - 1)) * 4]; const double k = (e ? tx : 1 - tx) * (b ? ty : 1 - ty) * p[3]; for (int d = 0; d < 3; ++d) m[d] += k * p[d]; m[3] += k; }
                    a = (int)std::lround(m[3]); if (m[3] > 0) for (int d = 0; d < 3; ++d) c[d] = (int)(m[d] / m[3] + .5);
                } else { const uint8_t* p = &src.px[((size_t)py * src.w + px) * 4]; c[0] = p[0]; c[1] = p[1]; c[2] = p[2]; a = p[3]; }
            }
            int e = 0;
            if (ring && px + P >= 0 && py + P >= 0 && px + P < W && py + P < H) e = Cutout::cover(src.dist[(size_t)(py + P) * W + px + P], (float)E) * (255 - a) / 255;
            const int ec[3] = {edge_color.r, edge_color.g, edge_color.b};
            if (op < 256) { a = a * op >> 8; e = e * op >> 8; }
            for (int d = 0; d < 3; ++d) s[d] += c[d] * a + ec[d] * e;
            sa += a + e;
        }
        const int t = n * n * 255; int o[3];
        for (int d = 0; d < 3; ++d) o[d] = (int)((s[d] + bg[d] * (t - sa) + t / 2) / t);
        dib_px[(size_t)y * dw + x] = (uint32_t)(o[0] << 16 | o[1] << 8 | o[2]);
    }
}
static wstring num(double v, const wchar_t* unit = L"") { return std::to_wstring((int)std::lround(v)) + unit; }
static G::RectF F(double x, double y, double w, double h) { return {(float)S(x), (float)S(y), (float)S(w), (float)S(h)}; }

// ---- the Create side ----
static G::RectF fly_r; static int font_rows = 1;
static double turn_reach() { return S(30); }
static G::PointF seen(Pt p) { return {(float)(p.x * zoom + ox), (float)(p.y * zoom + oy)}; }
static Pt spot_of(int i) {  // on the screen: 0..3 corners, 4..7 sides, 8 the one that turns it
    const Layer& l = lay[sel]; if (i < 8) { const G::PointF q = seen(layers::handle(l, i)); return {q.X, q.Y}; }
    const G::PointF q = seen(layers::handle(l, 4)); const Pt up = layers::turned({0, -turn_reach()}, l.turn); return {q.X + up.x, q.Y + up.y};
}
struct Guide { bool on = false; double at = 0; }; static Guide guide_x, guide_y;  // lines that show what a piece lines up with
static int row_held = -1, row_to = -1; static POINT row_at;  // a layer being dragged in the list
static void draw_handles(G::Graphics& g, G::RectF view) {
    g.SetClip(view);
    if (guide_x.on || guide_y.on) { const G::Color c(255, 46, 230, 214); G::Pen q(c, (float)max(1., 1.5 * dpi)), q2(G::Color(60, 46, 230, 214), (float)S(5)); const G::PointF m = seen({guide_x.at, guide_y.at}); if (guide_x.on) { g.DrawLine(&q2, m.X, view.Y, m.X, view.GetBottom()); g.DrawLine(&q, m.X, view.Y, m.X, view.GetBottom()); } if (guide_y.on) { g.DrawLine(&q2, view.X, m.Y, view.GetRight(), m.Y); g.DrawLine(&q, view.X, m.Y, view.GetRight(), m.Y); } }
    if (blank) { const G::PointF a = seen({0, 0}), b = seen({(double)pic.w, (double)pic.h}); G::Pen q(G::Color(90, 146, 156, 174), 1); q.SetDashStyle(G::DashStyleDash); g.DrawRectangle(&q, a.X, a.Y, b.X - a.X, b.Y - a.Y); }
    if (chosen()) {
        std::vector<G::PointF> q; layers::box_of(lay[sel], {zoom, ox, oy}, q); G::Pen o(G::Color(160, 0, 0, 0), (float)S(3)), n(BLUE, (float)(1.5 * dpi)); g.DrawPolygon(&o, q.data(), (int)q.size()); g.DrawPolygon(&n, q.data(), (int)q.size());
        if (!lay[sel].locked) {
        const Pt t = spot_of(8), m = spot_of(4); g.DrawLine(&n, (float)m.x, (float)m.y, (float)t.x, (float)t.y);
        G::SolidBrush w(G::Color(255, 255, 255, 255)), c(pulling ? G::Color(255, 255, 150, 60) : BLUE); const float a = (float)S(6), b = (float)(4 * dpi);
        for (int i = 8; i >= 0; --i) { const Pt h = spot_of(i); const float x = (float)h.x, y = (float)h.y; g.FillEllipse(&c, x - a, y - a, 2 * a, 2 * a); g.FillEllipse(i == 8 ? &c : &w, x - b, y - b, 2 * b, 2 * b); if (i == 8) { G::Pen k(G::Color(255, 255, 255, 255), (float)(1.4 * dpi)); g.DrawArc(&k, x - b * .8f, y - b * .8f, b * 1.6f, b * 1.6f, 0, 280); } } }
    }
    g.ResetClip();
}
static void swatches(Painter& p, double y, Rgb now, bool used) {
    bool any = false;
    for (int i = 0; i < 16; ++i) {
        const G::RectF b = F(32 + i % 8 * 26.8, y + i / 8 * 25, 22, 20); const Rgb c = i < 15 ? COLORS[i] : custom; const bool on = used && !any && c == now; any |= on;
        p.box(b, G::Color(255, c.r, c.g, c.b), 6); p.ring(b, on ? BLUE : over == P_COLOR + i ? TEXT : G::Color(255, 70, 80, 100), 6, on ? 2.5 : 1); if (i == 15) { p.icon(icons::I_PALETTE, b, 14, c.r * 3 + c.g * 6 + c.b > 1300 ? DARK : TEXT); p.tips_add(b, L"Any color"); }
        hits.push_back({b, P_COLOR + i});
    }
}
static bool low_window() { return ch / dpi < 765; }  // little room: everything a bit closer together
static double adjust_panel(Painter& p, double y) {
    using namespace icons; Adjust& a = adj; const Adjust no; const double by = low_window() ? 21 : 23.5;
    const auto line = [&](int id, int n, const wchar_t* name, const wstring& v, double lo, double hi, double* at, bool act) { p.line_slider(id, n, name, v, y, lo, hi, at, act); y += by; };
    p.card(y, by * 6 + 10); y += 6;
    line(S_SOLID, I_DROPLET, L"Opacity", num(a.solid, L"%"), 5, 100, &a.solid, a.solid < 99.5); line(S_HUE, I_PALETTE, L"Hue", num(a.hue, L"\u00B0"), -180, 180, &a.hue, a.hue); line(S_VIVID, I_DROPLETS, L"Color strength", num(a.vivid), -100, 100, &a.vivid, a.vivid);
    line(S_LIGHT, I_SUN, L"Brightness", num(a.light), -100, 100, &a.light, a.light); line(S_CONTRAST, I_CONTRAST, L"Contrast", num(a.contrast), -100, 100, &a.contrast, a.contrast); line(S_SHARP, I_FOCUS, a.sharp < 0 ? L"Softness" : L"Sharpness (left: softer)", num(std::fabs(a.sharp)), -100, 100, &a.sharp, a.sharp); y += 12;
    p.card(y, 30 + 34 + 52 + by * 3 + 16); y += 8;
    for (int i = 0; i < 8; ++i) {
        const auto& q = adjust::PAIRS[i]; const G::RectF b = F(32 + i * 26.8, y, 22, 22); const bool on = a.over > .5 && q.a == a.from && q.b == a.to; G::GraphicsPath o; Painter::path(o, b, (float)S(6));
        G::LinearGradientBrush f(G::PointF(b.X, b.Y - 1), G::PointF(b.X, b.GetBottom() + 1), G::Color(255, q.a.r, q.a.g, q.a.b), G::Color(255, q.b.r, q.b.g, q.b.b)); p.g.FillPath(&f, &o); p.ring(b, on ? BLUE : over == P_PAIR + i ? TEXT : G::Color(255, 70, 80, 100), 6, on ? 2.5 : 1); hits.push_back({b, P_PAIR + i}); p.tips_add(b, (wstring(q.n) + L" gradient").c_str());
    } y += 30;
    for (int i = 0; i < 2; ++i) {  // the two ends, in their colors
        const Rgb c = i ? a.to : a.from; const G::RectF b = F(32 + i * 54, y, 50, 27); p.box(b, G::Color(255, c.r, c.g, c.b), 8); p.ring(b, grad_of == i ? BLUE : over == B_FROM + i ? TEXT : G::Color(255, 70, 80, 100), 8, grad_of == i ? 2.5 : 1);
        p.text(i ? L"to" : L"from", b, 11, c.r * 3 + c.g * 6 + c.b > 1300 ? DARK : TEXT, 1, true); hits.push_back({b, B_FROM + i}); p.tips_add(b, i ? L"The color it ends with" : L"The color it starts with");
    }
    p.ib(B_ROUND, I_CIRCLE_DOT, F(140, y, 50, 27), L"Round: from the middle out", a.round ? Painter::ON : Painter::PLAIN, true, L"", 16, 8); p.ib(B_SHADED, I_BLEND, F(194, y, 50, 27), L"Tint: keep light and dark parts", a.shaded ? Painter::ON : Painter::PLAIN, true, L"", 16, 8); y += 34;
    swatches(p, y, grad_of ? a.to : a.from, a.over > .5); y += 51;
    line(S_OVER, I_BLEND, L"Gradient amount", a.over < .5 ? L"Off" : num(a.over, L"%"), 0, 100, &a.over, a.over > .5); line(S_ANGLE, I_ROTATE_CW, L"Gradient angle", num(a.angle, L"\u00B0"), -180, 180, &a.angle, a.angle); line(S_MIDDLE, I_MOVE_VERTICAL, L"Where its middle is", num(a.middle, L"%"), 5, 95, &a.middle, a.middle != 50); y += 15;
    p.ib(B_PLAIN, I_ROTATE_CCW, F(24, y, 228, 30), nullptr, Painter::PLAIN, !(a == no), L"Reset", 16); return y + 30;
}
static bool line_up_left() { return ch / dpi >= 779; }
static void line_up_row(Painter& p, double x, double y, double each) {
    using namespace icons; static const int I[] = {I_ALIGN_START_VERTICAL, I_ALIGN_CENTER_VERTICAL, I_ALIGN_END_VERTICAL, I_ALIGN_START_HORIZONTAL, I_ALIGN_CENTER_HORIZONTAL, I_ALIGN_END_HORIZONTAL}; static const wchar_t* N[] = {L"Line up left edges", L"Line up centers", L"Line up right edges", L"Line up tops", L"Line up middles", L"Line up bottoms"};
    const bool can = chosen() && !lay[sel].locked; for (int i = 0; i < 6; ++i) p.ib(B_LINE_UP + i, I[i], F(x + i * each, y, each - 3, 27), N[i], 0, can, L"", 15, 8);
    p.ib(B_MAGNET, I_MAGNET, F(x + 6 * each, y, each - 3, 27), magnet ? L"Snapping is on (hold Alt to move freely)" : L"Snapping is off", magnet ? Painter::ON : 0, true, L"", 15, 8);
}
static double create_panel(Painter& p, double y) {
    using namespace icons; const bool low_ = low_window(); const double by = low_ ? 20.5 : 23, gap = low_ ? 5 : 8, in = low_ ? 5 : 8;
    p.ib(B_SHAPE, I_SHAPES, F(24, y, 73, 34), L"Add a shape", fly == 1 ? Painter::ON : Painter::SOFT, true, L"+"); p.ib(B_TEXT, I_TYPE, F(101.5, y, 73, 34), L"Add text", Painter::SOFT, true, L"+"); p.ib(B_PICTURE, I_IMAGE_PLUS, F(179, y, 73, 34), L"Add a picture (or drop or paste one here)", Painter::SOFT); y += 34 + gap;
    Layer* l = chosen();
    if (!l) {
        const wchar_t* T[] = {L"Click a shape or text to change it.", L"Corners resize it, sides stretch it,", L"and the dot above turns it."};
        for (auto t : T) { p.text(t, F(28, y, 224, 18), 12.5, DIM); y += 19; } y += 8;
        if (!pic.empty() && !blank) { p.ib(B_LIFT, I_VECTOR_SQUARE, F(24, y, 228, 34), L"Then it can be stretched, bent and distorted, and its colors swapped", Painter::SOFT, true, L"Reshape the Picture"); y += 40; }
        if (!lay.empty()) { p.ib(B_MERGE, I_MERGE, F(24, y, 228, 32), L"Makes one picture of it, so Cut Out works on it all", Painter::PLAIN, true, L"Merge"); y += 34; }
        return y - 18;
    }
    if (l->kind == layers::WORDS) {
        p.card(y, 2 * in + 65); y += in;
        p.field(B_WORDS, words ? words_now : l->text, F(32, y, 212, 30), typing && words, L"Type something", fresh); y += 35;
        const G::RectF b = F(32, y, 144, 30); p.box(b, over == B_FONT || fly == 2 ? HOVER : DARK, 10);
        if (const auto* f = layers::family(l->font)) { G::Font n(f, (float)S(14), layers::style_of(f, false, false), G::UnitPixel); G::StringFormat o(G::StringFormat::GenericTypographic()); o.SetFormatFlags(G::StringFormatFlagsNoWrap); o.SetLineAlignment(G::StringAlignmentCenter); G::SolidBrush t(TEXT); const G::RectF q(b.X + S(9), b.Y, b.Width - S(27), b.Height); p.g.SetClip(q); p.g.DrawString(l->font.c_str(), -1, &n, q, &o, &t); p.g.ResetClip(); }
        p.icon(I_CHEVRON_RIGHT, b.GetRight() - S(12), b.Y + b.Height / 2, 15, DIM); hits.push_back({b, B_FONT}); p.tips_add(b, L"Fonts");
        p.ib(B_BOLD, I_BOLD, F(180, y, 30, 30), L"Bold", l->bold ? Painter::ON : Painter::PLAIN, true, L"", 15, 9); p.ib(B_ITALIC, I_ITALIC, F(214, y, 30, 30), L"Italic", l->italic ? Painter::ON : Painter::PLAIN, true, L"", 15, 9); y += 30 + in + gap;
    }
    const bool image = l->kind == layers::PICTURE; const int tab = l->cut ? 3 : colors_of;
    p.card(y, in + 30 + 52 + by * 2 + in); { const double y0 = y + in; const wchar_t* N[] = {image ? L"Opacity, and one color over it" : L"Fill", image ? L"Two colors over it" : L"Fade into a second color", image ? L"Swap its colors" : L"Outline and glow", L"Cut: a hole in everything under it"}; const int I[] = {I_PAINT_BUCKET, I_BLEND, image ? I_REPLACE : I_SQUARE, I_SCISSORS_LINE_DASHED};
      p.box(F(32, y0, 212, 26), DARK, 9); for (int i = 0; i < 4; ++i) { const G::RectF b = F(34 + i * 52.3, y0 + 2, 51, 22); if (tab == i) p.ib(B_FILL + i, I[i], b, N[i], Painter::ON, true, L"", 15, 7); else { p.icon(I[i], b, 16, over == B_FILL + i ? TEXT : DIM); hits.push_back({b, B_FILL + i}); p.tips_add(b, N[i]); } } } y += in + 31;
    const double big = max(12., min(pic.w, pic.h) / 12.);
    if (tab == 3) {
        p.text(L"It cuts its shape out of every", F(34, y + 2, 212, 18), 12.5, DIM); p.text(L"layer under it. Pick another tab", F(34, y + 20, 212, 18), 12.5, DIM); p.text(L"to turn it back.", F(34, y + 38, 212, 18), 12.5, DIM);
        p.line_slider(S_COLOR, I_DROPLET, L"How deep it cuts", num(l->seen, L"%"), y + 50 + by * .6, 0, 100, &l->seen, l->seen < 99.5);
    } else if (image && tab == 2) {
        const auto& own = l->pic->colors; const int n = (int)own.size(); swap_of = std::clamp(swap_of, 0, max(0, n - 1));
        for (int i = 0; i < n; ++i) {  // each of its main colors, and under it what it is now
            const Rgb c = i < (int)l->swaps.size() ? l->swaps[i] : own[i]; const G::RectF b = F(32 + i * 35.8, y + 50, 32, by * 2 - 4); p.box(b, G::Color(255, c.r, c.g, c.b), 8);
            if (!(c == own[i])) p.box({b.X + S(3), b.Y + S(3), (float)S(9), (float)S(9)}, G::Color(255, own[i].r, own[i].g, own[i].b), 4);
            p.ring(b, i == swap_of ? BLUE : over == P_SWAP + i ? TEXT : G::Color(255, 70, 80, 100), 8, i == swap_of ? 2.5 : 1); hits.push_back({b, P_SWAP + i}); p.tips_add(b, L"Pick this color, then its new one above");
        }
        swatches(p, y, swap_of < (int)l->swaps.size() ? l->swaps[swap_of] : Rgb{}, n > 0);
    } else {
        const Rgb now = tab == 0 ? l->fill : tab == 1 ? l->fade : l->line; const bool used = image ? l->paint > 0 && (tab == 0 || l->faded > 0) : tab == 0 || (tab == 1 ? l->faded > 0 : l->width > 0 || l->glow > 0);
        swatches(p, y, now, used); const double q = y + 50;
        if (tab == 0) { p.line_slider(S_COLOR, I_DROPLET, L"Opacity", num(l->seen, L"%"), q, 0, 100, &l->seen, l->seen < 99.5); if (image) p.line_slider(S_MORE, I_PAINT_BUCKET, L"How much the color covers it", l->paint < .5 ? L"Off" : num(l->paint, L"%"), q + by, 0, 100, &l->paint, l->paint > .5); else p.line_slider(S_MORE, I_PAINT_BUCKET, L"Opacity of the inside", num(l->solid, L"%"), q + by, 0, 100, &l->solid, l->solid < 99.5); }
        else if (tab == 1) { p.line_slider(S_COLOR, I_BLEND, L"Fade amount", l->faded < .5 ? L"Off" : num(l->faded, L"%"), q, 0, 100, &l->faded, l->faded > .5); p.line_slider(S_MORE, I_ROTATE_CW, L"Fade angle", num(l->angle, L"\u00B0"), q + by, -180, 180, &l->angle, l->angle); }
        else { p.line_slider(S_COLOR, I_SQUARE, L"Outline width", l->width < .3 ? L"Off" : num(l->width), q, 0, big, &l->width, l->width > .3); p.line_slider(S_MORE, I_SUN, L"Glow", l->glow < .3 ? L"Off" : num(l->glow), q + by, 0, big * 1.5, &l->glow, l->glow > .3); }
    }
    y += 50 + by * 2 + in + 1 + gap;
    p.card(y, by * 5 + in + 2); y += in - 1;
    p.line_slider(S_BEND, I_SPLINE, L"Bend", num(l->bend), y, -100, 100, &l->bend, l->bend); y += by;
    p.line_slider(S_WAVE, I_WAVES, L"Wave", num(l->wave), y, -100, 100, &l->wave, l->wave); y += by;
    p.line_slider(S_TAPER, I_TRIANGLE, L"Taper", num(l->taper), y, -95, 95, &l->taper, l->taper); y += by;
    p.line_slider(S_SLANT, I_ITALIC, L"Slant", num(l->slant), y, -100, 100, &l->slant, l->slant); y += by;
    p.line_slider(S_TURN, I_ROTATE_CW, L"Turn", num(l->turn, L"\u00B0"), y, -180, 180, &l->turn, l->turn); y += by + 3 + gap;
    const double tall = low_ ? 26 : 29; const auto four = [&](int i, int id, int n, const wchar_t* s, int kind, bool can) { p.ib(id, n, F(24 + i * 58, y, 54, tall), s, kind, can, L"", 17, 9); };
    four(0, B_PULL, I_VECTOR_SQUARE, L"Distort: pull each corner by itself", pulling ? Painter::ON : Painter::PLAIN, true); four(1, B_FLIPX, I_FLIP_VERTICAL_2, L"Flip left and right", l->flip_x ? Painter::ON : Painter::PLAIN, true); four(2, B_FLIPY, I_FLIP_HORIZONTAL_2, L"Flip upside down", l->flip_y ? Painter::ON : Painter::PLAIN, true); four(3, B_STRAIGHT, I_ROTATE_CCW, L"Reset its shape", Painter::PLAIN, true); y += tall + 5;
    four(0, B_COPY, I_COPY, L"Copy (Ctrl+D)", Painter::PLAIN, true); four(1, B_UP, I_BRING_TO_FRONT, L"Forward", Painter::PLAIN, sel + 1 < (int)lay.size()); four(2, B_DOWN, I_SEND_TO_BACK, L"Back", Painter::PLAIN, sel > 0); four(3, B_DELETE, I_TRASH_2, L"Delete", Painter::DANGER, true); y += tall;
    if (line_up_left()) { y += 6; line_up_row(p, 24, y, 32.9); y += 27; }
    return y;
}
static void draw_list(Painter& p, G::RectF view) {
    if (fly == 1) {
        const double c = 66, w = c * 5 + 20, h = 72 * 4 + 20; fly_r = {view.X + S(8), view.Y + S(8), (float)S(w), (float)S(h)};
        p.box({fly_r.X + S(2), fly_r.Y + S(4), fly_r.Width, fly_r.Height}, G::Color(110, 0, 0, 0), 12); p.box(fly_r, PANEL, 10); p.ring(fly_r, HOVER, 10, 1); hits.push_back({fly_r, B_NOTHING});
        for (int i = 0; i < layers::SHAPES; ++i) {
            const G::RectF b(fly_r.X + S(10 + i % 5 * c), fly_r.Y + S(10 + i / 5 * 72.), (float)S(c - 4), (float)S(68)); if (over == L_SHAPE + i) p.box(b, HOVER, 7);
            Layer l; l.kind = i; const double a = layers::shape_aspect(i); l.h = S(min(32., 46 / a)); l.w = l.h * a; l.x = b.X + b.Width / 2; l.y = b.Y + S(27); l.fill = {255, 122, 92}; l.fade = {255, 46, 147}; l.faded = 100;
            layers::draw(p.g, l, {}); p.text(layers::shape_name(i), {b.X, b.Y + S(50), b.Width, (float)S(16)}, 10.5, over == L_SHAPE + i ? TEXT : DIM, 1); hits.push_back({b, L_SHAPE + i});
        }
    } else if (fly == 2) {
        const auto& f = layers::fonts(); const double row = 36, h = min(view.Height / dpi - 16, 620.); font_rows = max(1, (int)((h - 50) / row)); font_from = std::clamp(font_from, 0, max(0, (int)f.size() - font_rows));
        fly_r = {view.X + S(8), view.Y + S(8), (float)S(330), (float)S(50 + font_rows * row)};
        p.box({fly_r.X + S(2), fly_r.Y + S(4), fly_r.Width, fly_r.Height}, G::Color(110, 0, 0, 0), 12); p.box(fly_r, PANEL, 10); p.ring(fly_r, HOVER, 10, 1); hits.push_back({fly_r, B_NOTHING});
        p.text(L"FONTS  " + std::to_wstring(f.size()), {fly_r.X + S(14), fly_r.Y + S(8), (float)S(180), (float)S(26)}, 11, DIM);
        p.ib(B_FONTS_UP, icons::I_CHEVRON_UP, {fly_r.GetRight() - S(106), fly_r.Y + S(8), (float)S(44), (float)S(24)}, nullptr, 0, font_from > 0, L"", 15, 8); p.ib(B_FONTS_DOWN, icons::I_CHEVRON_DOWN, {fly_r.GetRight() - S(56), fly_r.Y + S(8), (float)S(44), (float)S(24)}, nullptr, 0, font_from + font_rows < (int)f.size(), L"", 15, 8);
        const Layer* l = chosen();
        for (int i = 0; i < font_rows && font_from + i < (int)f.size(); ++i) {
            const int k = font_from + i; const G::RectF b(fly_r.X + S(8), fly_r.Y + S(40 + i * row), fly_r.Width - S(24), (float)S(row - 2)); const bool on = l && l->font == f[k].name;
            if (on || over == L_FONT + k) p.box(b, on ? G::Color(255, 118, 46, 84) : HOVER, 6);
            G::Font n(f[k].family, (float)S(19), layers::style_of(f[k].family, false, false), G::UnitPixel); G::StringFormat o(G::StringFormat::GenericTypographic()); o.SetFormatFlags(G::StringFormatFlagsNoWrap); o.SetLineAlignment(G::StringAlignmentCenter); o.SetTrimming(G::StringTrimmingEllipsisCharacter);
            G::SolidBrush t(TEXT); p.g.SetClip(b); p.g.DrawString(f[k].name.c_str(), -1, &n, {b.X + S(8), b.Y, b.Width - S(k < layers::own_fonts ? 62 : 12), b.Height}, &o, &t); p.g.ResetClip();
            if (k < layers::own_fonts) p.text(L"built in", {b.X, b.Y, b.Width - S(8), b.Height}, 10, DIM, 2);
            hits.push_back({b, L_FONT + k});
        }
        const float t = fly_r.Y + S(42), len = (float)S(font_rows * row - 6), part_ = min(1.f, (float)font_rows / f.size()); p.box({fly_r.GetRight() - S(11), t, (float)S(4), len}, BOX, 2); p.box({fly_r.GetRight() - S(11), t + len * font_from / f.size(), (float)S(4), max(len * part_, (float)S(16))}, DIM, 2);
    }
}
static wstring name_of(const Layer& l) { return l.kind == layers::WORDS ? (l.text.empty() ? L"Text" : l.text) : l.kind == layers::PICTURE ? l.title : layers::shape_name(l.kind); }
static G::RectF rows_r; static int rows_seen = 1; constexpr double ROW = 48;
static void layer_list(Painter& p, G::RectF view) {
    using namespace icons; const double W = cw / dpi, x = W - 220; const G::RectF all((float)S(x), view.Y, (float)S(208), view.Height); p.box(all, PANEL, 14);
    p.icon(I_LAYERS, S(x + 20), S(72), 16, BLUE); p.text(L"Layers", F(x + 36, 62, 100, 20), 13, TEXT, 0, true);
    const bool tools = !line_up_left() && create; const double top = 90, room = view.GetBottom() / dpi - top - (tools ? 46 : 10); rows_seen = max(1, (int)(room / ROW)); const int n = (int)lay.size() + (blank ? 0 : 1); row_from = std::clamp(row_from, 0, max(0, n - rows_seen)); rows_r = F(x + 8, top, 192, rows_seen * ROW);
    if (n > rows_seen) p.text(std::to_wstring(row_from + 1) + L" - " + std::to_wstring(min(n, row_from + rows_seen)) + L" of " + std::to_wstring(n), F(x + 100, 62, 98, 20), 11.5, DIM, 2);
    for (int k = 0; k < rows_seen && row_from + k < n; ++k) {
        const int i = (int)lay.size() - 1 - (row_from + k); const G::RectF b = F(x + 8, top + k * ROW, 192, ROW - 5); const bool on = i >= 0 ? create && sel == i : !create && !adjusting, hot = over == L_ROW + i + 1; const bool hid = i >= 0 && lay[i].hidden;
        if (on) for (int q = 3; q >= 1; --q) p.box({b.X - q * S(1.5), b.Y - q * S(1.5), b.Width + 2 * q * S(1.5), b.Height + 2 * q * S(1.5)}, G::Color(18, 255, 70, 140), 11 + q * 1.5);
        p.box(b, on ? TINT : hot ? HOVER : CARD, 11); if (on) p.ring(b, BLUE, 11, 1.5);
        const G::RectF t(b.X + S(6), b.Y + S(5), (float)S(44), b.Height - S(10)); p.box(t, G::Color(255, 52, 60, 78), 7);
        p.g.SetClip(t);
        if (i >= 0) {
            Layer l = lay[i]; l.cut = false; double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; layers::bounds(l, x0, y0, x1, y1); const double z = min((t.Width - S(6)) / max(x1 - x0, 1.), (t.Height - S(6)) / max(y1 - y0, 1.)); if (hid) l.seen = 35;
            if (lay[i].cut) { l.solid = 100; l.faded = 0; l.glow = 0; l.fill = l.line = {16, 19, 28}; if (l.kind == layers::PICTURE) l.paint = 100; }
            layers::draw(p.g, l, {z, t.X + t.Width / 2 - (x0 + x1) / 2 * z, t.Y + t.Height / 2 - (y0 + y1) / 2 * z});
        } else p.icon(I_IMAGE_PLUS, t, 18, DIM);
        p.g.ResetClip();
        const double right = i >= 0 ? 52 + (lay[i].cut ? 18 : 0) : 8; p.text(i >= 0 ? name_of(lay[i]) : L"Picture", {b.X + S(57), b.Y, b.Width - S(59 + right), b.Height}, 12.5, hid ? DIM : TEXT, 0, on); hits.push_back({b, L_ROW + i + 1});
        if (i >= 0) {
            if (lay[i].cut) p.icon(I_SCISSORS_LINE_DASHED, b.GetRight() - S(62), b.Y + b.Height / 2, 14, BLUE);
            const G::RectF e(b.GetRight() - S(50), b.Y, (float)S(24), b.Height), o(b.GetRight() - S(26), b.Y, (float)S(24), b.Height);
            p.icon(hid ? I_EYE_OFF : I_EYE, e, 15, over == L_EYE + i ? TEXT : hid ? G::Color(255, 95, 105, 126) : DIM); hits.push_back({e, L_EYE + i}); p.tips_add(e, hid ? L"Show" : L"Hide");
            p.icon(lay[i].locked ? I_LOCK : I_LOCK_OPEN, o, 14, over == L_LOCK + i ? TEXT : lay[i].locked ? BLUE : G::Color(255, 95, 105, 126)); hits.push_back({o, L_LOCK + i}); p.tips_add(o, lay[i].locked ? L"Unlock" : L"Lock: it can't be moved");
        }
    }
    if (row_held >= 0 && row_to >= 0) { const float y = (float)S(top + ((int)lay.size() - row_to - row_from) * ROW - 2.5); p.box({(float)S(x + 8), y - S(3), (float)S(192), (float)S(6)}, G::Color(70, 255, 92, 143), 3); p.box({(float)S(x + 8), y - S(1), (float)S(192), (float)S(2.5)}, BLUE, 1); }
    if (tools) line_up_row(p, x + 8, view.GetBottom() / dpi - 38, 27.7);
}
static void new_layer(int kind) {
    if (pic.empty()) new_blank();
    create = true; adjusting = false; layers::load_fonts(); snap();
    const RECT r = canvas(); const double vw = (r.right - r.left) / zoom, vh = (r.bottom - r.top) / zoom;
    Layer l; l.kind = kind; l.x = std::clamp(((r.left + r.right) / 2. - ox) / zoom, 0., (double)pic.w); l.y = std::clamp(((r.top + r.bottom) / 2. - oy) / zoom, 0., (double)pic.h);
    if (Layer* c = chosen()) { l.fill = c->fill; l.fade = c->fade; l.faded = c->faded; l.angle = c->angle; }
    for (auto& o : lay) if (std::fabs(o.x - l.x) + std::fabs(o.y - l.y) < 2) { l.x += min(vw, (double)pic.w) * .03; l.y += min(vh, (double)pic.h) * .05; }
    const double W = min(vw, (double)pic.w), H = min(vh, (double)pic.h);
    if (kind == layers::WORDS) { l.text = L"Your Text"; l.font = last_font; const auto& o = layers::outline(l); const double k = min(W * .6 / o.w, H * .3 / o.h); l.w = o.w * k; l.h = o.h * k; }
    else { const double a = layers::shape_aspect(kind); l.h = min(H * .4, W * .5 / a); l.w = l.h * a; }
    lay.push_back(l); sel = (int)lay.size() - 1; pulling = false; colors_of = 0;
    if (kind == layers::WORDS) { type_words(true); changed(); say(L"Type your text, then pick a font."); } else { commit(); say(L"Drag it to move it. Corners resize, sides stretch, the dot above turns it."); }
}

// The word beside the logo. Its colors move, so what is behind it is kept and only this small part is drawn again.
#include "car_view.inc"
static RECT name_r; static std::vector<uint32_t> name_back, name_drawn; static bool name_covered = true;
static void name_copy(std::vector<uint32_t>& v, bool back) {
    const int w = name_r.right - name_r.left, h = name_r.bottom - name_r.top; if (!back) v.resize((size_t)w * h);
    for (int y = 0; y < h; ++y) { uint32_t* row = dib_px + (size_t)(y + name_r.top) * dw + name_r.left; if (back) memcpy(row, &v[(size_t)y * w], (size_t)w * 4); else memcpy(&v[(size_t)y * w], row, (size_t)w * 4); }
}
static void name_draw() { logo::name(dib_px, dw, dh, name_r.left, name_r.top, 1.5 * dpi, 2 * dpi, max(1, S(1)), (GetTickCount64() % 4500) / 1000.); }
static void name_move() {
    if (name_covered || !win || GetForegroundWindow() != win || IsIconic(win) || dw != cw || dh != ch) return;
    GdiFlush(); name_copy(name_back, true); name_draw(); HDC d = GetDC(win); BitBlt(d, name_r.left, name_r.top, name_r.right - name_r.left, name_r.bottom - name_r.top, mem, name_r.left, name_r.top, SRCCOPY); ReleaseDC(win, d);
}
static void mode_switch(Painter& p, double W) {  // one decal, or a whole car
    const double x = std::round((276 + W - 52 - 7 * 32 - 28) / 2 - 80); p.box(F(x, 9, 168, 36), DARK, 13); int i = 0;
    for (const bool c : {false, true}) { const G::RectF b = F(x + 3 + i++ * 82, 12, 80, 30); const int id = c ? C_CAR : C_DECAL; if (c == car_on) p.ib(id, c ? icons::I_CAR : icons::I_STICKER, b, nullptr, Painter::ON, true, c ? L"Car" : L"Decal", 16, 10); else { if (over == id) p.box(b, BOX, 10); p.icon(c ? icons::I_CAR : icons::I_STICKER, b.X + S(20), b.Y + b.Height / 2, 16, over == id ? TEXT : DIM); p.text(c ? L"Car" : L"Decal", {b.X + S(33), b.Y, b.Width - S(35), b.Height}, 12.5, over == id ? TEXT : DIM, 0, true); hits.push_back({b, id}); p.tips_add(b, c ? L"Put decals on a car" : L"Make a decal"); } }
}
static void draw() { { static bool was = false; if (const bool now = panel(); now != was) { was = now; if (fitted) fit(); } }  // the list of layers came or went
   
    ready_dib(); hits.clear(); tips.clear();
    G::Bitmap target(dw, dh, dw * 4, PixelFormat32bppRGB, (uint8_t*)dib_px);
    { G::Graphics g(&target); g.Clear(BACK); }
    const RECT r = canvas(); const bool have = !car_on && !pic.empty();
    if (have) draw_picture(); else if (car_on && car) { if (flat_view) draw_flat(r); else draw_car(r); }
    G::Graphics g(&target); g.SetSmoothingMode(G::SmoothingModeAntiAlias); g.SetTextRenderingHint(G::TextRenderingHintAntiAliasGridFit); g.SetPixelOffsetMode(G::PixelOffsetModeHalf);
    Painter p{g};
    const G::RectF view((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top));
    const double W = cw / dpi, H = ch / dpi;
    if (have && !lay.empty() && edge <= 0 && !adj.colors() && adj.solid >= 99.5 && !any_cut()) { g.SetClip(view); for (auto& l : lay) if (!l.hidden) layers::draw(g, l, {zoom, ox, oy}); g.ResetClip(); }
    if (have && create) draw_handles(g, view);
    if (car_on) {
        if (car) { if (!flat_view) draw_car_handles(g, view); }
        else { p.box(view, PANEL, 10); p.icon(icons::I_CAR, view.X + view.Width / 2, view.Y + view.Height / 2 - S(40), 74, G::Color(255, 74, 84, 104), 1.2); p.text(L"Pick a car to start", {view.X, view.Y + view.Height / 2 + S(10), view.Width, (float)S(34)}, 22, TEXT, 1, true); if (!fly) hits.push_back({view, C_PICK}); }
        if (getting) { wstring t; { std::lock_guard<std::mutex> l2(guard); t = car_wanted_text; } const float w = p.width(t, 14) * 1.05f + S(50), h = (float)S(42); const G::RectF b(view.X + (view.Width - w) / 2, view.Y + S(24), w, h); p.box(b, DARK, 14); p.ring(b, BLUE, 14, 1.5); p.text(t, b, 14, TEXT, 1); }
    }
    if (!have && !car_on) {
        p.box(view, PANEL, 10);
        G::Pen dash(G::Color(255, 70, 84, 110), (float)S(2)); dash.SetDashStyle(G::DashStyleDash); G::GraphicsPath q; Painter::path(q, {view.X + S(18), view.Y + S(18), view.Width - S(36), view.Height - S(36)}, (float)S(12)); g.DrawPath(&dash, &q);
        // the logo as large as fits, with the words under it
        const float room_w = view.Width - S(52), room_h = view.Height - S(40) - S(78), lw = min({room_w, room_h * 2.0f, (float)S(1300)}), lh = lw / 2.0f;
        const float top = view.Y + (view.Height - lh - S(72)) / 2;
        logo::draw(g, true, (int)(view.X + (view.Width - lw) / 2), (int)top, (int)lw, (int)lh);
        const float m = top + lh + S(42);
        p.text(L"Drop a picture here", {view.X, m - S(38), view.Width, (float)S(34)}, 24, TEXT, 1, true);
        p.text(L"or paste one with Ctrl+V, or press Create to make your own", {view.X, m + S(2), view.Width, (float)S(24)}, 14, DIM, 1);
        hits.push_back({view, B_OPEN});
    }
    using namespace icons;
    if (have || (car_on && car)) {  // round corners
        G::GraphicsPath q; q.AddRectangle(view); Painter::path(q, view, (float)S(13)); G::SolidBrush b(BACK); g.FillPath(&b, &q);
    }
    // top
    p.ib(B_FIT, I_MAXIMIZE, F(276, 11, 34, 32), L"Fit in the window", 0, have || (car_on && car), L"", 17, 10); p.ib(B_TOP, I_PIN, F(316, 11, 34, 32), L"Keep this window above others", on_top ? Painter::ON : 0, true, L"", 17, 10); if (car_on) p.ib(C_FLAT, I_LAYOUT_GRID, F(356, 11, 34, 32), L"Lay the paint job flat (U)", flat_view ? Painter::ON : 0, car != nullptr, L"", 17, 10); if (have) p.text(num(zoom * 100, L"%"), F(360, 12, 50, 30), 12.5, DIM);
    if (have && linked && dirty) { const bool done_ = saved_since && !autosaving; if (done_) p.icon(I_CHECK, S(422), S(27), 14, GREEN); p.text(done_ ? L"Autosaved" : L"", F(432, 17, 90, 20), 12, GREEN); }
    const int pn = (int)std::size(PAINTS); double x = W - 52 - pn * 32;
    p.ib(B_LAYERS, I_LAYERS, F(W - 46, 11, 34, 32), panel_on ? L"Hide the layers" : L"Show the layers", panel() ? Painter::ON : 0, car_on || !pic.empty(), L"", 17, 10);
    mode_switch(p, W);
    p.icon(I_CAR, S(x - 14), S(27), 18, DIM); p.tips_add(F(x - 28, 14, 28, 26), L"The paint it is shown on");
    for (int i = 0; i < pn; ++i, x += 32) {
        const G::RectF b = F(x + 4, 15, 24, 24);
        if (car_on && !i) { p.box(b, G::Color(255, body.r, body.g, body.b), 7); p.icon(I_PALETTE, b, 13, G::Color(255, 255, 255, 255)); } else if (i) p.box(b, G::Color(255, PAINTS[i].c.r, PAINTS[i].c.g, PAINTS[i].c.b), 7);
        else { p.box(b, G::Color(255, 70, 76, 90), 7); p.box({b.X, b.Y, b.Width / 2, b.Height / 2}, G::Color(255, 120, 128, 144), 4); p.box({b.X + b.Width / 2, b.Y + b.Height / 2, b.Width / 2, b.Height / 2}, G::Color(255, 120, 128, 144), 4); }
        p.ring(b, i == paint ? BLUE : over == P_PAINT + i ? TEXT : G::Color(255, 70, 80, 100), 7, i == paint ? 2.5 : 1); hits.push_back({b, P_PAINT + i}); p.tips_add(b, car_on && !i ? L"Any color" : PAINTS[i].n);
    }
    // left
    p.box(F(12, 12, 252, H - 24), PANEL, 16);
    { const int c = max(1, S(2)), from = S(24) + logo::mini(g, S(24), S(25), c), drop = max(1, S(1)), w = (int)std::lround(logo::NAME_W * 1.5 * dpi) + drop, h = (int)std::lround(logo::NAME_H * 2 * dpi) + drop, x = from + (S(linked ? 216 : 252) - from - w) / 2, y = S(31);
      name_r = {x, y, x + w, y + h}; if (name_r.right < dw && name_r.bottom < dh) { g.Flush(G::FlushIntentionSync); name_copy(name_back, false); name_draw(); name_copy(name_drawn, false); } }
    if (linked) { const bool need = !measuring && cars_all && cars_ready < cars_all; const G::RectF b = F(216, 21, 36, 34); p.ib(B_CARS, measuring ? I_X : I_CAR, b, measuring ? L"Stop scanning" : need ? L"Scan Every Car: needed once" : L"Cars are ready", measuring ? Painter::DANGER : need ? Painter::ON : 0, true, L"", 20); if (!need && !measuring && cars_all) { p.box({b.GetRight() - S(8), b.Y - S(3), (float)S(11), (float)S(11)}, PANEL, 6); p.box({b.GetRight() - S(6), b.Y - S(1), (float)S(7), (float)S(7)}, GREEN, 4); } }
    double y = 64;
    if (car_on) {
        p.ib(C_NEW, I_FILE_PLUS_2, F(24, y, 36, 34), L"New wrap", 0, car != nullptr); p.ib(C_OPEN, I_FOLDER_OPEN, F(66, y, 36, 34), L"My wraps", fly == 4 ? Painter::ON : 0); p.ib(C_SHAPE, I_SHAPES, F(108, y, 30, 34), L"Add a shape", fly == 1 ? Painter::ON : 0, car != nullptr); p.ib(C_WORDS, I_TYPE, F(142, y, 30, 34), L"Add text", 0, car != nullptr);
        p.ib(B_UNDO, I_UNDO_2, F(182, y, 33, 34), L"Undo (Ctrl+Z)", 0, !cpast.empty()); p.ib(B_REDO, I_REDO_2, F(219, y, 33, 34), L"Redo (Ctrl+Y)", 0, !cfuture.empty()); y = car_panel(p, y + 42);
        if (!cchosen() && H - 108 - (y + 10) > 134) logo::draw(g, false, S(38), S(y + (H - 108 - y - 112) / 2), S(200), S(112)); if (panel()) car_layers(p, view);
        y = H - 108; p.field(B_NAME, wrap.name, F(24, y, 228, 34), typing && !searching && !texting && numbering < 0, L"Wrap name", false); p.tips_add(F(24, y, 30, 34), L"Its name in the game"); y += 41; p.ib(B_SEND, linked ? I_GAMEPAD_2 : I_SAVE, F(24, y, 228, 43), nullptr, car && !wrap.d.empty() ? Painter::ON : 0, car && !wrap.d.empty(), linked ? L"Send to Game" : L"Save", 21, 13);
    } else {
    p.ib(B_OPEN, I_IMAGE_PLUS, F(24, y, 36, 34), L"Open a picture (Ctrl+O)", have ? 0 : Painter::ON); p.ib(B_PASTE, I_CLIPBOARD_PASTE, F(66, y, 36, 34), L"Paste a picture (Ctrl+V)"); p.ib(B_NEW, I_FILE_PLUS_2, F(108, y, 36, 34), L"New blank decal");
    p.ib(B_UNDO, I_UNDO_2, F(174, y, 36, 34), L"Undo (Ctrl+Z)", 0, can_undo()); p.ib(B_REDO, I_REDO_2, F(216, y, 36, 34), L"Redo (Ctrl+Y)", 0, !future.empty()); y += 42;
    p.tabs(y, 36, {{B_CUT, I_SCISSORS, L"Cut Out", !create && !adjusting}, {B_CREATE, I_SHAPES, L"Create", create}, {B_ADJUST, I_SLIDERS_HORIZONTAL, L"Adjust", adjusting}}); y += 44;
    if (adjusting) y = adjust_panel(p, y); else if (create) y = create_panel(p, y); else {
    p.card(y, 80); y += 8; p.ib(B_REMOVE, I_WAND_SPARKLES, F(32, y, 172, 34), L"Remove a plain background", have && pic.plain ? Painter::SOFT : 0, have, L"Background", 18, 10); p.ib(B_GAPS, I_CIRCLE_DOT, F(210, y, 34, 34), L"Also inside letters and gaps", gaps ? Painter::ON : 0, true, L"", 17, 10); y += 40;
    p.line_slider(S_TOL, I_GAUGE, L"Sensitivity: how much is taken out", num(tolerance), y, 2, 120, &tolerance, false); y += 40;
    p.card(y, 80); y += 8; { const int I[] = {I_CROSSHAIR, I_ERASER, I_BRUSH}; const wchar_t* N[] = {L"Click a color to remove it", L"Erase", L"Paint it back"}; for (int i = 0; i < 3; ++i) p.ib(B_WAND + i, I[i], F(32 + i * 72, y, 68, 34), N[i], tool == i ? Painter::ON : 0, true, L"", 19, 10); } y += 40;
    p.line_slider(S_BRUSH, I_CIRCLE, L"Brush size", num(brush_size), y, 2, 300, &brush_size, false); y += 40;
    p.card(y, 72); y += 7; p.line_slider(S_EDGE, I_SQUARE, L"Vinyl border around it all", edge < .5 ? L"Off" : num(edge), y, 0, have ? max(8, pic.pad() - 2) : 60, &edge, edge >= .5); y += 30;
    for (int i = 0; i < (int)std::size(EDGES); ++i) {
        const Rgb c = EDGES[i]; const bool on = c == edge_color; const G::RectF b = F(32 + i * 43.5, y, 38, 24);
        p.box(b, G::Color(255, c.r, c.g, c.b), 8); p.ring(b, on ? BLUE : over == P_EDGE + i ? TEXT : G::Color(255, 70, 80, 100), 8, on ? 2.5 : 1); hits.push_back({b, P_EDGE + i});
    } y += 6;
    }
    // the stacked logo, where there is room for it
    if (have && !chosen() && !adjusting && H - 108 - (y + 26) > 134) logo::draw(g, false, S(38), S(y + 26 + (H - 108 - y - 26 - 112) / 2), S(200), S(112));
    if (panel()) layer_list(p, view);
    // name and send, at the bottom
    y = H - 108;
    p.field(B_NAME, name, F(24, y, 228, 34), typing && !words, L"Decal name", false); p.tips_add(F(24, y, 30, 34), L"Its name in the game"); y += 41;
    p.ib(B_SEND, linked ? I_GAMEPAD_2 : I_DOWNLOAD, F(24, y, 228, 43), nullptr, have ? Painter::ON : 0, have, linked ? L"Send to Game" : L"Save PNG", 21, 13);
    }
    // the stickers in the folder
    const double ty = H - 132;
    if (!linked && !car_on) {
        p.text(L"USING THIS WITH GTA VI", F(280, ty, 300, 18), 11, DIM);
        p.text(L"Put this program in your GTA folder with the Vice Wraps mod, and it sends decals straight to the game.", F(280, ty + 26, W - 300, 24), 13, DIM);
        p.text(L"Anywhere else it saves them as PNG pictures.", F(280, ty + 48, W - 300, 24), 13, DIM);
    } else {
    p.icon(I_GAMEPAD_2, S(289), S(ty + 8), 18, BLUE); p.text(std::to_wstring(thumbs.size()) + L" / 24", F(306, ty - 1, 80, 18), 12.5, DIM); p.tips_add(F(278, ty - 2, 80, 20), L"Decals in the game");
    if (car_on) { p.ib(C_KEYS, I_KEYBOARD, F(W - 178, ty - 7, 30, 26), L"Shortcuts", fly == 6 ? Painter::ON : 0, true, L"", 16, 8); p.ib(C_SHOT, I_DOWNLOAD, F(W - 144, ty - 7, 30, 26), L"Save a picture of it", 0, car != nullptr, L"", 16, 8); }
    p.ib(B_FOLDER, I_FOLDER_OPEN, F(W - 42, ty - 7, 30, 26), L"Open My Decals", 0, true, L"", 16, 8);
    const int show = max(1, (int)((W - 276 - 12 + 8) / 116)); thumb_from = std::clamp(thumb_from, 0, max(0, (int)thumbs.size() - show));
    if (thumbs.empty()) p.text(L"Decals you send show up here.", F(280, ty + 26, 400, 60), 13, DIM);
    for (int i = 0; i < show && thumb_from + i < (int)thumbs.size(); ++i) {
        const int k = thumb_from + i; const double tx = 276 + i * 116; const G::RectF b = F(tx, ty + 22, 108, 72);
        const bool on = over == T_OPEN + k || over == T_REMOVE + k, cur = !car_on && !opened.empty() && low(opened) == low(thumbs[k].file.wstring());
        if (cur) for (int q = 3; q >= 1; --q) p.box({b.X - q * S(2), b.Y - q * S(2), b.Width + 2 * q * S(2), b.Height + 2 * q * S(2)}, G::Color(20, 255, 70, 140), 11 + q * 2); p.box(b, on ? HOVER : CARD, 11); if (cur) p.ring(b, BLUE, 11, 2); hits.push_back({b, T_OPEN + k});
        if (auto* s = thumbs[k].small.get()) g.DrawImage(s, G::RectF(b.X + (b.Width - s->GetWidth()) / 2, b.Y + S(4) + (S(48) - (float)s->GetHeight()) / 2, (float)s->GetWidth(), (float)s->GetHeight()));
        if (thumbs[k].open && !on) { const G::RectF q(b.GetRight() - S(23), b.Y + S(5), (float)S(18), (float)S(18)); p.pill(q, 6, false); p.icon(I_PENCIL, q, 10.5, G::Color(255, 255, 255, 255)); } p.text(thumbs[k].file.stem().wstring(), {b.X + S(6), b.Y + S(53), b.Width - S(12), (float)S(17)}, 11, TEXT, 1);
        if (on && !car_on) { const G::RectF q(b.GetRight() - S(22), b.Y + S(4), (float)S(18), (float)S(18)); p.box(q, over == T_REMOVE + k ? RED : DARK, 9); G::Pen c(TEXT, (float)(1.6 * dpi)); const float m = (float)S(5.5); g.DrawLine(&c, q.X + m, q.Y + m, q.GetRight() - m, q.GetBottom() - m); g.DrawLine(&c, q.GetRight() - m, q.Y + m, q.X + m, q.GetBottom() - m); if (!car_on) hits.push_back({q, T_REMOVE + k}); }
    }
    if ((int)thumbs.size() > show) { p.ib(B_LEFT, I_CHEVRON_LEFT, F(W - 110, ty - 7, 30, 26), nullptr, 0, thumb_from > 0, L"", 16, 8); p.ib(B_RIGHT, I_CHEVRON_RIGHT, F(W - 76, ty - 7, 30, 26), nullptr, 0, thumb_from + show < (int)thumbs.size(), L"", 16, 8); }
    }
    double sw = W - 300;
    if (measuring) {
        std::lock_guard<std::mutex> l(guard); const G::RectF b = F(W - 252, H - 14, 240, 4); sw -= 262;
        p.text(part_text, F(W - 332, H - 36, 320, 20), 12, TEXT, 2); p.box(b, BOX, 2);
        if (part > 0) p.box({b.X, b.Y, max(b.Width * (float)part, 4.f), b.Height}, BLUE, 2);
    } else if (working || waiting) { p.text(working ? L"Adding to the game..." : L"Waiting for the game to close", F(W - 252, H - 32, 240, 22), 12, DIM, 2); sw -= 262; }
    p.text(status, F(280, H - 32, sw, 22), 13, status_color);
    if (fly) { if (car_on) car_lists(p, view); else draw_list(p, view); }
    if (carry >= 0 && carry < (int)thumbs.size() && mouse.x >= 0) if (auto* s = thumbs[carry].small.get()) { G::ColorMatrix m = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, .75f, 0}, {0, 0, 0, 0, 1}}}; G::ImageAttributes a; a.SetColorMatrix(&m); const int w = s->GetWidth(), h = s->GetHeight(); g.DrawImage(s, G::Rect(mouse.x - w / 2, mouse.y - h / 2, w, h), 0, 0, w, h, G::UnitPixel, &a); }
    // the brush
    if (have && !create && !adjusting && tool != WAND && mouse.x >= r.left && mouse.x < r.right && mouse.y >= r.top && mouse.y < r.bottom) {
        g.SetClip(view); const float q = (float)(brush_size / 2 * zoom); G::Pen a(G::Color(200, 0, 0, 0), 3), b(G::Color(255, 255, 255, 255), 1.2f);
        g.DrawEllipse(&a, mouse.x - q, mouse.y - q, 2 * q, 2 * q); g.DrawEllipse(&b, mouse.x - q, mouse.y - q, 2 * q, 2 * q); g.ResetClip();
    }
    // the name of the icon the mouse is on
    tip_now = -1; for (int i = 0; i < (int)tips.size(); ++i) if (mouse.x >= 0 && tips[i].r.Contains((float)mouse.x, (float)mouse.y) && !(fly && fly_r.Contains((float)mouse.x, (float)mouse.y))) tip_now = i;
    if (tip_now >= 0 && held < 0 && grip < 0 && !stroking && !panning) {
        const Tip& t = tips[tip_now]; const float w = p.width(t.t, 12.5) * 1.04f + S(22), h = (float)S(27); float tx = std::clamp(t.r.X + t.r.Width / 2 - w / 2, (float)S(6), max((float)S(6), cw - w - S(6))), ty2 = t.r.Y - h - S(6); if (ty2 < S(4)) ty2 = t.r.GetBottom() + S(6);
        p.box({tx, ty2 + S(3), w, h}, G::Color(110, 0, 0, 0), 9); p.box({tx, ty2, w, h}, TEXT, 9); p.text(t.t, {tx, ty2, w, h}, 12.5, DARK, 1, true);
    }
    g.Flush(G::FlushIntentionSync); name_covered = true; if (name_r.right < dw && name_r.bottom < dh) { std::vector<uint32_t> now; name_copy(now, false); name_covered = now != name_drawn; }  // something lies over it: it stands still
}

// ---- mouse and keys ----
static int what_at(int x, int y) { for (int i = (int)hits.size() - 1; i >= 0; --i) if (hits[i].r.Contains((float)x, (float)y)) return i; return -1; }
static bool on_canvas(int x, int y) { const RECT r = canvas(); return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }
static bool space = false; static double lx, ly; static POINT pan0; static double pox, poy;
static double tol0;
static bool shift_down() { return GetKeyState(VK_SHIFT) < 0; }
static Pt on_pic(int x, int y) { return {(x - ox) / zoom, (y - oy) / zoom}; }
static int grip_under(int x, int y) {
    if (!chosen()) return -1; int best = -1; double d = S(11);
    if (lay[sel].locked) return -1;
    for (int i = 0; i < 9; ++i) { const Pt h = spot_of(i); const double q = std::hypot(h.x - x, h.y - y); if (q < d) { d = q; best = i; } }
    return best;
}
static int layer_under(int x, int y) {
    const Pt m = on_pic(x, y);
    for (int i = (int)lay.size() - 1; i >= 0; --i) if (!lay[i].hidden && !lay[i].locked && layers::hit(lay[i], m, S(4) / zoom, false)) return i;
    return chosen() && !lay[sel].hidden && !lay[sel].locked && layers::hit(lay[sel], m, S(4) / zoom, true) ? sel : -1;
}
static void drag(int x, int y) {
    const Pt m = on_pic(x, y), d = m - grip_at; Layer l = grip_was; guide_x = guide_y = {};
    if (grip == 9) {
        l.x += d.x; l.y += d.y; if (shift_down()) { if (std::fabs(d.x) > std::fabs(d.y)) l.y = grip_was.y; else l.x = grip_was.x; }
if (magnet && GetKeyState(VK_MENU) >= 0) {
            double b[4] = {1e9, 1e9, -1e9, -1e9}; Layer q = l; q.width = q.glow = 0; layers::bounds(q, b[0], b[1], b[2], b[3]); const double mine[2][3] = {{b[0] + 1.5, (b[0] + b[2]) / 2, b[2] - 1.5}, {b[1] + 1.5, (b[1] + b[3]) / 2, b[3] - 1.5}};
            std::vector<double> to[2] = {{pic.w / 2.}, {pic.h / 2.}}; if (!blank) { to[0].push_back(0); to[0].push_back(pic.w); to[1].push_back(0); to[1].push_back(pic.h); }
            for (int i = 0; i < (int)lay.size(); ++i) if (i != sel && !lay[i].hidden) { double o[4] = {1e9, 1e9, -1e9, -1e9}; Layer z = lay[i]; z.width = z.glow = 0; layers::bounds(z, o[0], o[1], o[2], o[3]); for (int k = 0; k < 2; ++k) for (double v : {o[k] + 1.5, (o[k] + o[k + 2]) / 2, o[k + 2] - 1.5}) to[k].push_back(v); }
            for (int k = 0; k < 2; ++k) { double best = S(6) / zoom, move_ = 0, at = 0; bool got = false; for (int m2 : {1, 0, 2}) for (double v : to[k]) if (std::fabs(v - mine[k][m2]) < best - 1e-9) { best = std::fabs(v - mine[k][m2]); move_ = v - mine[k][m2]; at = v; got = true; } if (got) { (k ? l.y : l.x) += move_; (k ? guide_y : guide_x) = {true, at}; } }
        }
    } else if (grip == 8) {
        const double a = std::atan2(m.y - l.y, m.x - l.x) - std::atan2(grip_at.y - l.y, grip_at.x - l.x); double t = l.turn + a * 180 / layers::PI;
        if (shift_down()) t = std::round(t / 15) * 15; else if (std::fabs(t - std::round(t / 45) * 45) < 2.5) t = std::round(t / 45) * 45;
        while (t > 180) t -= 360; while (t < -180) t += 360; l.turn = t;
    } else if (pulling) {
        const Pt q = layers::turned(d, -l.turn);
        if (grip < 4) l.pull[grip] = l.pull[grip] + q; else for (int i : {grip - 4, (grip - 3) % 4}) l.pull[i] = l.pull[i] + q;
    } else {
        const int other = grip < 4 ? (grip + 2) % 4 : 4 + (grip - 2) % 4; const Pt o = layers::handle(l, other), h = layers::handle(l, grip), v = h - o, n = v + d;
        double rx = 1, ry = 1; const double k = layers::dot(n, v) / max(layers::dot(v, v), 1e-6);
        if (grip < 4 && shift_down()) { const Pt a = layers::turned(v, -l.turn), b = layers::turned(n, -l.turn); if (std::fabs(a.x) > 1) rx = b.x / a.x; if (std::fabs(a.y) > 1) ry = b.y / a.y; }
        else if (grip < 4) rx = ry = k; else if (grip & 1) rx = k; else ry = k;
        const double least = 6; rx = std::clamp(rx, min(1., least / l.w), 40.); ry = std::clamp(ry, min(1., least / l.h), 40.); if (grip < 4 && !shift_down()) rx = ry = max(rx, ry);
        l.w = min(l.w * rx, 20000.); l.h = min(l.h * ry, 20000.); for (auto& q : l.pull) { q.x *= rx; q.y *= ry; }
        const Pt now = layers::handle(l, other); l.x += o.x - now.x; l.y += o.y - now.y;  // the other side stays where it is
    }
    lay[sel] = l; changed();
}

static bool ours(int id) { return (id >= S_COLOR && id <= S_TURN) || (id >= S_SOLID && id <= S_MIDDLE); }  // sliders whose changes are steps of their own
static bool busy() { return cgrip >= 0 || carry >= 0 || held >= 0 || grip >= 0 || stroking; }
static void slide(int x) {
    const float k = (float)S(7); *held_value = held_lo + (held_hi - held_lo) * std::clamp((x - held_r.X - k) / (held_r.Width - 2 * k), 0.f, 1.f);
    if (held == S_EDGE) { dirty = true; flat_old = dist_old = true; }
    if (held >= S_BEND && held < S_TURN && std::fabs(*held_value) < 4) *held_value = 0;  // the middle is easy to find
    if (held == S_TURN) { const double t = std::round(*held_value / 45) * 45; if (std::fabs(*held_value - t) < 3) *held_value = t; }
    const auto near_turn = [&](double by, double d) { const double t = std::round(*held_value / by) * by; if (std::fabs(*held_value - t) < d) *held_value = t; };
    if (held == S_ANGLE || (held == S_MORE && colors_of == 1)) near_turn(45, 3);
    if (held >= S_HUE && held <= S_SHARP && std::fabs(*held_value) < 4) *held_value = 0;
    if (held == S_MIDDLE && std::fabs(*held_value - 50) < 3) *held_value = 50;
    if (held >= 7000) { car_slide(); return; }
    if (ours(held)) changed();
    if (held == S_TOL && again && !once.empty() && (int)tolerance != (int)tol0) { tol0 = tolerance; pic.px = once; again(); dist_old = flat_old = true; }  // shown while sliding
    InvalidateRect(win, nullptr, FALSE);
}
static void pick_color(int i) {
    Layer* l = chosen(); if (!l && !adjusting) return; Rgb c = i < 15 ? COLORS[i] : custom;
    if (i == 15) {
        static COLORREF own[16]; CHOOSECOLORW q{}; q.lStructSize = sizeof q; q.hwndOwner = win; const Rgb n = adjusting ? (grad_of ? adj.to : adj.from) : l->kind == layers::PICTURE && colors_of == 2 && swap_of < (int)l->swaps.size() ? l->swaps[swap_of] : colors_of == 0 ? l->fill : colors_of == 1 ? l->fade : l->line; q.rgbResult = RGB(n.r, n.g, n.b); q.lpCustColors = own; q.Flags = CC_FULLOPEN | CC_RGBINIT;
        if (!ChooseColorW(&q)) return; custom = c = {GetRValue(q.rgbResult), GetGValue(q.rgbResult), GetBValue(q.rgbResult)}; l = chosen(); if (!l && !adjusting) return;
    }
    if (adjusting) { edit([&] { (grad_of ? adj.to : adj.from) = c; if (adj.over < 5) adj.over = 100; }); return; }
    if (l->kind == layers::PICTURE) {
        edit([&] {
            if (colors_of == 2) { if (swap_of < (int)l->swaps.size()) l->swaps[swap_of] = c; }
            else { if (colors_of == 0) l->fill = c; else { l->fade = c; if (l->faded < 5) l->faded = 100; } if (l->paint < 5) l->paint = 100; }
            if (l->seen < 5) l->seen = 100;
        }); return;
    }
    edit([&] { if (colors_of == 0) { l->fill = c; if (l->solid < 5) l->solid = 100; if (l->seen < 5) l->seen = 100; } else if (colors_of == 1) { l->fade = c; if (l->faded < 5) l->faded = 100; } else { l->line = c; if (l->width < .5 && l->glow < .5) l->width = max(2., min(pic.w, pic.h) / 80.); } });
}
static void line_up(int i) {  // to the other pieces, or to the picture
    double b[4] = {1e9, 1e9, -1e9, -1e9}, t[4] = {1e9, 1e9, -1e9, -1e9}; layers::bounds(lay[sel], b[0], b[1], b[2], b[3]); for (int k = 0; k < (int)lay.size(); ++k) if (k != sel && !lay[k].hidden) layers::bounds(lay[k], t[0], t[1], t[2], t[3]);
    if (!blank || t[2] < t[0]) { t[0] = t[1] = 0; t[2] = pic.w; t[3] = pic.h; }
    const int k = i / 3; const double by = i % 3 == 0 ? t[k] - b[k] : i % 3 == 1 ? (t[k] + t[k + 2] - b[k] - b[k + 2]) / 2 : t[k + 2] - b[k + 2]; edit([&] { (k ? lay[sel].y : lay[sel].x) += by; });
}
static bool press_create(int id) {  // the buttons of the Create side
    Layer* l = chosen(); const int s = sel;
    if (id >= L_ROW) {
        const int i = id >= L_LOCK ? id - L_LOCK : id >= L_EYE ? id - L_EYE : id - L_ROW - 1; if (i >= (int)lay.size()) return true;
        if (id >= L_LOCK) edit([&] { lay[i].locked = !lay[i].locked; }); else if (id >= L_EYE) edit([&] { lay[i].hidden = !lay[i].hidden; });
        else if (i < 0) { create = adjusting = false; sel = -1; say(L"The picture under the shapes. To stretch or distort it, press Create, then Reshape the Picture."); }
        else { create = true; adjusting = false; if (sel != i) { sel = i; pulling = false; swap_of = 0; } }
        return true;
    }
    if (id >= P_SWAP && id < P_SWAP + 10) { swap_of = id - P_SWAP; return true; }
    if (id >= B_LINE_UP && id <= B_LINE_UP_LAST) { if (l && !l->locked) line_up(id - B_LINE_UP); return true; }
    if (id >= L_FONT) { if (l && id - L_FONT < (int)layers::fonts().size()) { last_font = layers::fonts()[id - L_FONT].name; edit([&] { const Layer was = *l; l->font = last_font; layers::reword(*l, was); }); } return true; }
    if (id >= L_SHAPE && id < L_SHAPE + (int)layers::SHAPES) { fly = 0; new_layer(id - L_SHAPE); return true; }
    if (id >= P_COLOR && id < P_COLOR + 16) { pick_color(id - P_COLOR); return true; }
    if (id >= P_PAIR && id < P_PAIR + 8) { edit([&] { const auto& q = adjust::PAIRS[id - P_PAIR]; adj.from = q.a; adj.to = q.b; if (adj.over < 5) adj.over = 100; }); return true; }
    switch (id) {
        case B_NOTHING: return true;
        case B_ADJUST: adjusting = true; create = false; sel = -1; fly = 0; say(L"These change the whole decal: the picture, shapes and text together. Double-click a slider to put it back."); return true;
        case B_FROM: case B_TO: grad_of = id - B_FROM; return true;
        case B_ROUND: edit([&] { adj.round = !adj.round; }); return true;
        case B_SHADED: edit([&] { adj.shaded = !adj.shaded; }); say(adj.shaded ? L"Tint: the gradient follows the light and dark parts of the picture." : L"The gradient covers the picture evenly."); return true;
        case B_PLAIN: edit([&] { adj = {}; }); return true;
        case B_NEW: if (may_lose()) new_blank(); return true;
        case B_CUT: create = adjusting = false; sel = -1; if (!lay.empty()) say(L"These tools work on the picture under the shapes. To cut into the shapes, press Merge on the Create side first."); return true;
        case B_CREATE: create = true; adjusting = false; if (pic.empty()) new_blank(); return true;
        case B_SHAPE: fly = fly == 1 ? 0 : 1; return true;
        case B_TEXT: fly = 0; new_layer(layers::WORDS); return true;
        case B_FONTS_UP: font_from -= font_rows; return true;
        case B_FONTS_DOWN: font_from += font_rows; return true;
        case B_MERGE: merge(); return true;
        case B_FILL: case B_FADE: case B_LINE: colors_of = id - B_FILL; if (l && l->cut) edit([&] { l->cut = false; }); return true;
        case B_HOLE: if (l && !l->cut) { edit([&] { l->cut = true; }); say(s == 0 && blank ? L"It is at the very bottom, so there's nothing under it to cut. Bring it forward." : L"Now it's a hole in everything under it."); } return true;
        case B_LAYERS: panel_on = !panel_on; if (fitted) fit(); return true;
        case B_PICTURE: fly = 0; ask_open(true); return true;
        case B_LIFT: lift(); return true;
        case B_MAGNET: magnet = !magnet; return true;
    }
    if (id < B_BOLD - 1 || id > B_STRAIGHT) return false;
    if (!l) return true;
    if (l->locked && id != B_COPY && id != B_FONT) { say(L"This layer is locked. Open its lock in the list first.", TEXT); return true; }
    switch (id) {
        case B_FONT: layers::load_fonts(); fly = fly == 2 ? 0 : 2; for (int i = 0; i < (int)layers::fonts().size(); ++i) if (layers::fonts()[i].name == l->font && (i < font_from || i >= font_from + font_rows)) font_from = i - 2; break;
        case B_BOLD: edit([&] { const Layer was = *l; l->bold = !l->bold; layers::reword(*l, was); }); break;
        case B_ITALIC: edit([&] { const Layer was = *l; l->italic = !l->italic; layers::reword(*l, was); }); break;
        case B_PULL: pulling = !pulling; say(pulling ? L"Distort: drag a corner or a side anywhere you like. Press it again to go back to resizing." : L"Corners resize it again."); break;
        case B_FLIPX: edit([&] { l->flip_x = !l->flip_x; }); break;
        case B_FLIPY: edit([&] { l->flip_y = !l->flip_y; }); break;
        case B_STRAIGHT: edit([&] { l->bend = l->wave = l->taper = l->slant = l->turn = 0; l->pull = {}; l->flip_x = l->flip_y = false; }); break;
        case B_COPY: edit([&] { Layer c = *l; c.locked = false; const double d = S(18) / zoom; c.x += d; c.y += d; lay.insert(lay.begin() + s + 1, c); sel = s + 1; }); break;
        case B_UP: if (s + 1 < (int)lay.size()) edit([&] { std::swap(lay[s], lay[s + 1]); sel = s + 1; }); break;
        case B_DOWN: if (s > 0) edit([&] { std::swap(lay[s], lay[s - 1]); sel = s - 1; }); break;
        case B_DELETE: edit([&] { lay.erase(lay.begin() + s); sel = -1; }); fly = 0; break;
    }
    return true;
}
static void press(int id) {
    if (id >= C_DECAL || car_on) if (car_press(id)) { InvalidateRect(win, nullptr, FALSE); return; }
    if (id >= L_FONT || (id >= B_LAYERS && id < P_PAINT) || (id >= P_COLOR && id < T_OPEN)) { press_create(id); InvalidateRect(win, nullptr, FALSE); return; }
    if (id >= T_REMOVE) { remove_sticker(id - T_REMOVE); return; }
    if (id >= T_OPEN) { if (id - T_OPEN < (int)thumbs.size()) { const fs::path f = thumbs[id - T_OPEN].file; open_file(f); } return; }
    if (id >= P_EDGE) { edge_color = EDGES[id - P_EDGE]; if (edge < .5 && !pic.empty()) edge = max(2., pic.pad() / 5.); dirty = dist_old = flat_old = true; }
    else if (id >= P_PAINT) paint = id - P_PAINT;
    else switch (id) {
        case B_OPEN: ask_open(); break;
        case B_PASTE: paste(); break;
        case B_REMOVE: remove_back(); break;
        case B_GAPS: gaps = !gaps; if (again && !once.empty() && pic.plain) { if (counted) pic_back(); pic.begin(); pic.px = once; again(); counted = pic_end(); changed(); } break;
        case B_WAND: tool = WAND; say(L"Click a color in the picture to remove it."); break;
        case B_ERASE: tool = ERASE; say(L"Paint over what you want gone. The wheel zooms, right mouse moves the picture."); break;
        case B_RESTORE: tool = RESTORE; say(L"Paint over what you want back."); break;
        case B_UNDO: undo(); forget(); changed(); break;
        case B_REDO: redo(); forget(); changed(); break;
        case B_FIT: fit(); break;
        case B_CARS: measure_cars(); break;
        case B_TOP: on_top = !on_top; SetWindowPos(win, on_top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); say(on_top ? L"This window stays above others. It shows over the game when that isn't in exclusive fullscreen." : L"This window no longer stays above others."); break;
        case B_SEND: send(); break;
        case B_LEFT: --thumb_from; break;
        case B_RIGHT: ++thumb_from; break;
        case B_FOLDER: { std::error_code e; fs::create_directories(folder, e); ShellExecuteW(win, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL); break; }
    }
    InvalidateRect(win, nullptr, FALSE);
}
static void down(int x, int y, bool twice = false) {
    mouse = {x, y};
    const int i = what_at(x, y);
    if (typing && !(i >= 0 && hits[i].id == B_WORDS && words)) stop_typing();
    if (fly && !fly_r.Contains((float)x, (float)y) && !(i >= 0 && (hits[i].id == B_SHAPE || hits[i].id == B_FONT || hits[i].id == C_PICK || hits[i].id == C_OPEN || hits[i].id == C_SHAPE || hits[i].id == C_FONT || hits[i].id == C_COLOR || hits[i].id == C_KEYS))) { fly = 0; if (i >= 0 && hits[i].id == B_NOTHING) return; }
    if (i >= 0) {
        const Hit h = hits[i];
        if (h.id == C_SEARCH) { typing = searching = true; caret = search.size(); InvalidateRect(win, nullptr, FALSE); return; }
        if (h.id == B_NAME) { searching = texting = false; numbering = -1; typing = true; caret = field().size(); InvalidateRect(win, nullptr, FALSE); return; }
        if (h.id == B_WORDS) { if (words) { fresh = false; caret = words_now.size(); } else type_words(false); InvalidateRect(win, nullptr, FALSE); return; }
        if (h.id == C_TEXT) { c_snap(); searching = false; numbering = -1; texting = typing = true; caret = field().size(); InvalidateRect(win, nullptr, FALSE); return; }
        if (h.value && h.id >= 7000) { c_snap(); if (twice && h.id != C_SIZE) { if (auto* d = cchosen()) (h.id == C_TURN ? d->turn : d->solid) = h.id == C_TURN ? 0.f : 100.f; c_commit(); return; } }
        if (car_on && h.id >= T_OPEN && h.id < T_REMOVE) { if (!car) { say(L"Pick a car first.", TEXT); return; } if (pen.on) pen_end(true); if (swapping) { swap_in(h.id - T_OPEN); return; } carry = h.id - T_OPEN; SetCapture(win); InvalidateRect(win, nullptr, FALSE); return; }
        if (h.id >= C_ROW && h.id < C_EYE) { press(h.id); if (GetKeyState(VK_CONTROL) < 0 || shift_down()) return; row_c_held = h.id - C_ROW; row_c_to = -1; row_at = {x, y}; SetCapture(win); return; }
        if (h.value && ours(h.id)) { snap(); if (twice && h.id != S_COLOR && h.id != S_MORE) { *h.value = h.id == S_SOLID ? 100 : h.id == S_MIDDLE ? 50 : 0; commit(); InvalidateRect(win, nullptr, FALSE); return; } }
        if (h.value) { held = h.id; held_value = h.value; held_lo = h.lo; held_hi = h.hi; held_r = h.r; if (held == S_TOL && again) { if (counted) pic_back(); pic.begin(); tol0 = -1; } SetCapture(win); slide(x); return; }
        if (h.id >= L_ROW && h.id < L_EYE) { press(h.id); if (h.id > L_ROW) { row_held = h.id - L_ROW - 1; row_to = -1; row_at = {x, y}; SetCapture(win); } return; }
        press(h.id); return;
    }
    InvalidateRect(win, nullptr, FALSE);
    if (car_on) { car_down(x, y, twice); return; }
    if (pic.empty() || !on_canvas(x, y)) return;
    if (space) { panning = true; pan0 = {x, y}; pox = ox; poy = oy; SetCapture(win); return; }
    if (create) {
        grip = grip_under(x, y); if (grip < 0) { const int k = layer_under(x, y); if (k != sel) { pulling = false; sel = k; } if (k >= 0) grip = 9; }
        if (grip == 9 && twice && lay[sel].kind == layers::WORDS) { grip = -1; type_words(false); }
        if (grip >= 0) { snap(); grip_was = lay[sel]; grip_at = on_pic(x, y); SetCapture(win); }
        InvalidateRect(win, nullptr, FALSE); return;
    }
    if (adjusting) return;
    const double u = (x - ox) / zoom, v = (y - oy) / zoom;
    if (!lay.empty() && layer_under(x, y) >= 0) { say(L"That's a shape or text. Press Create to change it, or Merge there to cut into it.", TEXT); return; }
    if (tool == WAND) {
        const int a = (int)std::floor(u), b = (int)std::floor(v);
        if (a < 0 || b < 0 || a >= pic.w || b >= pic.h) return;
        if (pic.px[((size_t)b * pic.w + a) * 4 + 3] < 8) { say(L"That's already removed."); return; }
        once = pic.px; remember([a, b] { return pic.remove_at(a, b, (int)tolerance); });
        run_removal(); counted = pic_end(); changed(); say(L"Removed. Too much or too little? Move the first slider.", GREEN);
    } else { forget(); stroking = true; pic.begin(); lx = u; ly = v; pic.brush(u, v, u, v, brush_size / 2, tool == RESTORE); SetCapture(win); InvalidateRect(win, nullptr, FALSE); }
}
static void move(int x, int y) {
    mouse = {x, y};
    if (held >= 0) { slide(x); return; }
    if (car_on) { car_hover(x, y); if (pen.on) InvalidateRect(win, nullptr, FALSE); }
    if (carry >= 0 || cgrip >= 0 || spinning || sliding || boxing || (pen.on && pen.held >= 0)) { car_mouse(x, y); return; }
    if (row_c_held >= 0) { if (row_c_to >= 0 || std::abs(y - row_at.y) > S(5)) { const int n = (int)wrap.d.size(), k = (int)std::lround((y - rows_r.Y) / (ROW * dpi)) + row_c; row_c_to = std::clamp(n - k, 0, n); InvalidateRect(win, nullptr, FALSE); } return; }
    if (grip >= 0) { drag(x, y); return; }
    if (row_held >= 0) {
        if (row_to >= 0 || std::abs(y - row_at.y) > S(5)) { const int k = (int)std::lround((y - rows_r.Y) / (ROW * dpi)) + row_from; row_to = std::clamp((int)lay.size() - k, 0, (int)lay.size()); InvalidateRect(win, nullptr, FALSE); }
        return;
    }
    if (panning) { ox = pox + x - pan0.x; oy = poy + y - pan0.y; fitted = false; }
    else if (stroking) { const double u = (x - ox) / zoom, v = (y - oy) / zoom; pic.brush(lx, ly, u, v, brush_size / 2, tool == RESTORE); lx = u; ly = v; if (adj.colors() || any_cut()) flat_old = true; }
    else { const int i = what_at(x, y), n = i < 0 ? -1 : hits[i].id; int t = -1; for (int k = 0; k < (int)tips.size(); ++k) if (tips[k].r.Contains((float)x, (float)y)) t = k;
           if (n == over && t == tip_now && (car_on || create || adjusting || tool == WAND || !on_canvas(x, y))) return; over = n; }
    InvalidateRect(win, nullptr, FALSE);
}
static void up() {
    if (held >= 7000) c_commit(); if (carry >= 0 || cgrip >= 0 || spinning || sliding || boxing || (pen.on && pen.held >= 0)) car_up();
    if (row_c_held >= 0) { if (row_c_to >= 0 && row_c_held < (int)wrap.d.size()) { const int from = row_c_held, to = row_c_to > from ? row_c_to - 1 : row_c_to; if (to != from) c_edit([&] { auto d = wrap.d[from]; wrap.d.erase(wrap.d.begin() + from); wrap.d.insert(wrap.d.begin() + to, d); cs = to; }); } row_c_held = row_c_to = -1; }
    if (held == S_TOL && again) { counted = pic_end(); changed(); }
    if (stroking) { pic_end(); changed(); }
    if (grip >= 0 || ours(held)) commit();
    if (row_held >= 0 && row_to >= 0 && row_held < (int)lay.size()) { const int from = row_held, to = row_to > from ? row_to - 1 : row_to; if (to != from) edit([&] { Layer l = lay[from]; lay.erase(lay.begin() + from); lay.insert(lay.begin() + to, l); sel = to; }); }
    row_held = row_to = -1;
    grip = -1; guide_x = guide_y = {};
    held = -1; held_value = nullptr; stroking = panning = false; ReleaseCapture(); InvalidateRect(win, nullptr, FALSE);
}
static void wheel(int x, int y, double turns) {
    if (car_on) { car_wheel(x, y, turns); return; }
    if (panel() && rows_r.Contains((float)x, (float)y)) { row_from -= (int)std::lround(turns); InvalidateRect(win, nullptr, FALSE); return; }
    if (fly == 2 && fly_r.Contains((float)x, (float)y)) { font_from -= (int)std::lround(turns * 3); InvalidateRect(win, nullptr, FALSE); return; }
    if (pic.empty() || !on_canvas(x, y)) return;
    const double z = std::clamp(zoom * std::pow(1.2, turns), .02, 32.), u = (x - ox) / zoom, v = (y - oy) / zoom;
    zoom = z; ox = x - u * z; oy = y - v * z; fitted = false; InvalidateRect(win, nullptr, FALSE);
}
static void put_letter(wchar_t c) {
    if (car_on && fresh) { car_field().clear(); caret = 0; fresh = false; } if (words && fresh) { words_now.clear(); caret = 0; fresh = false; }
    wstring& f = field(); if (c < 32 || c == 127 || f.size() >= 60 || (!words && !(car_on && car_math()) && wcschr(L"<>:\"/\\|?*", c))) return;
    caret = min(caret, f.size()); f.insert(caret++, 1, c); if (words) retype(); else if (!car_on) dirty = true; else car_typed();
}
static void letter(wchar_t c) { if (typing) { put_letter(c); InvalidateRect(win, nullptr, FALSE); } }
static void paste_words() { if (!OpenClipboard(win)) return; if (HANDLE a = GetClipboardData(CF_UNICODETEXT)) if (auto* t = (const wchar_t*)GlobalLock(a)) { for (size_t i = 0; t[i] && i < 60; ++i) put_letter(t[i] < 32 ? L' ' : t[i]); GlobalUnlock(a); } CloseClipboard(); InvalidateRect(win, nullptr, FALSE); }
static void key(WPARAM k, bool ctrl) {
    if (typing) {
        if (ctrl && k == 'V') { paste_words(); return; }
        if (words && fresh && (k == VK_BACK || k == VK_DELETE)) { words_now.clear(); caret = 0; fresh = false; retype(); InvalidateRect(win, nullptr, FALSE); return; }
        wstring& f = field(); const wstring was = f; caret = min(caret, f.size()); if (!ctrl && k != VK_SHIFT) { if (k == VK_BACK || k == VK_DELETE || k == VK_LEFT || k == VK_RIGHT || k == VK_HOME || k == VK_END) fresh = false; }
        if (k == VK_BACK && caret) f.erase(--caret, 1); else if (k == VK_DELETE && caret < f.size()) f.erase(caret, 1); else if (k == VK_LEFT && caret) --caret; else if (k == VK_RIGHT && caret < f.size()) ++caret;
        else if (k == VK_HOME) caret = 0; else if (k == VK_END) caret = f.size(); else if (k == VK_RETURN || k == VK_ESCAPE) { stop_typing(); InvalidateRect(win, nullptr, FALSE); return; } else if (!ctrl) return;
        if (words && (f != was || k == VK_BACK || k == VK_DELETE)) retype(); else if (f != was) { if (car_on) car_typed(); else dirty = true; }
        InvalidateRect(win, nullptr, FALSE); if (!ctrl) return;
        stop_typing();
    }
    if (car_on) { car_key(k, ctrl); return; }
    if (create && chosen() && grip < 0 && held < 0) {
        const double step = (shift_down() ? 10 : 1) * max(1., 1 / zoom); const Pt d{k == VK_LEFT ? -step : k == VK_RIGHT ? step : 0, k == VK_UP ? -step : k == VK_DOWN ? step : 0};
        if ((d.x || d.y) && lay[sel].locked) return;
        if (d.x || d.y) { edit([&] { lay[sel].x += d.x; lay[sel].y += d.y; }); return; }
        if (k == VK_DELETE || k == VK_BACK) { press(B_DELETE); return; }
        if (ctrl && k == 'D') { press(B_COPY); return; }
    }
    if (k == VK_ESCAPE) { if (fly) fly = 0; else { sel = -1; pulling = false; } InvalidateRect(win, nullptr, FALSE); return; }
    if (stroking || held >= 0 || grip >= 0) return;
    if (ctrl && k == 'Z') press(GetKeyState(VK_SHIFT) < 0 ? B_REDO : B_UNDO); else if (ctrl && k == 'Y') press(B_REDO); else if (ctrl && k == 'V') paste(); else if (ctrl && k == 'O') ask_open(); else if (ctrl && k == '0') press(B_FIT);
    else if (!ctrl && k == VK_OEM_4) { brush_size = max(2., brush_size / 1.2); } else if (!ctrl && k == VK_OEM_6) { brush_size = min(300., brush_size * 1.2); } else return;
    InvalidateRect(win, nullptr, FALSE);
}

static bool ready = false;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM a, LPARAM b) {
    switch (m) {
        case WM_SIZE: cw = LOWORD(b); ch = HIWORD(b); if (cw && ch) { if (fitted) fit(); InvalidateRect(h, nullptr, FALSE); } return 0;
        case WM_GETMINMAXINFO: { RECT r{0, 0, S(1010), S(690)}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); ((MINMAXINFO*)b)->ptMinTrackSize = {r.right - r.left, r.bottom - r.top}; return 0; }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); if (cw > 0 && ch > 0) { draw(); BitBlt(d, 0, 0, cw, ch, mem, 0, 0, SRCCOPY); } EndPaint(h, &p); return 0; }
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: SetFocus(h); down(GET_X_LPARAM(b), GET_Y_LPARAM(b), m == WM_LBUTTONDBLCLK); return 0;
        case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: { const int x = GET_X_LPARAM(b), y = GET_Y_LPARAM(b); if (car_on) { if (car && on_canvas(x, y) && !busy() && !fly) { cam_moves = false; KillTimer(h, 5); (m == WM_RBUTTONDOWN ? spinning : sliding) = true; spun = true; spin0 = {x, y}; cam0 = cam; SetCapture(h); } return 0; } if (!pic.empty() && on_canvas(x, y) && !stroking && held < 0 && grip < 0 && !fly) { panning = true; pan0 = {x, y}; pox = ox; poy = oy; SetCapture(h); } return 0; }
        case WM_MOUSEMOVE: { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); move(GET_X_LPARAM(b), GET_Y_LPARAM(b)); return 0; }
        case WM_MOUSELEAVE: mouse = {-1, -1}; over = -1; InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: up(); return 0;
        case WM_CAPTURECHANGED: if (stroking || held >= 0 || panning || grip >= 0 || row_held >= 0 || cgrip >= 0 || carry >= 0 || spinning || sliding || boxing || row_c_held >= 0) up(); return 0;
        case WM_MOUSEWHEEL: { POINT p{GET_X_LPARAM(b), GET_Y_LPARAM(b)}; ScreenToClient(h, &p); wheel(p.x, p.y, GET_WHEEL_DELTA_WPARAM(a) / 120.); return 0; }
        case WM_CHAR: letter((wchar_t)a); return 0;
        case WM_KEYDOWN: if (a == VK_SPACE && !typing) space = true; key(a, GetKeyState(VK_CONTROL) < 0); return 0;
        case WM_KEYUP: if (a == VK_SPACE) space = false; return 0;
        case WM_KILLFOCUS: space = false; return 0;
        case WM_SETCURSOR: if (LOWORD(b) == HTCLIENT) { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); const int i = what_at(p.x, p.y);
            SetCursor(LoadCursorW(nullptr, i >= 0 ? (hits[i].id == B_NOTHING ? IDC_ARROW : hits[i].id == B_NAME || hits[i].id == B_WORDS || hits[i].id == C_SEARCH || hits[i].id == C_TEXT ? IDC_IBEAM : IDC_HAND) : car_on ? car_cursor(p.x, p.y) : create && !space && !panning && on_canvas(p.x, p.y) ? (grip_under(p.x, p.y) >= 0 ? IDC_HAND : layer_under(p.x, p.y) >= 0 ? IDC_SIZEALL : IDC_ARROW) : !pic.empty() && !adjusting && on_canvas(p.x, p.y) ? (space || panning ? IDC_SIZEALL : IDC_CROSS) : IDC_ARROW)); return TRUE; } break;
        case WM_DROPFILES: { static wchar_t f[4096]; const UINT n = DragQueryFileW((HDROP)a, 0xFFFFFFFF, nullptr, 0); const bool ok = DragQueryFileW((HDROP)a, 0, f, 4096) != 0; DragFinish((HDROP)a); SetForegroundWindow(h); if (car_on) to_car_side(false); if (ok && create && !pic.empty()) { add_picture_file(f); return 0; } if (ok) { open_file(f); if (n > 1) say(L"I opened the first picture. Drop them one at a time."); } return 0; }
        case WM_DPICHANGED: { dpi = LOWORD(a) / 96.; auto* r = (RECT*)b; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); list_stickers(); return 0; }
        case WM_APP: finished(a != 0, (Report*)b); return 0;
        case WM_APP + 1: InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_APP + 2: measured(a != 0, (Report*)b); return 0;
        case WM_APP + 3: if (b == WM_LBUTTONUP || b == WM_RBUTTONUP) { back_again: if (hidden) tray(false); hidden = false; ShowWindow(h, IsIconic(h) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(h); InvalidateRect(h, nullptr, FALSE); } return 0;
        case WM_APP + 4: goto back_again;
        case WM_COPYDATA: { const auto* c = (const COPYDATASTRUCT*)b; if (c->dwData == 1 && c->cbData >= 2) { const wstring f((const wchar_t*)c->lpData, c->cbData / 2); PostMessageW(h, WM_APP + 5, 0, (LPARAM) new wstring(f)); } return TRUE; }
        case WM_APP + 5: { std::unique_ptr<wstring> f((wstring*)b); open_file(*f); return 0; }
        case WM_APP + 6: got_car((Got*)b); return 0;
        case WM_TIMER: if (a == 4) { KillTimer(h, 4); if (car_on) InvalidateRect(h, nullptr, FALSE); return 0; } if (a == 5) { if (cam_moves) cam_step(); else KillTimer(h, 5); return 0; } if (a == 3) { name_move(); return 0; } if (a == 2) { if (!busy()) { autosave(); car_autosave(); } return 0; } if (a == 1 && waiting && !working && (!game_running() || (!gave_up && wraps_are_old(home_)))) update_stickers(after); return 0;
        case WM_ACTIVATE: if (LOWORD(a) != WA_INACTIVE && ready) look_around(); return 0;
        case WM_CLOSE:
            if (!may_lose() || !may_leave_wrap()) return 0;
            if (measuring) { if (!ask(L"Stop scanning cars? The ones that are done are kept.")) return 0; stop_cars = true; }
            if (waiting || working) { dirty = false; drop_autosave(); hidden = true; ShowWindow(h, SW_HIDE); tray(true); return 0; }  // finishes, then ends by itself
            drop_autosave(); DestroyWindow(h); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, a, b);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    if (auto* f = (BOOL(WINAPI*)(HANDLE))(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")) f((HANDLE)-4); else SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    G::GdiplusStartupInput in; ULONG_PTR tok; G::GdiplusStartup(&tok, &in, nullptr);
    static wchar_t me[4096]; GetModuleFileNameW(nullptr, me, 4096); home_ = fs::path(me).parent_path(); folder = decal_folder(home_);
    for (const wchar_t* k : {L" --paint", L" --decals", L" --car ", L" --drop", L" --lift", L" --tint "}) if (wcsstr(GetCommandLineW(), k)) ExitProcess(for_the_game());
    if (HWND other = FindWindowW(WINDOW_KIND, nullptr)) {  // already open: show that one
        DWORD id = 0; GetWindowThreadProcessId(other, &id); AllowSetForegroundWindow(id); SendMessageW(other, WM_APP + 4, 0, 0);
        int n = 0; if (LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n)) { if (n > 1) { COPYDATASTRUCT c{1, (DWORD)(wcslen(v[1]) * 2), v[1]}; SendMessageW(other, WM_COPYDATA, 0, (LPARAM)&c); } LocalFree(v); }
            return 0;
    }
    WNDCLASSW c{}; c.style = CS_DBLCLKS; c.lpfnWndProc = proc; c.hInstance = inst; c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); c.lpszClassName = WINDOW_KIND; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&c);
    { HDC d = GetDC(nullptr); dpi = GetDeviceCaps(d, LOGPIXELSX) / 96.; ReleaseDC(nullptr, d); }
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); RECT r{0, 0, S(1200), S(780)}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    const int W = min<int>(r.right - r.left, wa.right - wa.left), H = min<int>(r.bottom - r.top, wa.bottom - wa.top);
    win = CreateWindowExW(WS_EX_ACCEPTFILES, c.lpszClassName, TITLE, WS_OVERLAPPEDWINDOW, wa.left + (wa.right - wa.left - W) / 2, wa.top + (wa.bottom - wa.top - H) / 2, W, H, nullptr, nullptr, inst, nullptr);
    linked = have_tool(); list_stickers(); count_cars(); if (linked && cars_ready < cars_all) status = L"Welcome. Press the car at the top left once, so that decals follow the bodywork of every car."; else if (linked && !thumbs.empty()) status = L"Drop a picture to make a new decal, or click one above to change it.";
    fresh_icon();
    old_decals();  // before anything is made: how much fits depends on it
    ready = true; ShowWindow(win, SW_SHOWDEFAULT);
    UpdateWindow(win);
    old_programs();
    look_around(); SetTimer(win, 2, 2500, nullptr); SetTimer(win, 3, 50, nullptr);
    if (std::error_code e; linked && pic.empty() && fs::exists(folder / L"Editable" / AUTOSAVE, e)) {  // it ended without asking last time
        std::vector<uint8_t> b; project::State q;
        if (slurp(folder / L"Editable" / AUTOSAVE, b) && project::load(b, q, decode) && ask(L"You have a decal from last time that wasn't sent yet. Open it? No deletes it.", true)) { const wstring n = q.name; open_state(q); opened.clear(); name = n.empty() ? free_name(L"My Decal") : n; dirty = true; saved_since = false; say(L"Here it is, the way it was.", GREEN); }
        else fs::remove(folder / L"Editable" / AUTOSAVE, e);
    }
    int n = 0; if (LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n)) { if (n > 1 && pic.empty()) open_file(v[1]); LocalFree(v); }  // a picture dropped on the program itself
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    stop_cars = true; if (getter.joinable()) getter.join(); if (worker.joinable()) worker.join(); if (measurer.joinable()) measurer.join();
    ExitProcess(0);
}
