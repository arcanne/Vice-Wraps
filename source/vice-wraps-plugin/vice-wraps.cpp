// Vice Wraps: whole-car designs as real paint (GTA VI build 1.0.2.1, VISE, offline story mode).
// The game has its own full-body designs ("liveries"). One of them is fitted to your car, and the two pictures it uses are
// swapped for the ones Decal Designer made. Only the pictures and settings of that one design in memory change; they are put
// back when you take the design off. Nothing in the game's files changes.
#include <vise.hpp>
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include <condition_variable>
#include <mutex>
#include "model_parts.inc"
#include "live.hpp"
#include "../editor/cracks.hpp"

namespace {
constexpr uint32_t kStamp = 0x6AF783D4u, kImageSize = 0x0B06D000u, kNativeSize = 0x0B073000u;
constexpr uint64_t kCatalogRva = 0x0AB83EB8u, kHeapRva = 0x0AB83EC0u, kPictureRva = 0x063E0CA0u;
constexpr uint64_t kAdd = 0xF8D9720AB9633C40ull, kRemove = 0xBAF45734DD937C4Eull;
constexpr uint64_t kPaintsRva = 0x0A922F70u; constexpr uint32_t kPaint = 0xFDB508CBu;  // the game's list of paints; the slot of a car's main paint
constexpr uint32_t kLivery = 0x805D8F10u, kLayer = 0x46268FEEu;
const vise_host_api_v1* host = nullptr;
uint64_t base = 0; FILE* out = nullptr; SRWLOCK file_lock = SRWLOCK_INIT;

void line(const char* f, ...) {
    AcquireSRWLockExclusive(&file_lock);
    if (out) { va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); fputc('\n', out); fflush(out); }
    ReleaseSRWLockExclusive(&file_lock);
}
bool copy_in(uint64_t p, void* o, size_t n) {
    if (p < 0x10000 || p + n < p || (p >> 47)) return false;
    SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), o, n, &got) && got == n;
}
bool copy_out(uint64_t p, const void* v, size_t n) { SIZE_T got = 0; return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(p), v, n, &got) && got == n; }
template <class T> bool rd(uint64_t p, T* o) { return copy_in(p, o, sizeof(T)); }

// ---- parts: every full-body design in the game's catalog, and the name of its record ----
struct Part { uint32_t hash, slot; uint64_t rec; uint32_t name; };  // name: 0 when it isn't known
std::vector<Part> parts; struct Scan { bool on = false, done = false; uint64_t heap = 0, offs = 0; uint32_t count = 0, at = 0; } scan;
uint32_t name_of(uint64_t rec) {  // part -> its settings -> the design's record
    uint64_t p = 0, t = 0, tm = 0; uint32_t v[2] = {};
    if (!rd(rec + 0x30, &p) || !rd(p, &t) || !rd(t + 0x10, &tm) || !copy_in(tm + 16, v, 8)) return 0;
    return v[1] == 0x447688F1u || v[1] == 0x91DC6B5Fu ? v[0] : 0;
}
bool scan_begin() {
    uint64_t cat = 0; uint32_t cap = 0; scan = Scan{}; parts.clear();
    if (!rd(base + kCatalogRva, &cat) || !rd(base + kHeapRva, &scan.heap) || !rd(cat + 0x10, &cap) || !rd(cat + 0x14, &scan.count) || !rd(cat + 0x18, &scan.offs) || !scan.count || scan.count > cap || scan.count > 262144) return false;
    return scan.on = true;
}
void scan_step() {
    static uint32_t o[1200]; const uint32_t n = std::min<uint32_t>(1200, scan.count - scan.at);
    if (copy_in(scan.offs + scan.at * 4ull, o, n * 4ull)) for (uint32_t i = 0; i < n; ++i) {
        uint8_t h[0x24]; uint64_t meta; Part p{}; if (!o[i] || !copy_in(p.rec = scan.heap + o[i], h, sizeof h) || h[0x19] > 1) continue;
        memcpy(&meta, h + 0x10, 8); memcpy(&p.hash, h + 0x20, 4); if (!p.hash || !rd(meta + 0x0C, &p.slot) || (p.slot != kLivery && p.slot != kLayer)) continue;
        if (p.slot == kLivery) p.name = name_of(p.rec); parts.push_back(p);
    }
    scan.at += n; if (scan.at < scan.count) return; scan.on = false; scan.done = true; int l = 0, k = 0; for (auto& p : parts) { l += p.slot == kLivery; k += p.name != 0; } line("PARTS %zu, designs %d, with a record %d", parts.size(), l, k);
}
const Part* part(uint32_t hash) { for (auto& p : parts) if (p.hash == hash) return &p; return nullptr; }
bool call(uint64_t hash, const uint64_t* a, uint32_t n) { vise_native_ctx_v1 c; memset(&c, 0, sizeof c); c.size = sizeof c; c.arg_count = n; for (uint32_t i = 0; i < n; ++i) c.args[i] = a[i]; return host->invoke_native(host->ctx, hash, &c) == VISE_OK; }
struct Car { uint64_t h[2]; uint64_t model; bool operator==(const Car& o) const { return h[0] == o.h[0] && h[1] == o.h[1]; } };
bool fit(const Car& car, const Part& p, bool on) {
    uint8_t h[0x24]; uint32_t hash; if (!copy_in(p.rec, h, sizeof h)) return false; memcpy(&hash, h + 0x20, 4); if (hash != p.hash) return false;
    const uint8_t one = 1, zero = 0; const bool opened = h[0x19] == 0 && copy_out(p.rec + 0x19, &one, 1);  // for the length of this call the part may be fitted
    const uint64_t a[4] = {car.h[0], car.h[1], p.hash, 0}; const bool ok = call(on ? kAdd : kRemove, a, on ? 4 : 3); if (opened) copy_out(p.rec + 0x19, &zero, 1); return ok;
}
bool on_car(const Car& car, std::vector<uint64_t>* v) {  // the parts it wears; the two functions are checked first
    constexpr uint64_t body = 0x04ABE000u, lookup = 0x00D35050u, comp = 0x04E68150u; static int ok = 0;
    if (!ok) {
        uint8_t c[0x60]; bool a = false, b = false;
        if (copy_in(base + body, c, sizeof c)) for (size_t i = 0; i + 11 <= sizeof c; ++i) { const auto to = [&](size_t k) { int32_t r; memcpy(&r, c + k + 1, 4); return body + k + 5 + (int64_t)r; }; if (!a && c[i] == 0x89 && c[i + 1] == 0xD6 && c[i + 2] == 0xE8) a = to(i + 2) == lookup; if (!b && !memcmp(c + i, "\x8B\x88\x9C\0\0\0\xE8", 7)) b = to(i + 6) == comp; }
        ok = a && b ? 1 : -1; if (ok < 0) line("PARTS OF A CAR can't be read");
    }
    if (ok < 0) return false;
    alignas(16) const uint64_t h[2] = {car.h[0], car.h[1]}; const uint64_t e = ((uint64_t(*)(const void*))(base + lookup))(h); uint32_t id = 0, n = 0; uint64_t list = 0;
    if (!e || !rd(e + 0x9C, &id) || !id) return false; const uint64_t m = ((uint64_t(*)(uint32_t))(base + comp))(id);
    if (!m || !rd(m + 0x304, &n) || !rd(m + 0x308, &list) || n > 1024) return false; v->resize(n); return !n || copy_in(list, v->data(), n * 8ull);
}
bool has(const Car& car, const Part& p) { std::vector<uint64_t> v; if (!on_car(car, &v)) return false; for (uint64_t r : v) if (r == p.rec) return true; return false; }

// ---- the car's own paint ----
const std::vector<uint32_t>& paints() {  // the names of all paints, sorted
    static std::vector<uint32_t> o; if (!o.empty()) return o; uint64_t cat = 0, heap = 0, offs = 0; uint32_t cap = 0, n = 0;
    if (!rd(base + kPaintsRva, &cat) || !rd(base + kHeapRva, &heap) || !rd(cat + 0x10, &cap) || !rd(cat + 0x14, &n) || !rd(cat + 0x18, &offs) || !n || n > cap || n > 8192) return o;
    std::vector<uint32_t> at(n); if (!copy_in(offs, at.data(), n * 4ull)) return o; for (uint32_t a : at) if (uint32_t h = 0; a && rd(heap + a + 0x20, &h) && h) o.push_back(h); std::sort(o.begin(), o.end()); line("PAINTS %zu", o.size()); return o;
}
bool paint_of(const Car& car, uint32_t* o) {  // its color and second color, by name
    std::vector<uint64_t> v; const auto& all = paints(); if (all.empty() || !on_car(car, &v)) return false; const auto known = [&](uint32_t h) { return h && std::binary_search(all.begin(), all.end(), h); };
    for (uint64_t rec : v) {
        uint64_t meta = 0, list = 0; uint32_t slot = 0, n = 0; if (!rd(rec + 0x10, &meta) || !rd(meta + 0x0C, &slot) || slot != kPaint || !rd(rec + 0x2C, &n) || !rd(rec + 0x30, &list)) continue;
        for (uint32_t i = 0; i < std::min<uint32_t>(n & 0xFFFF, 16); ++i) {
            uint64_t c = 0, m = 0; if (!rd(list + i * 8ull, &c)) break; rd(c + 0x10, &m);
            for (uint64_t from : {m, c}) if (uint32_t q[16]; from && copy_in(from, q, sizeof q)) {
                std::string t; for (uint32_t x : q) { char h[12]; snprintf(h, sizeof h, " %08X", x); t += h; } line("PAINT%s", t.c_str());
                for (int k : {5, 4, 6}) if (known(q[k])) { o[0] = q[k]; o[1] = known(q[k + 1]) ? q[k + 1] : 0xBBE2B9FDu; return true; }
            }
        }
    }
    return false;
}

// ---- spare pictures: how a wrap can change while you play ----
// The game only learns of pictures when it starts, but it gets what is in them from memory, where vise-textures keeps them.
// Decal Designer adds empty pairs. A wrap that was made or changed after the start goes into one of those.
// Each is used ONCE until the game ends: it reads the small sizes of a picture one time and keeps them, and only the big ones come
// and go. A pair with a second wrap in it shows that one up close and the first one from further away or at a slant.
// Most are whole. The others hold everything but the biggest size, which is a quarter of the memory (and the start of a whole one).
constexpr int kSpares = 40, kKeep = 4; constexpr uint64_t kBlob = 22413312, kHalf = 5636096, kFirstKey = 0xFFFFF5A100000001ull, kSpareKey = kFirstKey + 0x80000000ull, kLift = 0x0FFFFFFF;  // kLift: the wrap without the decals you are moving
struct Spare { uint64_t at[2] = {}, size = 0, n = 0, time = 0; bool used = false; bool there() const { return at[0] && at[1]; } uint64_t color(int i) const { return kSpareKey + i * 8ull; } }; Spare spares[kSpares]; std::string home;
uint64_t spare_mark() { static volatile uint64_t a = 0x3130455241505356ull; return a ^ 0xA5C396E15A3C691Eull; }  // never written out in one piece, so that only the pictures have it
void spare_seen(uint64_t at) {  // the mark, which one, the mark turned around; the same again at the end
    uint64_t a[4], b[4]; if (!copy_in(at, a, 32) || a[2] != ~a[0] || a[1] >= kSpares * 2 || (a[3] != kBlob && a[3] != kHalf) || !copy_in(at + a[3] - 32, b, 32) || memcmp(a, b, 32)) return; auto& s = spares[a[1] / 2]; auto& to = s.at[a[1] % 2]; if (!to) { to = at; s.size = a[3]; }
}
uint64_t file_time(const std::string& f) { WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExA(f.c_str(), GetFileExInfoStandard, &d)) return 0; return (uint64_t)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime; }
uint64_t started() { static uint64_t t = 0; if (!t) { FILETIME a, b, c, d; if (GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d)) t = (uint64_t)a.dwHighDateTime << 32 | a.dwLowDateTime; } return t; }
std::string paint_file(uint64_t n, int which) { if (n == kLift) return home + (which ? "\\scripts\\vice_wraps\\lift_m.dgtex" : "\\scripts\\vice_wraps\\lift_c.dgtex"); char b[64]; snprintf(b, sizeof b, "\\mods\\textures\\vwrap_%07llx_%c.dgtex", (unsigned long long)n, which ? 'm' : 'c'); return home + b; }
bool fill(const std::string& file, uint64_t key, uint64_t at, uint64_t size) {  // a finished picture file into a spare one
    static std::vector<uint8_t> b; FILE* f = fopen(file.c_str(), "rb"); if (!f) return false; b.resize(kBlob + 513); const size_t n = fread(b.data(), 1, b.size(), f); fclose(f); uint64_t k = 0; if (n == kBlob + 512) memcpy(&k, &b[16], 8); uint64_t mark[2] = {}; if (!copy_in(at, mark, 16) || mark[0] != spare_mark()) return false;  // it isn't empty anymore
    return n == kBlob + 512 && !memcmp(b.data(), "DGTX", 4) && k == key && copy_out(at, &b[512], size);
}
bool inside_spare(uint64_t p, uint64_t n) { for (auto& s : spares) for (uint64_t a : s.at) if (a && p >= a && p + n <= a + s.size) return true; return false; }
void rest_spares() { for (auto& s : spares) if (!s.used) for (uint64_t a : s.at) if (a) VirtualUnlock(reinterpret_cast<void*>(a), (size_t)s.size); }  // not locked, so this only tells Windows that they needn't take up memory until they are used
std::atomic<uint64_t> lift_key{0}; uint64_t lift_next = 0;  // what the wrap without the decals you are moving is made of
// The same for what is on the windows: blank sheets the game knows from the start (make_sets in car_view.inc), one set for each change.
constexpr uint64_t kPane = 90112; std::map<uint64_t, uint64_t> panes; std::multimap<uint64_t, uint64_t> panes_all; std::mutex pane_lock;  // which car, set and piece -> where its picture is
uint64_t pane_mark() { static volatile uint64_t a = 0x3247455241505356ull; return a ^ 0xA5C396E15A3C691Eull; }
void pane_seen(uint64_t at) { uint64_t a[4], b[4]; if (!copy_in(at, a, 32) || a[2] != ~a[0] || a[3] != kPane || !copy_in(at + kPane - 32, b, 32) || memcmp(a, b, 32)) return; std::lock_guard<std::mutex> g(pane_lock); panes_all.emplace(a[1], at); }
// VISE gives the game all new pictures out of ONE block of memory. What it read the files into before that is let go of, but still
// lies around with the same marks: writing there breaks whatever has that memory now (0.21.3 to 0.21.8 did). So only those in the block count.
uint64_t block_of(uint64_t p) { MEMORY_BASIC_INFORMATION m; return VirtualQuery(reinterpret_cast<void*>(p), &m, sizeof m) && m.State == MEM_COMMIT ? (uint64_t)m.AllocationBase : 0; }
void pick_panes() {
    std::lock_guard<std::mutex> g(pane_lock); uint64_t block = 0; for (auto& s : spares) if (s.at[0] && !block) block = block_of(s.at[0]); panes.clear(); size_t stray = 0;
    for (auto& [id, p] : panes_all) if (block && block_of(p) == block) panes[id] = p; else ++stray; panes_all.clear(); line("WINDOW pieces: %zu, and %zu old copies left alone", panes.size(), stray);
}
bool pane_good(uint64_t p, uint64_t id) { uint64_t a[4], b[4]; return copy_in(p, a, 32) && copy_in(p + kPane - 32, b, 32) && a[0] == pane_mark() && a[1] == id && a[2] == ~a[0] && a[3] == kPane && !memcmp(a, b, 32); }  // right before it is written to
std::map<std::string, std::string> glass_on; std::set<uint64_t> glass_used; bool glass_waits = false;  // the films of a wrap -> the set they went into
std::string live_glass(const std::string& l);
std::thread& filler = *new std::thread; std::atomic<int> filling{0};  // 0 nothing, 1 at it, 2 done, 3 it didn't work

// ---- the designs' records in memory ----
// 0xD0 bytes: name at 8, 0x10 mask, 0x18 second mask, 0x20 colors, from 0x38 six lists of 32 (count, room, address), from 0x98 settings.
constexpr uint32_t kRecord = 0xD0, kTail = 0x98, kLists = 6, kBytes[kLists] = {0x300, 0x280, 0x280, 0x280, 0x80, 0x80};
struct Record { uint64_t at; uint8_t b[kRecord]; uint8_t lists[kLists][0x300]; bool whole;
    uint64_t q(uint32_t o) const { uint64_t v; memcpy(&v, b + o, 8); return v; } uint32_t name() const { uint32_t v; memcpy(&v, b + 8, 4); return v; } };
bool read_all(uint64_t at, Record* f) {
    f->at = at; f->whole = false; if (!copy_in(at, f->b, kRecord)) return false; uint64_t head; memcpy(&head, f->b, 8); bool ok = head == base + kPictureRva && !(f->q(8) >> 32);
    for (int i = 0; i < 8; ++i) f->b[i] ^= 0xFF;  // so that a copy of ours is never taken for a record
    for (uint32_t i = 0; i < kLists; ++i) { uint32_t n[2]; memcpy(n, f->b + 0x38 + i * 16, 8); ok = ok && n[0] == 32 && n[1] == 32 && copy_in(f->q(0x40 + i * 16), f->lists[i], kBytes[i]); }
    return f->whole = ok;
}
std::thread& reader = *new std::thread; std::atomic<bool> reading{false}, stop{false}; std::atomic<bool> looked{false};
std::multimap<uint32_t, uint64_t> places;              // name -> where; belongs to the reader while it reads
struct Changed { Record stock, now; }; std::map<uint32_t, std::vector<Changed>> changed;  // the ones that are ours now
void look() {
    constexpr int kThreads = 3; constexpr size_t kPiece = 1 << 20; static uint8_t b[kThreads][kPiece]; const uint64_t want = base + kPictureRva, mark = spare_mark(), pane = pane_mark(); const ULONGLONG t0 = GetTickCount64(); std::multimap<uint32_t, uint64_t> all; std::map<uint64_t, bool> lists;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); MEMORY_BASIC_INFORMATION m; uint64_t at = 0x10000; struct Piece { uint64_t from; uint32_t size; }; std::vector<Piece> todo;
    while (at < 0x7FFFFFFF0000ull && !stop && VirtualQuery(reinterpret_cast<void*>(at), &m, sizeof m)) {
        const uint64_t from = (uint64_t)m.BaseAddress, size = m.RegionSize; at = from + size; if (!size) break;
        if (m.State != MEM_COMMIT || m.Type != MEM_PRIVATE || (m.Protect & 0xFF) != PAGE_READWRITE || (m.Protect & (PAGE_GUARD | PAGE_WRITECOMBINE | PAGE_NOCACHE))) continue;
        for (uint64_t p = 0; p < size; p += kPiece) if (const uint64_t c = std::min<uint64_t>(kPiece, size - p); !inside_spare(from + p, c)) todo.push_back({from + p, (uint32_t)c});
    }
    std::atomic<size_t> next_{0}; std::atomic<uint64_t> bytes{0}; std::vector<std::pair<uint64_t, int>> hits; std::mutex hits_lock;  // where, and which of the three it is
    const auto go = [&](int t) {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); std::vector<std::pair<uint64_t, int>> mine; const uint64_t* q = reinterpret_cast<const uint64_t*>(b[t]);
        for (size_t k; !stop && GetTickCount64() - t0 < 90000 && (k = next_++) < todo.size();) { const Piece& p = todo[k]; if (!copy_in(p.from, b[t], p.size)) continue; bytes += p.size; for (size_t i = 0; i < p.size / 8; ++i) if (q[i] == want) mine.push_back({p.from + i * 8, 0}); else if (q[i] == mark) mine.push_back({p.from + i * 8, 1}); else if (q[i] == pane) mine.push_back({p.from + i * 8, 2}); }
        std::lock_guard<std::mutex> g(hits_lock); hits.insert(hits.end(), mine.begin(), mine.end());
    };
    { std::vector<std::thread> more; for (int t = 1; t < kThreads; ++t) more.emplace_back(go, t); go(0); for (auto& t : more) t.join(); }
    std::sort(hits.begin(), hits.end());  // from the lowest address on, as it always was: the first copy of a thing counts
    for (auto& [p, what] : hits) { if (stop) break; if (what == 1) spare_seen(p); else if (what == 2) pane_seen(p); else { static Record f; if (read_all(p, &f) && lists.emplace(f.q(0x40), true).second) all.emplace(f.name(), f.at); } } const uint64_t mb = bytes;
    int have = 0, whole = 0, used = 0; for (auto& s : spares) { have += s.there(); whole += s.there() && s.size == kBlob; used += s.used; } rest_spares(); line("SPARE pictures: %d (%d whole), %d used", have, whole, used); pick_panes(); places.swap(all); line("LOOKED through %llu MB in %llu ms: %zu records", (unsigned long long)(mb >> 20), GetTickCount64() - t0, places.size()); looked = true; reading = false;
}
void read_now() { if (reading) return; reading = true; if (reader.joinable()) reader.join(); reader = std::thread(look); }
bool same(const Record& f) {  // is it still that very record, the way we left it?
    static Record n; if (!read_all(f.at, &n) || memcmp(n.b, f.b, kRecord)) return false; for (uint32_t i = 0; i < kLists; ++i) if (memcmp(n.lists[i], f.lists[i], kBytes[i])) return false; return true;
}
bool put(Record& f, const Record& to) {
    if (!same(f)) return false; bool ok = true; for (uint32_t i = 0; i < kLists; ++i) if (memcmp(f.lists[i], to.lists[i], kBytes[i])) ok = copy_out(f.q(0x40 + i * 16), to.lists[i], kBytes[i]) && ok;
    if (memcmp(f.b + kTail, to.b + kTail, kRecord - kTail)) ok = copy_out(f.at + kTail, to.b + kTail, kRecord - kTail) && ok; ok = copy_out(f.at + 0x10, to.b + 0x10, 24) && ok; f = to; return ok;
}
// The settings with which the game shows a picture as it is, the same as in one of its own designs (for the Jugular). The names
// are hashes of plain words: "component 0" to "component 31", "red", "black", "default black", "gloss", "default", "amber orange".
uint32_t name_hash(const char* t) { uint32_t h = 0; for (; *t; ++t) { h += (uint8_t)*t; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
void settings(Record& to) {
    const uint32_t red = 0x9872324Cu, black = 0x2A13D29Au, plain = 0xE4DF46D5u; memset(to.lists, 0, sizeof to.lists); const auto set = [&](uint32_t k, uint32_t at, uint32_t v) { memcpy(to.lists[k] + at * 4, &v, 4); };
    for (uint32_t i = 0; i < 32; ++i) { char t[16]; snprintf(t, sizeof t, "component %u", i); set(0, i * 6, name_hash(t)); set(0, i * 6 + 2, 0x3F800000u); set(4, i, i == 0 ? 0x0488C0A1u : i == 1 ? black : red);
        for (uint32_t k = 1; k < 4; ++k) { set(k, i * 5 + 1, i == 1 ? black : red); set(k, i * 5 + 2, 0xBBE2B9FDu); set(k, i * 5 + 3, k > 1 || i > 1 ? plain : i ? 0xF73666BAu : 0xB66AF745u); set(k, i * 5 + 4, 0x494B44ABu); } }
    const uint32_t tail[14] = {3, 3, 0, 0, 0, 0, 0, 2, 0, 2, 0x3F800000u, 0x3F800000u, 0x3F800000u, 0}; memcpy(to.b + kTail, tail, sizeof tail);
}
int wear(uint32_t name, uint64_t mask, uint64_t color, const uint32_t tint[2]) {  // our two pictures into that design. How many records took them
    auto& v = changed[name];
    v.erase(std::remove_if(v.begin(), v.end(), [](const Changed& c) { return !same(c.now); }), v.end());
    if (v.empty()) for (auto [a, e] = places.equal_range(name); a != e; ++a) { Changed c{}; if (read_all(a->second, &c.stock) && c.stock.name() == name && (c.stock.q(0x10) >> 40) != 0xFFFFF5) { c.now = c.stock; v.push_back(c); } }
    int n = 0; for (auto& c : v) { Record to = c.stock; const uint64_t q[3] = {mask, 0, color}; memcpy(to.b + 0x10, q, 24); settings(to);
        // Soft edges go through a plain color: in lists 1 to 3 an entry is 0, color, second color, finish and one more name.
        if (tint[0]) for (uint32_t k = 1; k < 4; ++k) for (uint32_t i = 0; i < 32; ++i) { memcpy(to.lists[k] + i * 20 + 4, &tint[0], 4); if (tint[1]) memcpy(to.lists[k] + i * 20 + 8, &tint[1], 4); }
        n += put(c.now, to); } return n;
}
void give_back(uint32_t name) { if (auto i = changed.find(name); i != changed.end()) { for (auto& c : i->second) put(c.now, c.stock); changed.erase(i); } }

// ---- which of the game's designs carries ours ----
struct Worn { Car car; uint32_t carrier; uint64_t mask, color; std::vector<uint32_t> own; uint64_t from = 0, version = 0; }; std::vector<Worn> worn;
std::map<uint64_t, uint32_t> carriers;                  // model -> the design that works on it
std::map<uint64_t, std::vector<uint32_t>> not_these;    // model -> ones that didn't stay on
// Both are kept: "<model> + <design>" worked, "<model> - <design>" didn't.
void read_carriers() {
    static bool read = false; if (read) return; read = true; FILE* f = fopen((home + "\\scripts\\vice_wraps\\carriers.txt").c_str(), "r"); if (!f) return; char l[80], c; unsigned long long m; unsigned h;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "%llx %c %x", &m, &c, &h) == 3) { if (c == '+') carriers[m] = h; else if (c == '-') not_these[m].push_back(h); } fclose(f);
}
void write_carriers() {
    CreateDirectoryA((home + "\\scripts\\vice_wraps").c_str(), nullptr); FILE* f = fopen((home + "\\scripts\\vice_wraps\\carriers.txt").c_str(), "w"); if (!f) return;
    for (auto& [m, h] : carriers) fprintf(f, "%016llX + %08X\n", (unsigned long long)m, h); for (auto& [m, v] : not_these) for (uint32_t h : v) fprintf(f, "%016llX - %08X\n", (unsigned long long)m, h); fclose(f);
}
bool still_ours(uint32_t name) { auto i = changed.find(name); if (i == changed.end()) return false; for (auto& c : i->second) if (same(c.now)) return true; return false; }
std::vector<uint32_t> choices(uint64_t m) {
    std::vector<uint32_t> o; const auto good = [&](uint32_t h) { const Part* p = part(h); if (!p || p->slot != kLivery || !p->name || !places.count(p->name)) return false; for (auto& c : carriers) if (c.second == h && c.first != m) return false; auto& no = not_these[m]; return std::find(no.begin(), no.end(), h) == no.end() && std::find(o.begin(), o.end(), h) == o.end(); };
    for (uint32_t h : {0x51946ADFu, 0xCA1013BDu}) for (auto& k : kModels) if (k.model == m) for (uint32_t i = 0; i < k.count; ++i) if (kModelParts[k.first + i] == h && good(h)) o.push_back(h);  // tried and good
    for (auto& k : kModels) if (k.model == m) for (uint32_t i = 0; i < k.count; ++i) if (good(kModelParts[k.first + i])) o.push_back(kModelParts[k.first + i]);
    const size_t own = o.size(); size_t other = 0;  // then ones of other cars, the ones that fit the most cars first
    static std::vector<std::pair<int, uint32_t>> wide; if (wide.empty()) { std::map<uint32_t, int> n; for (uint32_t h : kModelParts) if (const Part* p = part(h); p && p->slot == kLivery) ++n[h]; for (auto& q : n) wide.push_back({-q.second, q.first}); std::sort(wide.begin(), wide.end()); }
    for (auto& q : wide) if (other < 12 && good(q.second)) { o.push_back(q.second); ++other; } line("CHOICES for %016llX: %zu own, %zu others", (unsigned long long)m, own, other); return o;
}

// The game saves the design we used as if it were the car's own. So it is written down what the car had: "<model> <used> <own>...".
std::map<std::pair<uint64_t, uint32_t>, std::vector<uint32_t>>& own_book() {
    static std::map<std::pair<uint64_t, uint32_t>, std::vector<uint32_t>> m; static bool read = false; if (read) return m; read = true; FILE* f = fopen((home + "\\scripts\\vice_wraps\\own_paint.txt").c_str(), "r"); if (!f) return m; char l[600];
    while (fgets(l, sizeof l, f)) { unsigned long long a; unsigned b, c; int n = 0; if (sscanf(l, "%llx %x%n", &a, &b, &n) < 2) continue; auto& v = m[{a, b}]; v.clear(); for (const char* q = l + n; sscanf(q, " %x%n", &c, &n) == 1 && v.size() < 16; q += n) v.push_back(c); } fclose(f); return m;
}
void write_own(uint64_t model, uint32_t used, const std::vector<uint32_t>& own) {
    if (std::find(own.begin(), own.end(), used) != own.end()) return; auto& m = own_book(); if (auto i = m.find({model, used}); i != m.end() && i->second == own) return; m[{model, used}] = own; CreateDirectoryA((home + "\\scripts\\vice_wraps").c_str(), nullptr); FILE* f = fopen((home + "\\scripts\\vice_wraps\\own_paint.txt").c_str(), "w"); if (!f) return;
    for (auto& [k, v] : m) { fprintf(f, "%016llX %08X", (unsigned long long)k.first, k.second); for (uint32_t h : v) fprintf(f, " %08X", h); fputc('\n', f); } fclose(f);
}

// ---- doing it, a step at a time ----
// tint: a color of the game, by name, for the soft edges when the car's own can't be read
struct Order { enum Kind { WEAR, OFF } kind; Car car; uint64_t mask, color; uint32_t tint; bool quiet = false, other = false, near_ = false; bool seen = false, same = false; uint32_t carrier = 0; ULONGLONG off = 0; std::vector<uint32_t> own; }; std::vector<Order> orders; Order last_wear{}; bool lift_want = false, lifted = false;  // quiet: the menu needn't know; other: on another of the game's designs than now; near_: a car you aren't in. What prepare() found: seen, same: it wears it already, carrier: that is off since then, own: what it had
struct { bool on = false; Order o; int phase = 0; double since = 0; std::vector<uint32_t> list; size_t at = 0; Worn* w = nullptr; int tries = 0; int spare = -2; uint64_t mask = 0, color = 0; ULONGLONG off = 0; } job;  // spare: -2 not looked at yet, -1 not needed
uint64_t wrap_of(uint64_t color) { const uint64_t n = (color - kFirstKey) / 8; return color < kFirstKey || n >= 0x10000000 ? ~0ull : n; }
uint64_t version_of(uint64_t n) { return n == kLift ? lift_key.load() : std::max(file_time(paint_file(n, 0)), file_time(paint_file(n, 1))); }
bool needs_spare(uint64_t n) { return n != ~0ull && (n == kLift || version_of(n) > started()); }
int spare_with(uint64_t n, uint64_t t) { for (int i = 0; i < kSpares; ++i) if (spares[i].used && spares[i].n == n && spares[i].time == t) return i; return -1; }
int spares_left() { int c = 0; for (auto& s : spares) c += s.there() && !s.used; return c; }
int fresh_spare(uint64_t n) {  // -1: none. While you move decals the small ones do, and the last few are kept for wraps you save
    int to = -1; if (n == kLift && spares_left() <= kKeep) return -1;
    for (int i = 0; i < kSpares; ++i) { auto& s = spares[i]; if (!s.there() || s.used || (n == kLift && s.size == kBlob)) continue; if (to < 0 || s.size > spares[to].size) to = i; } return to;
}
bool no_room(uint64_t color) { const uint64_t n = wrap_of(color); return needs_spare(n) && spare_with(n, version_of(n)) < 0 && fresh_spare(n) < 0; }
void send_event(const char* name, const std::string& j); bool only(const std::string& s, const char* these);
constexpr char kNoRoom[] = "Your wrap is saved. Start the game again to see it on the car";
int pictures_ready() {  // 1 yes, 0 not yet, -1 it can't be done
    if (job.spare == -2) {
        job.mask = job.o.mask; job.color = job.o.color; job.spare = -1; const uint64_t n = wrap_of(job.o.color); if (!needs_spare(n)) return 1;
        const uint64_t t = version_of(n); int to = spare_with(n, t); const bool there = to >= 0; if (!there) to = fresh_spare(n);
        if (to < 0) { line("NO SPARE picture"); return -1; } auto& s = spares[to]; job.spare = to; job.color = s.color(to); job.mask = job.color + 4;
        line("SPARE %d for %07llx: %s, %s, %d left", to + 1, (unsigned long long)n, there ? "it has this one" : "new", s.size == kBlob ? "whole" : "half", spares_left() - !there); if (there) return 1;
        s.used = true; s.n = n; s.time = t; filling = 1; if (filler.joinable()) filler.join();
        filler = std::thread([n, to] { const ULONGLONG t0 = GetTickCount64(); const auto& q = spares[to]; const uint64_t key = kFirstKey + n * 8; const bool ok = fill(paint_file(n, 0), key, q.at[0], q.size) && fill(paint_file(n, 1), key + 4, q.at[1], q.size); line("FILLED %d: %d in %llu ms", to + 1, ok, GetTickCount64() - t0); if (n == kLift && ok) { DeleteFileA(paint_file(n, 0).c_str()); DeleteFileA(paint_file(n, 1).c_str()); } filling = ok ? 2 : 3; });
    }
    if (job.spare < 0 || !filling || filling == 2) return 1; if (filling == 1) return 0; spares[job.spare].time = 0; return -1;
}
void tell(const char* state, const char* text) {
    if (job.on && job.o.near_ && strcmp(state, "busy")) { char b[160]; snprintf(b, sizeof b, "{\"car\":\"%016llX %016llX\",\"model\":\"%016llX\",\"ok\":%s}", (unsigned long long)job.o.car.h[0], (unsigned long long)job.o.car.h[1], (unsigned long long)job.o.car.model, strcmp(state, "done") ? "false" : "true"); send_event("vicewraps:near", b); return; } if (job.on && job.o.near_) return;
    if (job.o.quiet && strcmp(state, "fail")) return; static constexpr char name[] = "vicewraps:paint"; const std::string j = std::string("{\"state\":\"") + state + "\",\"text\":\"" + text + "\"}";
    static std::string last; if (j == last && !strcmp(state, "busy")) return; last = j; host->emit_event(host->ctx, {name, sizeof name - 1}, {j.data(), j.size()}, VISE_EVENT_EMIT_EXCLUDE_SELF);
}
void next(int p) { job.phase = p; job.since = 0; if (p == 2) job.off = GetTickCount64(); } void end(const char* state, const char* text) { line("%s %s%s", state, text, job.o.near_ ? " (a car nearby)" : ""); tell(state, text); job.on = false; }
std::vector<uint32_t> own_of(const Car& car, const std::vector<uint64_t>& v) {  // the designs it had before one of ours
    std::vector<uint32_t> o; for (uint32_t slot : {kLivery, kLayer}) for (auto& p : parts) if (p.slot == slot) for (uint64_t r : v) if (r == p.rec) { o.push_back(p.hash); line("ITS OWN %08X slot %08X", p.hash, p.slot); }
    for (uint32_t h : o) if (auto i = own_book().find({car.model, h}); i != own_book().end()) { line("LEFT FROM LAST TIME %08X", h); return i->second; } return o;
}
// Pictures only change on a design that was off the car for a moment. So that several cars don't wait one after the other, it comes off
// all of them as soon as they are asked for.
void prepare(Order& o) {
    if (o.seen) return; o.seen = true; if (o.kind != Order::WEAR || o.other) return; for (auto& w : worn) if (w.car == o.car) return; const auto c = carriers.find(o.car.model); const Part* L = c == carriers.end() ? nullptr : part(c->second); std::vector<uint64_t> v; if (!L || !on_car(o.car, &v)) return;
    const uint64_t n = wrap_of(o.color); bool on = false; for (uint64_t r : v) on = on || r == L->rec; if (on && still_ours(L->name)) for (auto& w : worn) if (w.car.model == o.car.model && w.carrier == L->hash && w.from == o.color && w.version == version_of(n)) o.same = true;
    o.own = own_of(o.car, v); o.carrier = L->hash; if (on && !o.same) fit(o.car, *L, false); o.off = GetTickCount64();
}
void add_order(Order o) {  // the car you are in comes before those around it
    for (auto& q : orders) if (q.car == o.car && q.seen && q.carrier) { o.seen = true; o.same = q.same && q.color == o.color; o.carrier = q.carrier; o.off = q.off; o.own = q.own; }  // ours is off it already: what it had is known from before
    std::erase_if(orders, [&](const Order& q) { return q.car == o.car; }); auto at = orders.end(); if (!o.near_) at = std::find_if(orders.begin(), orders.end(), [](const Order& q) { return q.near_; }); orders.insert(at, std::move(o));
}
void step(double dt) {
    const Car& car = job.o.car; job.since += dt; const Part* L = job.at < job.list.size() ? part(job.list[job.at]) : nullptr;
    switch (job.phase) {
        case 0: {  // what is on it now?
            job.w = nullptr; for (auto& w : worn) if (w.car == car) job.w = &w;
            if (job.o.kind == Order::OFF) { if (!job.w) { end("done", "Your own paint is on"); return; } job.list = {job.w->carrier}; job.at = 0; L = part(job.w->carrier); if (L) fit(car, *L, false); next(10); return; }
            if (!looked) { tell("busy", "Getting ready. This takes about 15 seconds, once"); if (!reading) read_now(); return; }
            if (no_room(job.o.color)) { line("NO SPARE picture: it stays as it is"); if (wrap_of(job.o.color) == kLift) { job.on = false; send_event("vicewraps:lifted", "{\"ok\":false,\"stop\":true}"); } else end("fail", kNoRoom); return; }  // better the last one than two in one
            if (job.w && job.o.other) {  // it doesn't look right on this one: the next
                const uint32_t h = job.w->carrier; L = part(h); if (L) { fit(car, *L, false); bool elsewhere = false; for (auto& w : worn) elsewhere = elsewhere || (&w != job.w && w.carrier == h); if (!elsewhere) give_back(L->name); }
                line("NOT %08X", h); not_these[car.model].push_back(h); carriers.erase(car.model); job.list = choices(car.model); if (job.list.empty()) { not_these.erase(car.model); job.list = choices(car.model); } write_carriers(); job.at = 0; job.tries = 0; tell("busy", "Trying another way"); next(1); return; }
            if (job.w) { job.list = {job.w->carrier}; job.at = 0; L = part(job.w->carrier); fit(car, *L, false); tell("busy", "Changing the paint"); next(2); return; }
            std::vector<uint64_t> v; if (!on_car(car, &v)) { end("fail", "This car's parts can't be read"); return; }
            if (const Part* c = job.o.same ? part(job.o.carrier) : nullptr; c && has(car, *c) && still_ours(c->name)) { Worn w{car, c->hash, 0, 0, job.o.own}; for (auto& q : worn) if (q.car.model == car.model && q.carrier == c->hash) { w.mask = q.mask; w.color = q.color; w.from = q.from; w.version = q.version; } worn.push_back(w); end("done", "It has it already"); return; }
            Worn w{car, 0, 0, 0, job.o.carrier ? job.o.own : own_of(car, v)};
            job.list = choices(car.model); if (auto c = carriers.find(car.model); c != carriers.end()) job.list.insert(job.list.begin(), c->second); job.at = 0;
            // not the one it already wears, if there is another
            std::stable_partition(job.list.begin(), job.list.end(), [&](uint32_t h) { return std::find(w.own.begin(), w.own.end(), h) == w.own.end(); });
            if (job.list.empty() && job.tries++ == 0) { looked = false; return; }  // its designs may have come in since: look once more
            job.tries = 0; if (job.list.empty()) { end("fail", "No paint of the game fits this car yet"); return; } worn.push_back(w); job.w = &worn.back(); tell("busy", "Painting"); next(1); return; }
        case 1: {  // is this one fitted to another car already? then it has to come off there as well
            if (!L) { for (uint32_t h : job.w->own) if (const Part* p = part(h)) fit(car, *p, true); worn.erase(worn.begin() + (job.w - worn.data())); not_these.erase(car.model); write_carriers(); end("fail", "This car doesn't take the paint yet"); return; } const bool was = has(car, *L); fit(car, *L, false); next(2); if (!was && !job.o.same && job.o.off && job.o.carrier == L->hash) job.off = job.o.off; return; }
        case 2: {
            if (job.since < .05 || GetTickCount64() - job.off < 1500) return; if (!L) { end("fail", "The game's paint is gone"); return; } if (const int r = pictures_ready(); !r) return; else if (r < 0) { for (uint32_t h : job.w->own) if (const Part* p = part(h)) fit(car, *p, true); worn.erase(worn.begin() + (job.w - worn.data())); end("fail", kNoRoom); return; } uint32_t tint[2] = {}; if (!paint_of(car, tint)) tint[0] = job.o.tint; line("EDGES %08X %08X%s", tint[0], tint[1], tint[1] ? "" : " (not read)"); const int n = wear(L->name, job.mask, job.color, tint); line("PICTURES %016llX %016llX into %08X (record %08X): %d", (unsigned long long)job.mask, (unsigned long long)job.color, L->hash, L->name, n);
            if (!n) { if (job.tries++ == 0) { looked = false; read_now(); next(4); return; } not_these[car.model].push_back(L->hash); ++job.at; job.tries = 0; next(1); return; }
            line("ON %08X called %d", L->hash, fit(car, *L, true)); next(3); return; }
        case 3: {
            if (job.since < .5) return; const bool on = has(car, *L); if (!on && job.since < 4) return;
            if (!on) { line("%08X didn't go on", L->hash); give_back(L->name); not_these[car.model].push_back(L->hash); ++job.at; next(1); return; }
            if (job.since < 1.2) return; if (!still_ours(L->name)) {  // the game loaded that design once more, and shows its own pictures
                line("%08X came in anew", L->hash); changed.erase(L->name); not_these[car.model].push_back(L->hash); if (job.list.size() < 2) { job.list = choices(car.model); job.at = 0; } else ++job.at; fit(car, *L, false); job.tries = 0; next(1); return; }
            write_own(car.model, L->hash, job.w->own); const bool news = !carriers.count(car.model) || carriers[car.model] != L->hash; carriers[car.model] = L->hash; job.w->carrier = L->hash; job.w->mask = job.mask; job.w->color = job.color; job.w->from = job.o.color; job.w->version = version_of(wrap_of(job.o.color)); if (news) write_carriers(); end("done", "It's on"); return; }
        case 4: if (reading) { tell("busy", "Looking for the paint again"); return; } next(2); job.off = 0; return;
        case 10: {  // OFF: the game's own pictures back, then the car's own paint
            if (job.since < 1.5) return; if (L) { bool elsewhere = false; for (auto& w : worn) elsewhere = elsewhere || (&w != job.w && w.carrier == L->hash); if (!elsewhere) give_back(L->name); } job.at = 0; job.tries = 0; next(11); return; }
        default: {
            const auto& own = job.w->own; const size_t i = job.phase - 11; if (i >= own.size()) { worn.erase(worn.begin() + (job.w - worn.data())); end("done", "Your own paint is back"); return; }
            const Part* p = part(own[i]); if (!p || has(car, *p) || job.tries > 4) { line("BACK %08X %s", own[i], p && has(car, *p) ? "yes" : "no"); job.tries = 0; next(job.phase + 1); return; } if (job.tries && job.since < .75) return; if (job.tries++ % 2 == 0) fit(car, *p, true); job.since = 0; }
    }
}
bool native_code(uint64_t at) {  // Tequila's native version is the same program with two sections more: the places this uses have to be what they are in the original
    static const struct { uint32_t rva; uint8_t b[12]; } K[] = {{0x00D35050u, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x76, 0x22, 0x70, 0xFF, 0x48, 0x85}}, {0x04EC8C40u, {0x89, 0xC8, 0x25, 0, 0, 0x3E, 0, 0x3D, 0, 0, 4, 0}}, {0x0037D880u, {0x48, 0x83, 0xE1, 0xF0, 0x48, 0x8B, 0x41, 0x28, 0x48, 0x85, 0xC0, 0x74}}, {0x012941F0u, {0x48, 0x8B, 0x81, 0x88, 0, 0, 0, 0x48, 0x8D, 0x91, 0x80, 0}}};
    for (auto& k : K) if (uint8_t c[12]; !copy_in(at + k.rva, c, 12) || memcmp(c, k.b, 12)) return false; return true;
}
bool ready_ = false;
bool begin() {
    if (ready_) return true; vise_target_image_info_v1 t; memset(&t, 0, sizeof t); t.size = sizeof t;
    if (host->target_image(host->ctx, &t) != VISE_OK || !t.base_address) { tell("fail", "VISE hasn't found the game"); return false; } const bool native = t.coff_timestamp == kStamp && t.image_size == kNativeSize;
    if ((t.coff_timestamp != kStamp || t.image_size != kImageSize) && !(native && native_code(t.base_address))) { tell("fail", "Car paint needs game build 1.0.2.1, classic or Tequila native"); return false; }
    base = t.base_address; char full[1024]; HMODULE me = nullptr; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char*)&host, &me); std::string p(full, GetModuleFileNameA(me, full, sizeof full)); for (int i = 0; i < 2; ++i) { const size_t k = p.find_last_of('\\'); if (k != std::string::npos) p.resize(k); }
    home = p; started(); read_carriers(); if (!out) out = fopen((p + "\\Vice Wraps car paint.txt").c_str(), "w"); line("GAME %s 1.0.2.1", native ? "Tequila native" : "classic"); return ready_ = true;
}
// ---- moving decals in the game ----
// The menu asks for a wrap's decals ("edit <id>") and sends back what changed ("paint <id> <stamp>;M <i> <side> <x> <y> <w> <h> <turn> <solid> <twin>;A <decal> ...;R <i>").
// "edit decals" lists My Decals, "edit new <model>" and "paint new <model>;..." are for a new wrap.
// Vice Wraps.exe paints it without a window, in a process of its own; the new list of wraps then brings it onto the car.
void send_event(const char* name, const std::string& j) { host->emit_event(host->ctx, {name, strlen(name)}, {j.data(), j.size()}, VISE_EVENT_EMIT_EXCLUDE_SELF); }
std::string quoted(const std::string& t) { std::string o; for (char c : t) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char)c >= 32) o += c; } return o; }
std::string whole_file(const std::string& f, size_t most = 4000000) { std::string s; FILE* q = fopen(f.c_str(), "rb"); if (!q) return s; static thread_local char b[65536]; for (size_t n; s.size() < most && (n = fread(b, 1, sizeof b, q));) s.append(b, n); fclose(q); return s; }
HANDLE painter = nullptr; int painter_job = 0;  // 1 paint, 2 list the decals, 3 a car for a new wrap, 4 a wrap without some decals, 5 away with a wrap
void painted(bool ok, const std::string& text) { line("PAINTED %d %s", ok, text.c_str()); send_event("vicewraps:painted", std::string("{\"ok\":") + (ok ? "true" : "false") + ",\"text\":\"" + quoted(text) + "\"}"); }
void send_lines(const std::string& id, const std::string& file) {
    const std::string s = whole_file(home + "\\scripts\\vice_wraps\\" + file); std::vector<std::string> v; for (size_t i = 0; i < s.size();) { size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size(); if (e - i < 30000) v.push_back(s.substr(i, e - i)); i = e + 1; }
    for (size_t i = 0; i < std::max<size_t>(v.size(), 1); ++i) send_event("vicewraps:edit", "{\"i\":" + std::to_string(v.empty() ? 0 : i + 1) + ",\"n\":" + std::to_string(v.size()) + ",\"id\":\"" + id + "\",\"line\":\"" + (v.empty() ? "" : quoted(v[i])) + "\"}");
}
void tint_there(const std::string& model, const char* how); extern std::string tint_car;
// Starting a program can take Windows many seconds (it looks at a new one first): never in the game's own time.
std::thread& starter = *new std::thread; std::atomic<int> starting{0}; HANDLE new_painter = nullptr; DWORD new_error = 0, start_ms = 0; bool drop_it = false; std::string next_how; int next_what = 0;  // starting: 0 no, 1 at it, 2 done
bool busy_painter() { return painter || starting; }
void start_now(const std::string& how, int what) {
    painter_job = what; drop_it = false; starting = 1; if (starter.joinable()) starter.join();  // it is through: "starting" was 0
    starter = std::thread([exe = home + "\\Vice Wraps.exe", at = home, how] {
        std::string c = "\"" + exe + "\" " + how; STARTUPINFOA si; memset(&si, 0, sizeof si); si.cb = sizeof si; PROCESS_INFORMATION pi{}; const ULONGLONG t = GetTickCount64();
        const bool ok = CreateProcessA(exe.c_str(), c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, at.c_str(), &si, &pi); new_error = ok ? 0 : GetLastError(); if (ok) CloseHandle(pi.hThread); new_painter = ok ? pi.hProcess : nullptr; start_ms = (DWORD)(GetTickCount64() - t); starting = 2; });
}
void stop_lift() {  // it only writes a picture nobody uses yet
    if (painter_job != 4) return; if (starting) { drop_it = true; return; } if (painter) { TerminateProcess(painter, 1); WaitForSingleObject(painter, 50); CloseHandle(painter); painter = nullptr; } }
bool run_program(const std::string& how, int what) {
    stop_lift();
    if (starting && painter_job == 4 && next_how.empty()) { next_how = how; next_what = what; return true; } if (busy_painter()) { painted(false, "One moment, it's still busy"); return false; } const std::string exe = home + "\\Vice Wraps.exe"; if (!file_time(exe)) { painted(false, "Vice Wraps.exe isn't in the game folder"); return false; } start_now(how, what); line("RUN %s", how.c_str()); return true;
}
bool only(const std::string& s, const char* these) { return !s.empty() && s.find_first_not_of(these) == std::string::npos; }
void send_edit(const std::string& id) {
    if (id == "decals") { run_program("--decals", 2); return; } if (id.size() == 20 && id.rfind("new ", 0) == 0 && only(id.substr(4), "0123456789ABCDEF")) { run_program("--car 0x" + id.substr(4), 3); return; }
    if (id.size() == 7 && only(id, "0123456789abcdef")) send_lines(id, "edit_" + id + ".txt"); else painted(false, "That wrap can't be opened");
}
std::string pieces;  // a long order comes in pieces: "part ..." and then "paint ..."
void start_painting(std::string s) {
    s += pieces; pieces.clear(); stop_lift();
    if (painter || (starting && painter_job != 4) || !next_how.empty()) { painted(false, "One moment, it's still busy"); return; } if (s.size() > 60000 || !only(s, "0123456789abcdefABCDEFMORnw-+., ;")) { painted(false, "Those places don't make sense"); return; }
    std::replace(s.begin(), s.end(), ';', '\n'); FILE* f = fopen((home + "\\scripts\\vice_wraps\\paint.txt").c_str(), "wb"); if (!f) { painted(false, "scripts\\vice_wraps can't be written to"); return; } fwrite(s.data(), 1, s.size(), f); fclose(f); run_program("--paint", 1);
}
bool write_file(const char* n, const std::string& s) { FILE* f = fopen((home + "\\scripts\\vice_wraps\\" + n).c_str(), "wb"); if (!f) return false; const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size(); return !fclose(f) && ok; }
void again(Order o) { o.quiet = true; o.near_ = o.seen = o.same = false; o.carrier = 0; add_order(o); }
void lift(const std::string& s) {  // "<id> <stamp> <i> <i> ...": the car without those decals. "off": as it was
    if (s == "off") { stop_lift(); lift_want = false; if (lifted && last_wear.color) again(last_wear); lifted = false; return; }
    if (!last_wear.color || s.size() > 3000 || !only(s, "0123456789abcdef- ") || (busy_painter() && painter_job != 4) || starting) { send_event("vicewraps:lifted", "{\"ok\":false}"); return; } stop_lift();
    { bool busy = filling == 1 || (job.on && wrap_of(job.o.color) == kLift); for (auto& o : orders) busy = busy || wrap_of(o.color) == kLift; if (busy) { send_event("vicewraps:lifted", "{\"ok\":false}"); return; } }  // the one before isn't on yet, and its files are still needed
    uint64_t h = 14695981039346656037ull; for (char c : s) h = (h ^ (uint8_t)c) * 1099511628211ull; const uint64_t color = kFirstKey + kLift * 8;
    if (spare_with(kLift, h) >= 0) { line("LIFTED before"); lift_key = h; lift_want = true; Order o = last_wear; o.color = color; o.mask = color + 4; again(o); lifted = true; return; }
    if (looked && fresh_spare(kLift) < 0) { line("NO SPARE picture for moving"); send_event("vicewraps:lifted", "{\"ok\":false,\"stop\":true}"); return; }
    if (write_file("lift.txt", s) && run_program("--lift", 4)) { lift_want = true; lift_next = h; }
}
void look_at_painter() {
    if (starting == 2) {
        starter.join(); starting = 0; painter = new_painter; new_painter = nullptr; if (start_ms > 200) line("STARTED in %lu ms", start_ms);
        if (!painter) { line("START %lu", new_error); if (painter_job == 4) send_event("vicewraps:lifted", "{\"ok\":false}"); else if (painter_job == 6) tint_there(tint_car, "none"); else painted(false, "Vice Wraps.exe couldn't be started"); }
        if (drop_it) stop_lift(); drop_it = false; if (!painter && !next_how.empty()) { const std::string h = next_how; next_how.clear(); line("RUN %s", h.c_str()); start_now(h, next_what); return; }
    }
    DWORD c = 0; if (!painter || WaitForSingleObject(painter, 0) != WAIT_OBJECT_0) return; GetExitCodeProcess(painter, &c); CloseHandle(painter); painter = nullptr; const std::string t = c ? whole_file(home + "\\scripts\\vice_wraps\\paint_problem.txt") : "";
    if (painter_job == 4) { line("LIFTED %lu", c); if (!c && lift_want && last_wear.color) { lift_key = lift_next; Order o = last_wear; o.color = kFirstKey + kLift * 8; o.mask = o.color + 4; again(o); lifted = true; } else send_event("vicewraps:lifted", "{\"ok\":false}"); return; }
    if (painter_job == 6) { if (c) line("TINT %s", t.c_str()); tint_there(tint_car, c ? "none" : "ready"); return; }
    if (painter_job == 5) { painted(!c, !c ? "Deleted" : t.empty() ? "Vice Wraps.exe stopped" : t); return; }
    if (c) painted(false, t.empty() ? "Vice Wraps.exe stopped" : t); else if (painter_job == 1) painted(true, "Painted"); else send_lines(painter_job == 2 ? "decals" : "new", painter_job == 2 ? "decals.txt" : "edit_new.txt");
}
// The tint menu shows the car you are in. Its pictures are made once, by Vice Wraps.exe: "tint <model>".
std::string tint_car;
void tint_there(const std::string& model, const char* how) {  // how: ready, wait or none
    std::string parts, map; if (!strcmp(how, "ready")) { const std::string s = whole_file(home + "\\scripts\\vice_wraps\\tc1_" + model + ".txt"); const size_t a = s.find('\n'); if (a == std::string::npos) how = "none"; else { parts = s.substr(0, a); map = s.substr(a + 1); map.erase(std::remove_if(map.begin(), map.end(), [](char c) { return c < 32; }), map.end()); } }
    send_event("vicewraps:tintcar", "{\"model\":\"" + model + "\",\"how\":\"" + how + "\",\"parts\":\"" + quoted(parts) + "\",\"map\":\"" + quoted(map) + "\"}");
}
void tint_pictures(std::string model) {
    if (model.size() != 16 || !only(model, "0123456789ABCDEF")) return; if (file_time(home + "\\scripts\\vice_wraps\\tc1_" + model + ".txt")) { tint_there(model, "ready"); return; }
    if (GetFileAttributesA((home + "\\Vice Wraps.exe").c_str()) == INVALID_FILE_ATTRIBUTES) { tint_there(model, "none"); return; } if (busy_painter() || !next_how.empty()) { tint_there(model, "wait"); return; } tint_car = model; if (!run_program(("--tint 0x" + model).c_str(), 6)) tint_there(model, "none");
}
// Decal Designer writes the list of wraps again when one was made or changed: car_wraps.luau gets it, a line at a time.
// It is no script of its own: VISE starts scripts again when one they use changes.
bool sheet_there(const std::string& n) { for (const char* k : {"", "_e", "_d"}) if (GetFileAttributesA((home + "\\mods\\stream\\addon\\" + n + k + ".zdr").c_str()) == INVALID_FILE_ATTRIBUTES) return false; return true; }  // asking the game for a model whose file is gone ends it
std::string live_glass(const std::string& l) {  // the line of a wrap, with sheets the game already has in place of new ones
    const size_t a = l.find("glass = \""), m = l.find("model = \"0x"); if (a == std::string::npos || m == std::string::npos) return l; const size_t b = a + 9, e = l.find('|', b), z = l.find('"', b); if (e == std::string::npos || z == std::string::npos || e > z) return l;
    const std::string name = l.substr(b, e - b), base_ = home + "\\mods\\textures\\"; const auto with = [&](const std::string& n) { return l.substr(0, b) + n + l.substr(e); }; if (auto i = glass_on.find(name); i != glass_on.end()) return with(i->second);
    std::vector<bool> has; for (size_t i = e + 1; i < z;) { has.push_back(l[i] >= 'A' && l[i] <= 'Z'); i = l.find(';', i); if (i == std::string::npos || i > z) break; ++i; } size_t one = 0; while (one < has.size() && !has[one]) ++one;
    if (one >= has.size() || file_time(base_ + name + "_" + std::to_string(one) + ".dgtex") <= started()) return l; if (!looked) { glass_waits = true; return l; } const uint64_t n = (uint64_t)std::count(l.begin() + e, l.begin() + z, ';'), car = strtoull(l.c_str() + m + 9, nullptr, 16), id = (car ^ car >> 32) << 32; std::lock_guard<std::mutex> g(pane_lock);
    for (uint64_t s = 0; s < 8; ++s) { if (glass_used.count(id | s) || panes.count(id | s << 16 | n)) continue; bool all = n > 0; for (uint64_t k = 0; k < n; ++k) all = all && panes.count(id | s << 16 | k); if (!all) continue; glass_used.insert(id | s); for (uint64_t k = 0; k < n; ++k) all = all && pane_good(panes[id | s << 16 | k], id | s << 16 | k); if (!all) { line("WINDOWS set %d isn't empty", (int)s); continue; }
        char set[40]; snprintf(set, sizeof set, "vwg_s%08x_%d_", (unsigned)(id >> 32), (int)s); for (uint64_t k = 0; k < n; ++k) all = all && (!has[k] || sheet_there(set + std::to_string(k))); if (!all) { line("WINDOWS set %d: files are gone", (int)s); continue; }
        for (uint64_t k = 0; k < n && all; ++k) { if (!has[k]) continue; const std::string d = whole_file(base_ + name + "_" + std::to_string(k) + ".dgtex"); all = d.size() == kPane + 512 && copy_out(panes[id | s << 16 | k], d.data() + 512, kPane); }
        char to[40]; snprintf(to, sizeof to, "vwg_s%08x_%d", (unsigned)(id >> 32), (int)s); line("WINDOWS %s into %s: %s", name.c_str(), to, all ? "yes" : "no"); if (!all) return l; glass_on[name] = to; return with(to); }
    line("WINDOWS %s: no set left", name.c_str()); return l;
}
void send_list(const char* why) {
    const std::string s = whole_file(home + "\\scripts\\vice_wraps\\wraps.txt"); std::vector<std::string> v; for (size_t i = 0; i < s.size();) { size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size(); const std::string l = s.substr(i, e - i); i = e + 1; if (l.find("{ id = \"") != std::string::npos && l.size() < 1800) v.push_back(l); } glass_waits = false; for (auto& l : v) l = live_glass(l); line("%s: %zu", why, v.size());
    for (size_t i = 0; i < std::max<size_t>(v.size(), 1); ++i) send_event("vicewraps:list", "{\"i\":" + std::to_string(v.empty() ? 0 : i + 1) + ",\"n\":" + std::to_string(v.size()) + ",\"line\":\"" + (v.empty() ? "" : quoted(v[i])) + "\"}");
}
void watch(double dt) {
    static double wait = 0; static uint64_t known = 0, before = 0; look_at_painter(); if ((wait += dt) < .3) return; wait = 0; if (glass_waits && looked) send_list("LIST AGAIN"); const uint64_t t = file_time(home + "\\scripts\\vice_wraps\\wraps.txt"); if (!known) { known = before = t ? t : 1; return; }
    if (!t || t == known) return; if (t != before) { before = t; return; } known = t; send_list("NEW LIST");
}
// ---- the decals you are moving, live on the car ----
// The menu says every moment what is seen from where ("live ..."). A thread of its own draws them (live.hpp), the overlay shows them.
struct Face { bool on = false, can = false, thin = false; float alpha = 1, k = 1, menu[4] = {}, mouse[2] = {-1, -1}, main[3] = {}, second[3] = {}; int over = 0; };
std::mutex live_lock; std::condition_variable live_go; std::thread& live_thread = *new std::thread; live::Scene live_want; Face live_face; bool live_new = false, live_stop = false, live_told = false, live_can = false; ULONGLONG live_at = 0, live_seen = 0, live_sent = 0; live::Shown live_front; uint64_t live_front_no = 0, live_out_no = 0; double live_ms = 0;
void live_work() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); live::Studio st; live::Shown back; live::Scene drawn; std::string failed; char f[MAX_PATH + 1]; const DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", f, MAX_PATH); const std::string cars = std::string(f, n < MAX_PATH ? n : 0) + "\\Vice Wraps\\Cars\\";
    std::unique_lock<std::mutex> g(live_lock);
    while (!live_stop) {
        if (!live_go.wait_for(g, std::chrono::seconds(20), [] { return live_new || live_stop; })) { if (!st.name.empty()) { g.unlock(); st = live::Studio{}; drawn = live::Scene{}; back = live::Shown{}; failed.clear(); g.lock(); } continue; } if (live_stop) break;
        const live::Scene s = live_want; live_new = false; if (!drawn.car.empty() && drawn.car == st.name && live::same(s, drawn)) continue; drawn = s; g.unlock(); LARGE_INTEGER a, b, q; QueryPerformanceFrequency(&q);
        try {
            if (s.car != st.name && s.car != failed) { const std::string b2 = whole_file(cars + s.car + ".vwc", 200000000); const bool ok = st.open(s.car, {b2.begin(), b2.end()}); line("LIVE %s: %s", s.car.c_str(), ok ? "ready" : "its shape isn't there"); if (!ok) failed = s.car; }
            for (auto& i : s.items) if (!st.pictures.count(i.pic)) { const std::string b2 = whole_file(home + "\\scripts\\vice_wraps\\" + i.pic, 20000000); st.pictures[i.pic] = live::Studio::picture({b2.begin(), b2.end()}); if (!st.pictures[i.pic]) line("LIVE no picture %s", i.pic.c_str()); }
            QueryPerformanceCounter(&a); st.draw(s, back, std::clamp((int)std::thread::hardware_concurrency() / 2, 1, 6)); QueryPerformanceCounter(&b);
        } catch (...) { back.any = false; back.out.clear(); QueryPerformanceCounter(&a); b = a; }
        g.lock(); if (s.car == st.name && st.good) { std::swap(live_front, back); ++live_front_no; live_ms = (b.QuadPart - a.QuadPart) * 1000. / q.QuadPart; }
    }
}
bool plain_name(const std::string& s, const char* more) { return !s.empty() && s.size() < 60 && s.find_first_not_of(std::string("abcdefghijklmnopqrstuvwxyz0123456789_") + more) == std::string::npos; }
void live_order(const std::string& s) {
    live::Scene w; Face f; std::vector<std::string> v; for (size_t i = 0; i <= s.size();) { size_t e = s.find('|', i); if (e == std::string::npos) e = s.size(); v.push_back(s.substr(i, e - i)); i = e + 1; }
    if (v.size() < 2) { std::lock_guard<std::mutex> g(live_lock); live_face.on = false; live_at = 0; return; } char car[64] = {}; int can = 0, thin = 0; float* c = f.main; float* d = f.second; float* m = f.menu; float P[4][5];
    if (sscanf(v[0].c_str(), "%60s %f %f %f %f %f %d %d %d %f %f %f %f %f %f %f %f %f %f %f %f", car, &w.light, &w.wide, &w.high, &f.k, &f.alpha, &can, &thin, &f.over, c, c + 1, c + 2, d, d + 1, d + 2, m, m + 1, m + 2, m + 3, &f.mouse[0], &f.mouse[1]) != 21 || !plain_name(car, "")) return;
    if (sscanf(v[1].c_str(), "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f", &w.eye.x, &w.eye.y, &w.eye.z, P[0], P[0] + 1, P[0] + 2, P[0] + 3, P[0] + 4, P[1], P[1] + 1, P[1] + 2, P[1] + 3, P[1] + 4, P[2], P[2] + 1, P[2] + 2, P[2] + 3, P[2] + 4, P[3], P[3] + 1, P[3] + 2, P[3] + 3, P[3] + 4) != 23) return;
    for (int i = 0; i < 4; ++i) { w.at[i] = {P[i][0], P[i][1], P[i][2]}; w.sx[i] = P[i][3]; w.sy[i] = P[i][4]; } w.car = car; w.wide = std::clamp(w.wide, 100.f, 20000.f); w.high = std::clamp(w.high, 100.f, 20000.f); f.on = true; f.can = can; f.thin = thin;
    const auto fine = [](const live::Item& i) { return i.side >= 0 && i.side < 5 && std::fabs(i.x) < 30 && std::fabs(i.y) < 30 && i.w > .005f && i.w < 40 && i.h > .005f && i.h < 40 && std::fabs(i.turn) < 1e4f; };
    for (size_t k = 2; k < v.size(); ++k) { live::Item i; char pic[64] = {}; if (v[k][0] == 'B') { if (sscanf(v[k].c_str() + 1, "%d %f %f %f %f %f %f", &i.side, &i.x, &i.y, &i.w, &i.h, &i.turn, &w.dot) == 7 && fine(i)) { w.chosen = i; w.box = true; } } else if (sscanf(v[k].c_str(), "I %60s %d %f %f %f %f %f %f %d %d", pic, &i.side, &i.x, &i.y, &i.w, &i.h, &i.turn, &i.solid, &i.twin, &i.flags) == 10 && fine(i) && plain_name(pic, ".") && w.items.size() < 40) { i.pic = pic; w.items.push_back(i); } }
    std::lock_guard<std::mutex> g(live_lock); live_want = std::move(w); live_face = f; live_new = true; live_at = GetTickCount64(); if (!live_thread.joinable()) live_thread = std::thread(live_work); live_go.notify_one();
}
void VISE_CALL on_hud(void*, const vise_draw_api_v1* d) {
    static uint32_t canvas[2] = {}; static uint64_t shown_no = 0; static int which = -1; if (!d || d->size < offsetof(vise_draw_api_v1, destroy_canvas) + sizeof d->destroy_canvas || !d->create_canvas) return;
    std::lock_guard<std::mutex> g(live_lock); live_can = true; const ULONGLONG now = GetTickCount64(); live_seen = now; if (!live_face.on || now - live_at > 300 || !live_front_no) return; const Face& f = live_face; const live::Shown& o = live_front;
    if (shown_no != live_front_no) { shown_no = live_front_no; which = -1; if (o.any) { const int i = o.cw == live::BIG_W; if (!canvas[i]) canvas[i] = d->create_canvas(d->ctx, o.cw, o.ch); if (canvas[i] && d->update_canvas(d->ctx, canvas[i], o.px.data(), o.px.size(), 0)) which = i; } }
    const float sx = d->viewport_width / live_want.wide, sy = d->viewport_height / live_want.high; live::View v; const bool see = live_want.box && o.out.size() == 3 * (9 + live::EDGE) && v.from(live_want); struct Dot { float x, y; bool on; }; std::vector<Dot> dots;
    if (see) { const auto& q = live_want.chosen; for (int i = 0; i < 9 + live::EDGE; ++i) { float x, y, z; const bool ok = v.see(live::spot(q.side, o.out[i * 3], o.out[i * 3 + 1], o.out[i * 3 + 2] + .006f), x, y, z) && std::fabs(x) < 30000 && std::fabs(y) < 30000; dots.push_back({x * sx, y * sy, ok}); } }
    // everywhere but on the menu
    const float W = d->viewport_width, H = d->viewport_height, x0 = std::clamp(f.menu[0] * sx, 0.f, W), y0 = std::clamp(f.menu[1] * sy, 0.f, H), x1 = std::clamp((f.menu[0] + f.menu[2]) * sx, 0.f, W), y1 = std::clamp((f.menu[1] + f.menu[3]) * sy, 0.f, H), clip[4][4] = {{0, 0, x0, H}, {x1, 0, W - x1, H}, {x0, 0, x1 - x0, y0}, {x0, y1, x1 - x0, H - y1}};
    for (auto& c : clip) {
        if (c[2] < 1 || c[3] < 1) continue; d->push_clip_rect(d->ctx, c[0], c[1], c[2], c[3]); if (which >= 0) d->draw_canvas(d->ctx, canvas[which], o.x * sx, o.y * sy, o.w * sx, o.h * sy, 1, 1, 1, f.alpha);
        if (see) {
            const auto line2 = [&](const Dot& a, const Dot& b, const float* rgb, float thick, float solid) { if (a.on && b.on) d->draw_line(d->ctx, a.x, a.y, b.x, b.y, rgb[0], rgb[1], rgb[2], solid * f.alpha, thick * f.k * sy); }; static const float black[3] = {}, white[3] = {1, 1, 1};
            for (int pass = 0; pass < 2; ++pass) { const float* rgb = pass ? f.main : black; const float thick = pass ? 2.4f : 5, solid = pass ? (f.can ? 1.f : .5f) : .5f; for (int i = 0; i < live::EDGE; ++i) line2(dots[9 + i], dots[9 + (i + 1) % live::EDGE], rgb, thick, solid); if (f.can && f.over < 100) line2(dots[4], dots[8], rgb, thick, solid); }
            if (f.can) for (int i = 8; i >= 0; --i) { if (!dots[i].on || (f.thin && i >= 4 && i <= 7) || (f.over >= 100 && f.over - 100 != i + 1)) continue; const float r = (f.over % 100 == i + 1 ? 9.5f : 7.5f) * f.k * sy, in = r * .66f; const float* rgb = i == 8 ? f.second : white; d->draw_rect(d->ctx, dots[i].x - r, dots[i].y - r, r * 2, r * 2, f.main[0], f.main[1], f.main[2], f.alpha, r); d->draw_rect(d->ctx, dots[i].x - in, dots[i].y - in, in * 2, in * 2, rgb[0], rgb[1], rgb[2], f.alpha, in); }
        }
        if (f.mouse[0] >= 0) { const float z = std::max(1.f, f.k), x = f.mouse[0] * sx, y = f.mouse[1] * sy; for (int i = 0; i <= (int)(16 * z); ++i) { const float w = std::min(i / z, 11.f) * .8f * z; d->draw_line(d->ctx, x - 1, y + i, x + w + 2, y + i, 0, 0, 0, 1, 1); } for (int i = (int)(2 * z); i <= (int)(14 * z); ++i) { const float w = std::min(i / z, 11.f) * .8f * z; d->draw_line(d->ctx, x + .5f, y + i, x + w - .5f, y + i, 1, 1, 1, 1, 1); } }
        d->pop_clip_rect(d->ctx);
    }
}
void live_tell() {  // to the menu: how far out the box's handles are, and that it is drawn
    std::string z; { std::lock_guard<std::mutex> g(live_lock); const ULONGLONG now = GetTickCount64(); if (!live_can || !live_front_no || now - live_seen > 500 || now - live_at > 500 || live_front.out.size() < 27 || (live_out_no == live_front_no && now - live_sent < 300)) return; live_out_no = live_front_no; live_sent = now; for (int i = 0; i < 27; ++i) { char b[20]; snprintf(b, sizeof b, "%.3f ", live_front.out[i]); z += b; } if (!live_told) { live_told = true; line("LIVE on, %.1f ms", live_ms); } }
    send_event("vicewraps:live", "{\"z\":\"" + z + "\"}");
}
#include "crackle.hpp"
void VISE_CALL on_tick(void*, double dt) {
    if (ready_) { watch(dt); live_tell(); crackle.tick(); } if (scan.on) { scan_step(); return; } if (!ready_) return;
    if (!job.on && !orders.empty()) { static double hold = 0; if ((hold -= dt) > 0) return; if (!scan.done && !scan_begin()) { hold = 2; if (!std::erase_if(orders, [](const Order& q) { return !q.near_; })) return; tell("fail", "The game's parts aren't loaded yet. Drive a little and try again"); return; } if (scan.on) return; for (auto& o : orders) prepare(o); job.on = true; job.o = orders.front(); orders.erase(orders.begin()); job.tries = 0; job.w = nullptr; job.spare = -2; filling = 0; job.list.clear(); job.at = 0; next(0); }
    if (job.on) step(dt);
    static double thin = 0; static int looks = 0;  // looked before the game had everything? Once more then
    if (looked && !reading && !job.on && orders.empty() && looks < 3) { if ((thin += dt) > 8) { thin = 0; int have = 0; for (auto& q : spares) have += q.there(); if (have || !file_time(home + "\\mods\\textures\\vice_spare_1_c.dgtex")) looks = 3; else { ++looks; looked = false; read_now(); } } } else thin = 0;
}
void request(vise_str_view_t p);
void VISE_CALL on_request(void*, vise_str_view_t, vise_str_view_t p) { const ULONGLONG t = GetTickCount64(); request(p); if (const ULONGLONG ms = GetTickCount64() - t; ms > 40) line("SLOW %.12s: %llu ms", p.data ? p.data : "", ms); }
void request(vise_str_view_t p) {
    std::string s(p.data ? p.data : "", p.data ? p.len : 0); s.erase(std::remove(s.begin(), s.end(), '"'), s.end()); unsigned long long a = 0, b = 0, m = 0, x = 0, y = 0; if (!begin()) return;
    if (s.rfind("live ", 0) == 0) { live_order(s.substr(5)); return; } if (s.rfind("crack ", 0) == 0) { crackle.order_(s.substr(6)); return; } if (s.rfind("tint ", 0) == 0) { tint_pictures(s.substr(5)); return; } if (s == "watch") { send_list("LIST"); return; } if (s.rfind("lift ", 0) == 0) { lift(s.substr(5)); return; } if (s.rfind("drop ", 0) == 0) { const std::string id = s.substr(5); if (id.size() == 7 && only(id, "0123456789abcdef") && write_file("drop.txt", id)) run_program("--drop", 5); else painted(false, "That wrap can't be deleted"); return; }
    if (s.rfind("edit ", 0) == 0) { send_edit(s.substr(5)); return; } if (s.rfind("part ", 0) == 0) { if (pieces.size() < 60000) pieces += s.substr(5); return; } if (s.rfind("paint ", 0) == 0) { start_painting(s.substr(6)); return; }
    if (s == "ready") { if (!scan.done && !scan.on) scan_begin(); if (!looked && !reading) read_now(); return; }
    const bool other = s.rfind("next ", 0) == 0; if (other) s.replace(0, 4, "wear");
    if (sscanf(s.c_str(), "wear %llx %llx %llx %llx %llx", &a, &b, &m, &x, &y) == 5) { Order o{Order::WEAR, {{a, b}, m}, x, y, 0}; { const std::string t = s.substr(s.find_last_of(' ') + 1); if (t.size() == 8 && t.find_first_not_of("0123456789ABCDEF") == std::string::npos) o.tint = (uint32_t)std::stoul(t, nullptr, 16); } last_wear = o; lift_want = lifted = false; o.other = other; add_order(o); }
    else if (sscanf(s.c_str(), "off %llx %llx %llx", &a, &b, &m) == 3) { const Order o{Order::OFF, {{a, b}, m}, 0, 0, 0}; last_wear = o; lift_want = lifted = false; add_order(o); }
    // near: a car around you. here: you got in one that has its wrap already
    else if (char how[8] = {}; sscanf(s.c_str(), "%7[a-z] %llx %llx %llx %llx %llx", how, &a, &b, &m, &x, &y) == 6 && (!strcmp(how, "near") || !strcmp(how, "here"))) { Order o{Order::WEAR, {{a, b}, m}, x, y, 0}; const std::string t = s.substr(s.find_last_of(' ') + 1); if (t.size() == 8 && only(t, "0123456789ABCDEF")) o.tint = (uint32_t)std::stoul(t, nullptr, 16); if (how[0] == 'n') { if (orders.size() < 40) { o.near_ = true; add_order(o); } } else if (!(last_wear.car == o.car) || last_wear.color != o.color) { last_wear = o; lift_want = lifted = false; } }
}
// Before the game has seen any file: films of wraps that were painted over or deleted while it ran the last time.
void sweep() {
    char full[1024]; HMODULE me = nullptr; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char*)&host, &me); std::string p(full, GetModuleFileNameA(me, full, sizeof full)); for (int i = 0; i < 2; ++i) { const size_t k = p.find_last_of('\\'); if (k == std::string::npos) return; p.resize(k); }
    const std::string list = p + "\\scripts\\vice_wraps\\wraps.txt", s = whole_file(list); const uint64_t t = file_time(list); if (s.find("return {") == std::string::npos || s.find("\n}") == std::string::npos || !t) return;
    for (const char* d : {"\\mods\\stream\\addon\\", "\\mods\\textures\\"}) { WIN32_FIND_DATAA f; HANDLE h = FindFirstFileA((p + d + "vwg_*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue;
        do { const std::string n = f.cFileName; if (n.size() < 18 || n[11] != '_' || n[12] != 'b' || !only(n.substr(4, 7), "0123456789abcdef") || !only(n.substr(13, 4), "0123456789abcdef")) continue; if (((uint64_t)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime) > t) continue; if (s.find("\"" + n.substr(0, 17) + "|") == std::string::npos) DeleteFileA((p + d + n).c_str()); } while (FindNextFileA(h, &f)); FindClose(h); }
}
}  // namespace
VISE_PLUGIN_ENTRY(const vise_host_api_v1* h, vise_plugin_info_v1* info) {
    if (!h || !info || h->abi_major != VISE_ABI_MAJOR || h->abi_minor < 6 || h->size < offsetof(vise_host_api_v1, target_image) + sizeof h->target_image) return VISE_ERR_ABI_MISMATCH;
    if (const auto st = vise::fill_info(info, "vice-wraps", "0.24.0", "arcanne"); st != VISE_OK) return st; info->abi_minor = 6; host = h; sweep();
    static constexpr char name[] = "vicewraps:order"; vise_handle_t t{}, e{}; if (const auto st = h->register_tick(h->ctx, &on_tick, nullptr, &t); st != VISE_OK) return st; if (const auto st = h->subscribe_event(h->ctx, {name, sizeof name - 1}, &on_request, nullptr, &e); st != VISE_OK) return st;
    vise_handle_t u{}; if (h->size >= offsetof(vise_host_api_v1, register_hud) + sizeof h->register_hud && h->register_hud) h->register_hud(h->ctx, &on_hud, nullptr, &u); return VISE_OK;  // without it the menu draws the box by itself
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) { stop = true; { std::lock_guard<std::mutex> g(live_lock); live_stop = true; } live_go.notify_all(); if (live_thread.joinable()) live_thread.join(); if (starter.joinable()) starter.join(); if (reader.joinable()) reader.join(); if (filler.joinable()) filler.join(); if (crackle.work.joinable()) crackle.work.join(); if (out) fclose(out); out = nullptr; }
