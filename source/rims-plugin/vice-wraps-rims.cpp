// Chrome rims in the tint menu of Vice Wraps (GTA VI build 1.0.2.1, VISE, offline story mode).
// What the shop calls a finish is a bundle: a part that only lists other parts, and those are what a car wears. Three of them give each
// of the up to three rims its material, three its paint. This finds the ones that are chrome and fits them with the game's own call. For
// the length of that one call a part may be fitted although no shop sells it (the byte at +0x19 of its record), as in window-tints.cpp.
// "Chrome Wheels" is made here: three finishes few cars use get the chrome of the game's own factory wheels, in memory.
// Nothing in the game's files or code changes. The menu is scripts/window_tints.luau.
// It also gives a car its own paint back after a fresh start: the game saves the design that a wrap borrowed as if it were the car's own,
// and shows that design's own pictures until the wrap is on again. What the car had is in scripts/vice_wraps/own_paint.txt.
// The layout of the part list comes from ViceHook, VISE and Kerosene research (MIT).
#include <vise.hpp>
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <unordered_map>
#include <string>
#include <utility>
#include <vector>

namespace {
constexpr uint32_t kStamp = 0x6AF783D4u, kImageSize = 0x0B06D000u, kNativeSize = 0x0B073000u, kPerTick = 900;
constexpr uint64_t kCatalogRva = 0x0AB83EB8u, kHeapRva = 0x0AB83EC0u, kAdd = 0xF8D9720AB9633C40ull, kRemove = 0xBAF45734DD937C4Eull;
// The slots of a rim's material, its paint and its second paint, for rims 1 to 3.
constexpr uint32_t kMaterial[] = {0xB4E0AA5Fu, 0x815F9AADu, 0xDB0D6047u}, kColor[] = {0x8AC08784u, 0x5DEA4CACu, 0x838441F1u, 0x4FDCEC19u, 0xDD63A61Fu, 0x37F76518u};
constexpr uint32_t kChrome = 0x42725904u, kCoat = 0xBBE2B9FDu, kSatin = 0x8D7ED7F6u;  // the color "chrome"; what every material setting ends with; the satin material
constexpr uint32_t kFactoryChrome = 0x9DDFF290u;  // "Factory Wheel Layout 21": wheels that come in chrome
constexpr uint32_t kLip = 0xC9F7FD03u;            // the bundle "Color fill with chrome lip"
// Finishes few cars come with: the first choice for the chrome that is made here.
struct Named { uint32_t hash; const char* name; };
#include "rare.inc"
struct Part { uint32_t hash, slot; uint64_t rec; std::string name; };
const vise_host_api_v1* host = nullptr; std::vector<Part> found; struct Finish { std::string name, about; std::vector<std::pair<uint32_t, uint32_t>> parts; std::vector<uint32_t> off; };  // slot and part; slots that have to be empty
std::vector<Finish> list;
struct Scan { bool on = false, done = false; uint64_t heap = 0, offs = 0; uint32_t count = 0, at = 0; } scan; std::string waiting; bool wrote = false; int wrote_after = 0; std::unordered_map<uint32_t, uint64_t> all_parts; std::vector<std::string> todo;

bool copy_in(uint64_t p, void* o, size_t n) { if (p < 0x10000 || p + n < p || (p >> 47)) return false; SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), (const void*)p, o, n, &got) && got == n; }
bool put_byte(uint64_t p, uint8_t v) { SIZE_T n = 0; return WriteProcessMemory(GetCurrentProcess(), (void*)p, &v, 1, &n) && n == 1; }
template <class T> bool rd(uint64_t p, T* o) { return copy_in(p, o, sizeof(T)); }
void log(const std::string& s) { const std::string t = "vice-wraps-rims: " + s; host->log(host->ctx, VISE_LOG_INFO, {t.data(), t.size()}); }
void reply(const std::string& s) { static constexpr char n[] = "vwrims:reply"; host->emit_event(host->ctx, {n, sizeof n - 1}, {s.data(), s.size()}, VISE_EVENT_EMIT_EXCLUDE_SELF); }
char why[96] = "Rims need game build 1.0.2.1";
uint64_t game_base() {  // the classic game, or Tequila's native one: the same code in a slightly bigger image, looked at before it is trusted
    vise_target_image_info_v1 t; memset(&t, 0, sizeof t); t.size = sizeof t; if (host->target_image(host->ctx, &t) != VISE_OK || !t.base_address) { snprintf(why, sizeof why, "VISE hasn't found the game yet. Try again"); return 0; }
    static constexpr uint8_t code[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x76, 0x22, 0x70, 0xFF, 0x48, 0x85}; uint8_t c[sizeof code];
    if (t.coff_timestamp == kStamp && (t.image_size == kImageSize || (t.image_size == kNativeSize && copy_in(t.base_address + 0x00D35050u, c, sizeof c) && !memcmp(c, code, sizeof c)))) return t.base_address;
    snprintf(why, sizeof why, "Rims need game build 1.0.2.1 (this is %08X, %08X)", t.coff_timestamp, (unsigned)t.image_size); return 0;
}
int place(const uint32_t* a, size_t n, uint32_t v) { for (size_t i = 0; i < n; ++i) if (a[i] == v) return (int)i; return -1; }
const char* begin() {
    const uint64_t base = game_base(); if (!base) return why; uint64_t cat = 0; uint32_t cap = 0; Scan n; if (!rd(base + kCatalogRva, &cat) || !rd(base + kHeapRva, &n.heap) || !rd(cat + 0x10, &cap) || !rd(cat + 0x14, &n.count) || !rd(cat + 0x18, &n.offs) || !n.heap || !n.count || n.count > cap || n.count > 262144) return "The game's parts aren't loaded yet"; found.clear(); all_parts.clear(); list.clear(); n.on = true; scan = n; return nullptr;
}
struct Setting { uint64_t at; uint32_t w[12]; };  // w: from the start of it. [4] which surface, [5] its material, [6] color, [7] finish, [8] coat, [10] numbers of the two
std::vector<Setting> settings(uint64_t rec) {
    std::vector<Setting> v; uint32_t n = 0; uint64_t l = 0; if (!rd(rec + 0x2C, &n) || !rd(rec + 0x30, &l)) return v;
    for (uint32_t i = 0; i < std::min<uint32_t>(n & 0xFFFF, 24); ++i) { uint64_t c = 0; Setting s{}; if (!rd(l + i * 8ull, &c) || !rd(c + 0x10, &s.at) || !copy_in(s.at, s.w, sizeof s.w)) break; v.push_back(s); } return v;
}
bool material(const Setting& s) { return s.w[8] == kCoat && s.w[4] && s.w[5]; }
uint64_t record_of(uint32_t hash);
void make_list();
void step() {
    static uint32_t o[kPerTick]; const uint32_t n = std::min(kPerTick, scan.count - scan.at);
    if (copy_in(scan.offs + scan.at * 4ull, o, n * 4ull)) for (uint32_t i = 0; i < n; ++i) {
        uint8_t h[0x24]; uint64_t meta = 0; Part p; if (!o[i] || !copy_in(p.rec = scan.heap + o[i], h, sizeof h) || h[0x19] > 1) continue; memcpy(&meta, h + 0x10, 8); memcpy(&p.hash, h + 0x20, 4); if (p.hash) all_parts.emplace(p.hash, p.rec); if (!p.hash || !rd(meta + 0x0C, &p.slot)) continue;
        if (place(kMaterial, 3, p.slot) >= 0 || place(kColor, 6, p.slot) >= 0) found.push_back(p);
    }
    scan.at += n; if (scan.at < scan.count) return; scan.on = false; scan.done = true; make_list(); log(std::to_string(list.size()) + " chrome finishes for rims, " + std::to_string(found.size()) + " rim parts among " + std::to_string(scan.count)); }
// The parts a car wears. Two of the game's functions are called; both are checked against the game's own code first (as in window-tints.cpp).
bool on_car(uint64_t lo, uint64_t hi, std::vector<uint64_t>* v) {
    constexpr uint64_t body = 0x04ABE000u, lookup = 0x00D35050u, comp = 0x04E68150u; static int ok = 0; static uint64_t base = 0;
    if (!ok) { ok = -1; base = game_base(); uint8_t c[0x60]; bool a = false, b = false; if (base && copy_in(base + body, c, sizeof c)) for (size_t i = 0; i + 11 <= sizeof c; ++i) { const auto to = [&](size_t k) { int32_t r; memcpy(&r, c + k + 1, 4); return body + k + 5 + (int64_t)r; }; if (!a && c[i] == 0x89 && c[i + 1] == 0xD6 && c[i + 2] == 0xE8) a = to(i + 2) == lookup; if (!b && !memcmp(c + i, "\x8B\x88\x9C\0\0\0\xE8", 7)) b = to(i + 6) == comp; } if (a && b) ok = 1; }
    if (ok < 0) return false; alignas(16) const uint64_t h[2] = {lo, hi}; const uint64_t e = ((uint64_t(*)(const void*))(base + lookup))(h); uint32_t id = 0, n = 0; uint64_t list = 0; if (!e || !rd(e + 0x9C, &id) || !id) return false; const uint64_t m = ((uint64_t(*)(uint32_t))(base + comp))(id);
    if (!m || !rd(m + 0x304, &n) || !rd(m + 0x308, &list) || n > 1024) return false; v->resize(n); return !n || copy_in(list, v->data(), n * 8ull);
}
struct Worn { uint32_t hash = 0, slot = 0; };
Worn read(uint64_t rec) { Worn w; uint64_t meta = 0; if (!rd(rec + 0x20, &w.hash) || !rd(rec + 0x10, &meta) || !rd(meta + 0x0C, &w.slot)) return {}; return w; }
uint64_t record_of(uint32_t hash) { uint32_t v = 0; const auto i = all_parts.find(hash); return i != all_parts.end() && rd(i->second + 0x20, &v) && v == hash ? i->second : 0; }
bool call(uint64_t f, uint64_t lo, uint64_t hi, uint32_t part) {
    const uint64_t rec = record_of(part); if (!rec) return false; uint8_t was = 9; rd(rec + 0x19, &was); const bool opened = was == 0 && put_byte(rec + 0x19, 1); vise_native_ctx_v1 c; memset(&c, 0, sizeof c); c.size = sizeof c; c.args[0] = lo; c.args[1] = hi; c.args[2] = part; c.arg_count = f == kAdd ? 4 : 3; const bool ok = host->invoke_native(host->ctx, f, &c) == VISE_OK; if (opened) put_byte(rec + 0x19, 0); return ok;
}
std::string folder(int up) { char full[1024]; HMODULE me = nullptr; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char*)&host, &me); std::string p(full, GetModuleFileNameA(me, full, sizeof full)); for (int i = 0; i < up; ++i) { const size_t k = p.find_last_of('\\'); if (k != std::string::npos) p.resize(k); } return p; }
// ---- chrome of our own ----
// Three finishes, one for each rim, get the material of the factory's chrome wheels until the game closes. rims-chrome.txt says which, so
// that a car that was saved with them has chrome again the next time.
std::vector<uint32_t> donors; bool donors_on = false;
bool paint_donors() {
    if (donors_on) return true; std::vector<Setting> from; for (auto& q : settings(record_of(kFactoryChrome))) if (material(q) && q.w[6] == kChrome) from.push_back(q); if (from.empty() || donors.size() != 3) return false; int done = 0;
    for (uint32_t h : donors) { int i = 0; for (auto& q : settings(record_of(h))) if (material(q)) { const Setting& c = from[std::min<size_t>(i++, from.size() - 1)]; SIZE_T n = 0; done += WriteProcessMemory(GetCurrentProcess(), (void*)(q.at + 0x14), c.w + 5, 7 * 4, &n) && n == 28; } }
    donors_on = done >= 3; log("chrome of our own: " + std::to_string(done) + " settings"); return donors_on;
}
void make_list() {
    std::vector<uint32_t> colors(6, 0); for (auto& p : found) if (const int c = place(kColor, 6, p.slot); c >= 0 && !colors[c]) { bool all = false, any = false; for (auto& q : settings(p.rec)) if (q.w[4] > 0xFFFF && q.w[8] != kCoat && q.w[5] > 0xFFFF) { all = any ? all && q.w[5] == kChrome : q.w[5] == kChrome; any = true; } if (any && all) colors[c] = p.hash; }
    const auto color = [&](Finish& f) { for (int c = 0; c < 6; ++c) if (colors[c]) f.parts.push_back({kColor[c], colors[c]}); else f.off.push_back(kColor[c]); };
    // our own first
    donors.clear(); if (FILE* f = fopen((folder(1) + "\\rims-chrome.txt").c_str(), "r")) { unsigned a, b, c; if (fscanf(f, "%x %x %x", &a, &b, &c) == 3) donors = {a, b, c}; fclose(f); }
    const auto takes = [&](const Part& p, int m) { int n = 0; bool chrome = false; for (auto& q : settings(p.rec)) if (material(q)) { ++n; chrome = chrome || q.w[6] == kChrome; } return p.slot == kMaterial[m] && n >= 2 && !chrome; };
    bool good = donors.size() == 3; for (int m = 0; good && m < 3; ++m) good = std::any_of(found.begin(), found.end(), [&](const Part& p) { return p.hash == donors[m] && takes(p, m); });
    const bool kept = good; if (!good) { donors.clear(); for (int m = 0; m < 3; ++m) { uint32_t h = 0; const auto often = [](uint32_t q) { for (uint32_t w : {0x80DEA2CEu, 0x24D289D8u, 0x79BD3C46u}) if (w == q) return true; return false; }; for (auto& p : found) if (!often(p.hash) && takes(p, m)) h = p.hash; for (auto& p : found) for (auto& k : kRare) if (k.hash == p.hash && takes(p, m)) h = p.hash; if (h) donors.push_back(h); } }
    if (donors.size() == 3 && record_of(kFactoryChrome)) { Finish f{"Chrome Wheels", "The chrome of the game's factory wheels", {}, {}}; for (int m = 0; m < 3; ++m) f.parts.push_back({kMaterial[m], donors[m]}); color(f); list.push_back(f); if (kept) paint_donors(); }
    // the game's own: the same materials in the slots of rims 1 to 3 belong together
    std::map<std::vector<uint32_t>, Finish> sets; for (auto& p : found) if (const int m = place(kMaterial, 3, p.slot); m >= 0) { std::vector<uint32_t> key; bool chrome = true; for (auto& q : settings(p.rec)) if (material(q)) { key.push_back(q.w[5]); key.push_back(q.w[7]); chrome = chrome && q.w[6] == kChrome; } if (key.empty() || !chrome || std::find(donors.begin(), donors.end(), p.hash) != donors.end()) continue; Finish& f = sets[key]; bool there = false; for (auto& q : f.parts) there = there || q.first == p.slot; if (!there) f.parts.push_back({p.slot, p.hash}); }
    for (auto& [key, f] : sets) { f.name = std::find(key.begin(), key.end(), kSatin) != key.end() ? "Satin Chrome" : "Chrome"; f.about = "A finish of the game, for " + std::to_string(f.parts.size()) + (f.parts.size() == 1 ? " kind of rim" : " kinds of rims"); color(f); list.push_back(f); }
    // a bundle: how many, how many, where the list is
    if (const uint64_t b = record_of(kLip)) for (auto& q : settings(b)) { uint64_t at = 0; memcpy(&at, q.w + 6, 8); const uint32_t n = q.w[4]; std::vector<uint32_t> v(n && n == q.w[5] && n <= 40 ? n : 0); if (v.empty() || !copy_in(at, v.data(), n * 4ull)) continue; Finish f{"Chrome Lip", "A chrome edge around a colored middle", {}, {}}; for (uint32_t h : v) if (const uint64_t r = record_of(h)) f.parts.push_back({read(r).slot, h}); if (!f.parts.empty()) list.push_back(f); break; }
}
void write_down(const std::vector<uint64_t>& worn) {  // what there is and what this car has, in case it doesn't look right
    FILE* f = fopen((folder(1) + "\\rims-data.txt").c_str(), wrote ? "a" : "w"); if (!f) return;
    const auto show = [&](const char* what, uint64_t rec) { const Worn w = read(rec); fprintf(f, "%s %08X slot %08X", what, w.hash, w.slot); for (auto& q : settings(rec)) { fprintf(f, " |"); for (int i = 2; i < 12; ++i) fprintf(f, " %X", q.w[i]); } fputc('\n', f); };
    if (!wrote) { fprintf(f, "Vice Wraps rims 3\nparts %u\n", scan.count); for (auto& p : found) show("part", p.rec); show("factory", record_of(kFactoryChrome)); }
    for (auto& q : list) { fprintf(f, "list %s:", q.name.c_str()); for (auto& [slot, h] : q.parts) fprintf(f, " %08X=%08X", slot, h); fputc('\n', f); } fprintf(f, "car\n"); for (uint64_t r : worn) show("on this car", r); wrote = true; fclose(f);
}
// What a car had before, by its number, and by its model for after a restart.
struct { uint64_t lo = 0, hi = 0, model = 0; size_t which = 0; double at = 0; } check; double now_s = 0;
using State = std::map<uint32_t, uint32_t>;  // slot -> part
std::map<std::pair<uint64_t, uint64_t>, State> before; std::map<uint64_t, State> book_of; bool book_there = false;
bool state_of(uint64_t lo, uint64_t hi, State* s, std::vector<uint64_t>* v = nullptr) { std::vector<uint64_t> l; if (!on_car(lo, hi, &l)) return false; for (uint64_t r : l) if (const Worn w = read(r); w.hash) (*s)[w.slot] = w.hash; if (v) *v = l; return true; }
bool material_kind(const Finish& f) { return !f.parts.empty() && place(kMaterial, 3, f.parts[0].first) >= 0; }
bool wears(const State& s, const Finish& f) { size_t n = 0, m = 0; for (auto& [slot, h] : f.parts) { const auto i = s.find(slot); const bool y = i != s.end() && i->second == h; n += y; m += y && place(kMaterial, 3, slot) >= 0; } return material_kind(f) ? m > 0 : n == f.parts.size(); }
std::set<uint32_t> touched() { std::set<uint32_t> t; for (auto& f : list) { for (auto& q : f.parts) t.insert(q.first); t.insert(f.off.begin(), f.off.end()); } return t; }
void read_state_book() { if (book_there) return; book_there = true; if (FILE* f = fopen((folder(1) + "\\rims-own.txt").c_str(), "r")) { char l[2000]; while (fgets(l, sizeof l, f)) { unsigned long long m; int n = 0; unsigned a, b; if (sscanf(l, "%llx%n", &m, &n) != 1) continue; State s; for (const char* q = l + n; sscanf(q, " %x=%x%n", &a, &b, &n) == 2; q += n) s[a] = b; book_of[m] = s; } fclose(f); } }
void write_state_book() { if (FILE* f = fopen((folder(1) + "\\rims-own.txt").c_str(), "w")) { for (auto& [m, s] : book_of) { fprintf(f, "%016llX", (unsigned long long)m); for (auto& [a, b] : s) fprintf(f, " %08X=%08X", a, b); fputc('\n', f); } fclose(f); } }
bool page = false;  // the page is open: then what there is gets written down too
void tell(uint64_t lo, uint64_t hi) {
    State s; std::vector<uint64_t> v; const bool ok = state_of(lo, hi, &s, &v); if (ok && page && (!wrote || wrote_after > 0)) { write_down(v); --wrote_after; } int on = 0; for (size_t i = 0; i < list.size() && !on; ++i) if (wears(s, list[i])) on = (int)i + 1;
    std::string t = std::string("{\"kind\":\"rims\",\"ok\":") + (ok ? "true" : "false") + ",\"on\":" + std::to_string(on) + ",\"list\":["; size_t n = 0; for (auto& f : list) { if (n >= 60) break; t += std::string(n++ ? "," : "") + "{\"name\":\"" + f.name + "\",\"about\":\"" + f.about + "\"}"; } reply(t + "]}");
}
void put(uint64_t lo, uint64_t hi, uint64_t model, size_t which) {  // 0: how the car came
    State now; if (!state_of(lo, hi, &now) || which > list.size()) return; read_state_book(); const std::set<uint32_t> ours = touched(); 
    if (!before.count({lo, hi})) {  // seen for the first time: what it has is its own, unless it was saved with our chrome
        bool worn = false; for (auto& f : list) worn = worn || (material_kind(f) && wears(now, f)); const auto k = book_of.find(model); State own; if (worn && k != book_of.end()) own = k->second; else for (auto& [slot, h] : now) if (ours.count(slot)) own[slot] = h;
        before[{lo, hi}] = own; if (which && !worn) { book_of[model] = own; write_state_book(); }
    }
    const State* own = &before[{lo, hi}];
    const auto set = [&](uint32_t slot, uint32_t h) { const auto i = now.find(slot); const uint32_t is = i == now.end() ? 0 : i->second; if (is == h) return; if (is) call(kRemove, lo, hi, is); if (h && !call(kAdd, lo, hi, h) && is) call(kAdd, lo, hi, is); if (h) now[slot] = h; else now.erase(slot); };
    for (uint32_t slot : ours) { const auto i = own->find(slot); bool next = false; if (which) { for (auto& q : list[which - 1].parts) next = next || q.first == slot; for (uint32_t o : list[which - 1].off) next = next || o == slot; } if (!next) set(slot, i == own->end() ? 0 : i->second); }
    if (which) { const Finish& f = list[which - 1]; if (f.name == "Chrome Wheels") { if (!paint_donors()) { reply("{\"kind\":\"note\",\"text\":\"The chrome could not be made\"}"); return; } if (FILE* o = fopen((folder(1) + "\\rims-chrome.txt").c_str(), "w")) { fprintf(o, "%08X %08X %08X\n", donors[0], donors[1], donors[2]); fclose(o); } } for (uint32_t o : f.off) set(o, 0); for (auto& [slot, h] : f.parts) set(slot, h); }
    wrote_after = 2; check = {lo, hi, model, which, which ? now_s + .7 : 0};
}
void look_again() {  // did they stay on? What the game refused gets back what the car had there
    if (!check.at || now_s < check.at) return; const auto c = check; check.at = 0; State now; if (!c.which || c.which > list.size() || !state_of(c.lo, c.hi, &now)) return; const Finish& f = list[c.which - 1]; size_t on = 0; for (auto& [slot, h] : f.parts) { const auto i = now.find(slot); on += i != now.end() && i->second == h; }
    log(f.name + ": " + std::to_string(on) + " of " + std::to_string(f.parts.size()) + " parts on"); if (on == f.parts.size()) return; if (!wears(now, f)) { put(c.lo, c.hi, c.model, 0); reply("{\"kind\":\"note\",\"text\":\"" + f.name + " does not go on this car\"}"); return; }
    const State& own = before[{c.lo, c.hi}]; for (auto& [slot, h] : f.parts) if (!now.count(slot)) if (const auto i = own.find(slot); i != own.end()) call(kAdd, c.lo, c.hi, i->second);
}
// ---- a car's own paint after a fresh start ----
using Key = std::pair<uint64_t, uint32_t>; std::map<Key, std::vector<uint32_t>> book; bool book_read = false;  // car model and borrowed design -> what the car had
std::set<uint32_t> live;                      // designs that show a wrap since the game was started: those stay
struct Guid { uint64_t a = 0, b = 0, model = 0; bool operator==(const Guid& o) const { return a == o.a && b == o.b; } }; Guid wearing; bool busy = false; double busy_for = 0; struct Try { Guid car; double next; int n; }; std::vector<Try> tries;
void read_book() {  // "<model> <used> <own>...", written by vice-wraps.asi
    const std::string p = folder(2);
    book_read = true; FILE* f = fopen((p + "\\scripts\\vice_wraps\\own_paint.txt").c_str(), "r"); if (!f) return; book.clear(); char l[600];
    while (fgets(l, sizeof l, f)) { unsigned long long a; unsigned b, c; int n = 0; if (sscanf(l, "%llx %x%n", &a, &b, &n) < 2) continue; auto& v = book[{a, b}]; v.clear(); for (const char* q = l + n; sscanf(q, " %x%n", &c, &n) == 1 && v.size() < 16; q += n) v.push_back(c); } fclose(f);
}
void clean(const Guid& car) {
    if (!book_read) read_book(); if (busy && wearing == car) return; bool known = false; for (auto& [k, v] : book) known = known || k.first == car.model; if (!known) return;
    if (!scan.done) { if (!scan.on) begin(); return; }  // asked again in a moment
    auto t = std::find_if(tries.begin(), tries.end(), [&](const Try& q) { return q.car == car; }); if (t != tries.end() && (now_s < t->next || t->n >= 6)) return;
    std::vector<uint64_t> v; if (!on_car(car.a, car.b, &v)) return; std::set<uint32_t> on; for (uint64_t r : v) if (const Worn w = read(r); w.hash) on.insert(w.hash);
    for (uint32_t h : on) if (const auto i = book.find({car.model, h}); i != book.end() && !live.count(h)) {
        if (t == tries.end()) { if (tries.size() > 60) tries.erase(tries.begin()); tries.push_back({car, 0, 0}); t = tries.end() - 1; } t->next = now_s + 1; ++t->n;
        call(kRemove, car.a, car.b, h); int back = 0; for (uint32_t o : i->second) if (!on.count(o)) back += call(kAdd, car.a, car.b, o); char b[120]; snprintf(b, sizeof b, "a wrap's borrowed design %08X is off, %d of its own %zu back", h, back, i->second.size()); log(b); return;
    }
}
void VISE_CALL on_wrap(void*, vise_str_view_t, vise_str_view_t p) {  // what the wraps script asks of vice-wraps.asi
    const std::string s(p.data ? p.data : "", p.data ? std::min<size_t>(p.len, 200) : 0); unsigned long long a = 0, b = 0, m = 0; char how[8] = {}; if (sscanf(s.c_str(), "\"%7[a-z] %llx %llx %llx", how, &a, &b, &m) != 4 || (strcmp(how, "wear") && strcmp(how, "next") && strcmp(how, "off"))) return; wearing = {a, b, m}; busy = true; busy_for = 0;
}
void VISE_CALL on_paint(void*, vise_str_view_t, vise_str_view_t p) {  // and how that went
    const std::string s(p.data ? p.data : "", p.data ? p.len : 0); if (!busy || s.find("\"busy\"") != std::string::npos) { busy_for = 0; return; } todo.push_back(s.find("\"done\"") != std::string::npos ? "worn" : "idle");
}
void VISE_CALL on_near(void*, vise_str_view_t, vise_str_view_t p) {  // a car you aren't in has its wrap on
    const std::string s(p.data ? p.data : "", p.data ? std::min<size_t>(p.len, 200) : 0); unsigned long long a = 0, b = 0, m = 0; if (sscanf(s.c_str(), "{\"car\":\"%llx %llx\",\"model\":\"%llx\"", &a, &b, &m) != 3 || s.find("\"ok\":true") == std::string::npos) return; char t[80]; snprintf(t, sizeof t, "nearby %016llX %016llX %016llX", a, b, m); if (todo.size() < 64) todo.push_back(t);
}
void shows_ours(const Guid& c) { read_book(); std::vector<uint64_t> v; if (on_car(c.a, c.b, &v)) for (uint64_t r : v) if (const Worn w = read(r); w.hash && book.count({c.model, w.hash})) live.insert(w.hash); }
void VISE_CALL on_tick(void*, double dt) {
    now_s += dt; look_again(); if (busy && (busy_for += dt) > 120) busy = false;
    for (const std::string& s : std::exchange(todo, {})) {
        unsigned long long a = 0, b = 0, m = 0;
        if (s == "worn") { shows_ours(wearing); busy = false; } else if (sscanf(s.c_str(), "nearby %llx %llx %llx", &a, &b, &m) == 3) shows_ours({a, b, m});
        else if (s == "idle") busy = false; else if (unsigned w = 0; sscanf(s.c_str(), "put %llx %llx %llx %u", &a, &b, &m, &w) == 4) { if (scan.done && (a || b)) put(a, b, m, w); } else if (sscanf(s.c_str(), "clean %llx %llx %llx", &a, &b, &m) == 3 && (a || b)) clean({a, b, m});
    }
    if (scan.on) { step(); return; } if (waiting.empty() || !scan.done) return; const std::string s = waiting; waiting.clear(); unsigned long long a = 0, b = 0; if (sscanf(s.c_str(), "%llx %llx", &a, &b) == 2 && (a || b)) tell(a, b);
}
void VISE_CALL on_request(void*, vise_str_view_t, vise_str_view_t p) {
    std::string s(p.data ? p.data : "", p.data ? p.len : 0); if (s.size() < 4 || s.size() > 100) return; s = s.substr(1, s.size() - 2); 
    if (s.rfind("look ", 0) == 0 || s.rfind("peek ", 0) == 0) { page = s[0] == 'l'; waiting = s.substr(5); if (!scan.on && !scan.done) if (const char* e = begin()) { waiting.clear(); reply(std::string("{\"kind\":\"problem\",\"text\":\"") + e + "\"}"); } return; }
    if (todo.size() < 64 && (s.rfind("put ", 0) == 0 || s.rfind("clean ", 0) == 0)) todo.push_back(s);
}
}  // namespace
VISE_PLUGIN_ENTRY(const vise_host_api_v1* h, vise_plugin_info_v1* info) {
    if (!h || !info || h->abi_major != VISE_ABI_MAJOR || h->abi_minor < 3 || h->size < offsetof(vise_host_api_v1, emit_event) + sizeof h->emit_event) return VISE_ERR_ABI_MISMATCH; if (const auto st = vise::fill_info(info, "vice-wraps-rims", "0.24.0", "arcanne"); st != VISE_OK) return st; info->abi_minor = 3; host = h;
    static constexpr char n[] = "vwrims:order"; vise_handle_t t{}, e{}; if (const auto st = h->register_tick(h->ctx, &on_tick, nullptr, &t); st != VISE_OK) return st; if (const auto st = h->subscribe_event(h->ctx, {n, sizeof n - 1}, &on_request, nullptr, &e); st != VISE_OK) return st;
    static constexpr char o[] = "vicewraps:order", q[] = "vicewraps:paint"; vise_handle_t x{}, y{}; h->subscribe_event(h->ctx, {o, sizeof o - 1}, &on_wrap, nullptr, &x); h->subscribe_event(h->ctx, {q, sizeof q - 1}, &on_paint, nullptr, &y); static constexpr char z[] = "vicewraps:near"; vise_handle_t w{}; h->subscribe_event(h->ctx, {z, sizeof z - 1}, &on_near, nullptr, &w); return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {}
