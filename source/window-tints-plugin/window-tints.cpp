// Window Tints helper for VISE (GTA VI 1.0.2.1, offline story mode).
//
// The game's own "add part" call ignores parts that normally only come as a piece of a bundle: the byte at
// +0x19 of the part's record is 0 for those. Windshield, side window and light tints are such pieces.
// For the length of ONE call this plugin sets that byte on the tint and light tint parts, then puts every
// byte back. It patches no game code. mouse_guard.hpp keeps mouse clicks out of the game while the menu is open.
// All menu code is in window_tints.luau.
//
// The method and the record layout come from ViceHook (vehicle-parts.md), VISE and Kerosene research.
#include <vise.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include "mouse_guard.hpp"

namespace {

constexpr uint32_t kStamp = 0x6AF783D4u;  // build 1.0.2.1
constexpr uint32_t kImageSize = 0x0B06D000u;
constexpr uint64_t kCatalogRva = 0x0AB83EB8u, kHeapRva = 0x0AB83EC0u;
constexpr uint64_t kAdd = 0xF8D9720AB9633C40ull, kRemove = 0xBAF45734DD937C4Eull;
constexpr uint32_t kMaxRecords = 262144u;

// The only slots this plugin will touch.
constexpr uint32_t kSlots[] = {
    0x8FA5BFC6u,  // full tints
    0x1466F110u,  // windshield
    0x40C38113u,  // rear windshield
    0x75139CD6u,  // front windows
    0x312AAB15u,  // rear windows
    0x8148C386u,  // tint layout
    0xA008B82Cu, 0x8ECA95B0u, 0xA6C3459Du,  // tint 1, 2, 3
    0x1EAD7C99u,  // headlight tint
    0x95786AEBu,  // tail light tint
};

struct Part { uint32_t hash, slot; uint8_t* rec; };

const vise_host_api_v1* g_host = nullptr;
std::vector<Part> g_parts;

bool in_slots(uint32_t s) {
    for (uint32_t k : kSlots) if (k == s) return true;
    return false;
}

// Copies memory without ever faulting. VirtualQuery is not used: it can take milliseconds per call under the
// PC runners, and asking it for every part froze the game in 2.0.0.
bool copy_in(uint64_t p, void* out, size_t n) {
    if (p < 0x10000 || p + n < p || (p >> 47)) return false;
#ifdef _WIN32
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), out, n, &got) && got == n;
#else
    memcpy(out, reinterpret_cast<const void*>(p), n);
    return true;
#endif
}

bool write_byte(uint8_t* p, uint8_t v) {
#ifdef _WIN32
    SIZE_T done = 0;
    return WriteProcessMemory(GetCurrentProcess(), p, &v, 1, &done) && done == 1;
#else
    *p = v;
    return true;
#endif
}

template <class T>
bool rd(uint64_t p, T* out) { return copy_in(p, out, sizeof(T)); }

void log(const std::string& t) { g_host->log(g_host->ctx, VISE_LOG_INFO, {t.data(), t.size()}); }

bool call(uint64_t hash, const uint64_t* args, uint32_t n) {
    vise_native_ctx_v1 c;
    memset(&c, 0, sizeof c);
    c.size = sizeof c;
    c.arg_count = n;
    for (uint32_t i = 0; i < n; ++i) c.args[i] = args[i];
    return g_host->invoke_native(g_host->ctx, hash, &c) == VISE_OK;
}

uint64_t game_base() {
    vise_target_image_info_v1 t;
    memset(&t, 0, sizeof t);
    t.size = sizeof t;
    if (g_host->target_image(g_host->ctx, &t) != VISE_OK || t.coff_timestamp != kStamp || t.image_size != kImageSize) return 0;
    return t.base_address;
}

// The scan is spread over many ticks so the game never waits for it.
constexpr uint32_t kPerTick = 1000;
struct Scan { bool on = false; uint64_t heap = 0, offs = 0; uint32_t count = 0, at = 0; } g_scan;

const char* scan_begin() {
    g_parts.clear();
    g_scan = Scan{};
    const uint64_t base = game_base();
    if (!base) return "This mod needs game build 1.0.2.1";
    uint64_t cat = 0;
    uint32_t cap = 0;
    Scan n;
    if (!rd(base + kCatalogRva, &cat) || !rd(base + kHeapRva, &n.heap) || !rd(cat + 0x10, &cap) || !rd(cat + 0x14, &n.count) ||
        !rd(cat + 0x18, &n.offs) || !n.heap || !n.count || n.count > cap || n.count > kMaxRecords)
        return "The game's parts are not loaded yet";
    n.on = true;
    g_scan = n;
    log("window-tints: reading " + std::to_string(n.count) + " parts");
    return nullptr;
}

void scan_step() {
    static uint32_t offs[kPerTick];
    const uint32_t n = g_scan.count - g_scan.at < kPerTick ? g_scan.count - g_scan.at : kPerTick;
    if (copy_in(g_scan.offs + g_scan.at * 4ull, offs, n * 4ull))
        for (uint32_t i = 0; i < n; ++i) {
            if (!offs[i]) continue;
            const uint64_t rec = g_scan.heap + offs[i];
            uint8_t head[0x24];
            if (!copy_in(rec, head, sizeof head) || head[0x19] > 1) continue;
            uint64_t meta = 0;
            uint32_t hash = 0, slot = 0;
            memcpy(&meta, head + 0x10, 8);
            memcpy(&hash, head + 0x20, 4);
            if (!hash || !rd(meta + 0x0C, &slot) || !in_slots(slot)) continue;
            bool dup = false;
            for (const Part& p : g_parts) dup = dup || p.hash == hash;
            if (!dup) g_parts.push_back({hash, slot, reinterpret_cast<uint8_t*>(rec)});
        }
    g_scan.at += n;
    if (g_scan.at >= g_scan.count) g_scan.on = false;
}

// Sets the byte on every part of our slots and restores it when it goes out of scope.
struct Unlock {
    std::vector<uint8_t*> changed;
    Unlock() {
        changed.reserve(g_parts.size());
        for (const Part& p : g_parts) {
            // The record must still be the one that was scanned.
            uint8_t head[0x24];
            uint32_t h = 0;
            if (!copy_in(reinterpret_cast<uint64_t>(p.rec), head, sizeof head)) continue;
            memcpy(&h, head + 0x20, 4);
            if (h == p.hash && head[0x19] == 0 && write_byte(p.rec + 0x19, 1)) changed.push_back(p.rec);
        }
    }
    ~Unlock() { for (uint8_t* r : changed) write_byte(r + 0x19, 0); }
};

const Part* find(uint32_t hash) {
    for (const Part& p : g_parts) {
        uint32_t h = 0;
        if (p.hash == hash) return rd(reinterpret_cast<uint64_t>(p.rec) + 0x20, &h) && h == hash ? &p : nullptr;
    }
    return nullptr;
}

// The tint parts fitted to a car, from the car's own part list. Two of the game's functions are called: handle ->
// vehicle and vehicle -> part component. Both addresses are first checked against the game's own add-a-part code,
// which calls the same two.
bool read_car(uint64_t lo, uint64_t hi, std::vector<const Part*>* out) {
    static int ok = 0;
    static uint64_t base = 0;
    constexpr uint64_t kAddBody = 0x04ABE000u, kLookup = 0x00D35050u, kComponent = 0x04E68150u;
    if (!ok) {
        ok = -1;
        base = game_base();
        uint8_t c[0x60];
        if (base && copy_in(base + kAddBody, c, sizeof c)) {
            const auto target = [&](size_t i) { int32_t r; memcpy(&r, c + i + 1, 4); return kAddBody + i + 5 + static_cast<int64_t>(r); };
            bool a = false, b = false;
            for (size_t i = 0; i + 11 <= sizeof c; ++i) {
                if (!a && c[i] == 0x89 && c[i + 1] == 0xD6 && c[i + 2] == 0xE8) a = target(i + 2) == kLookup;
                if (!b && !memcmp(c + i, "\x8B\x88\x9C\0\0\0\xE8", 7)) b = target(i + 6) == kComponent;
            }
            if (a && b) ok = 1;
        }
        log(ok > 0 ? "window-tints: reading fitted parts is ready" : "window-tints: fitted parts can't be read on this build");
    }
    if (ok < 0) return false;
    alignas(16) const uint64_t handle[2] = {lo, hi};
    const uint64_t car = reinterpret_cast<uint64_t (*)(const void*)>(base + kLookup)(handle);
    uint32_t id = 0, count = 0;
    uint64_t list = 0;
    if (!car || !rd(car + 0x9C, &id) || !id) return false;
    const uint64_t comp = reinterpret_cast<uint64_t (*)(uint32_t)>(base + kComponent)(id);
    if (!comp || !rd(comp + 0x304, &count) || !rd(comp + 0x308, &list) || count > 1024) return false;
    std::vector<uint64_t> recs(count);
    if (count && !copy_in(list, recs.data(), count * 8ull)) return false;
    for (uint64_t r : recs)
        for (const Part& p : g_parts)
            if (reinterpret_cast<uint64_t>(p.rec) == r) out->push_back(&p);
    return true;
}

// The license plate of a car, so other scripts can tell two cars of one model apart. The four game functions and
// their first bytes come from VI-Stance (MIT, embrayage and contributors) and VISE (MIT); all are checked first.
std::string read_plate(uint64_t lo, uint64_t hi) {
    constexpr uint64_t kLookup = 0x00D35050u, kVisual = 0x04EC8C40u, kPlate = 0x0037D880u, kText = 0x012941F0u;
    static int ok = 0;
    static uint64_t base = 0;
    if (!ok) {
        ok = -1;
        base = game_base();
        static const struct { uint64_t at; uint8_t b[12]; } want[] = {
            {kLookup, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x76, 0x22, 0x70, 0xFF, 0x48, 0x85}},
            {kVisual, {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x04, 0x00}},
            {kPlate, {0x48, 0x83, 0xE1, 0xF0, 0x48, 0x8B, 0x41, 0x28, 0x48, 0x85, 0xC0, 0x74}},
            {kText, {0x48, 0x8B, 0x81, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8D, 0x91, 0x80, 0x00}},
        };
        bool good = base != 0;
        for (const auto& w : want) {
            uint8_t b[12];
            good = good && copy_in(base + w.at, b, sizeof b) && !memcmp(b, w.b, sizeof b);
        }
        if (good) ok = 1;
        log(ok > 0 ? "window-tints: reading plates is ready" : "window-tints: plates can't be read on this build");
    }
    if (ok < 0) return {};
    alignas(16) const uint64_t handle[2] = {lo, hi};
    const uint64_t car = reinterpret_cast<uint64_t (*)(const void*)>(base + kLookup)(handle);
    uint32_t id = 0;
    uint64_t owner = 0;
    if (!car || !rd(car + 0x9C, &id) || !id) return {};
    const uint64_t visual = reinterpret_cast<uint64_t (*)(uint32_t)>(base + kVisual)(id);
    if (!visual || !rd(visual + 8, &owner) || !owner) return {};
    const uint64_t data = reinterpret_cast<uint64_t (*)(uint64_t)>(base + kPlate)(owner);
    const uint64_t text = data ? reinterpret_cast<uint64_t (*)(uint64_t)>(base + kText)(data) : 0;
    char c[8];
    if (!text || !copy_in(text, c, sizeof c)) return {};
    std::string out;
    for (char ch : c) {
        if (!ch) break;
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
        if (ch != ' ' && !(ch >= '0' && ch <= '9') && !(ch >= 'A' && ch <= 'Z')) return {};
        out += ch;
    }
    return out.find_first_not_of(' ') == std::string::npos ? std::string() : out;
}

void hex(FILE* f, const char* what, uint64_t at, uint32_t n) {
    fprintf(f, "  %s ", what);
    uint8_t b[0x80];
    if (n > sizeof b || !copy_in(at, b, n)) { fputs("-\n", f); return; }
    for (uint32_t i = 0; i < n; ++i) fprintf(f, "%02X", b[i]);
    fputc('\n', f);
}

// Raw tint data in a text file, to find out where a tint keeps its color.
const char* dump() {
    char path[1024] = "window-tints-data.txt";
#ifdef _WIN32
    HMODULE me = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<const char*>(&g_parts), &me)) {
        char full[900];
        const DWORD n = GetModuleFileNameA(me, full, sizeof full);
        if (n && n < sizeof full) {
            if (char* s = strrchr(full, '\\')) s[1] = 0;
            snprintf(path, sizeof path, "%swindow-tints-data.txt", full);
        }
    }
#endif
    FILE* f = fopen(path, "w");
    if (!f) return "Could not write window-tints-data.txt";
    for (const Part& p : g_parts) {
        const uint64_t r = reinterpret_cast<uint64_t>(p.rec);
        uint32_t total = 0;
        uint64_t meta = 0, list = 0;
        if (!find(p.hash)) continue;
        fprintf(f, "%08X slot %08X\n", p.hash, p.slot);
        hex(f, "rec ", r, 0x78);
        if (rd(r + 0x10, &meta)) hex(f, "meta", meta, 0x60);
        if (rd(r + 0x2C, &total) && rd(r + 0x30, &list))
            for (uint32_t i = 0; i < total && i < 8; ++i) {
                uint64_t c = 0;
                if (rd(list + i * 8ull, &c)) hex(f, "part", c, 0x60);
            }
    }
    fclose(f);
    return nullptr;
}

void reply(const std::string& json) {
    static constexpr char name[] = "wtints:reply";
    g_host->emit_event(g_host->ctx, {name, sizeof name - 1}, {json.data(), json.size()}, VISE_EVENT_EMIT_EXCLUDE_SELF);
}

void reply_scan(const char* err) {
    if (!err && g_parts.empty()) err = "No tint parts found in the game data";
    std::string out = "{\"kind\":\"scan\"";
    if (err) out += std::string(",\"error\":\"") + err + "\"";
    out += ",\"parts\":[";
    char b[40];
    for (size_t i = 0; i < g_parts.size() && i < 1200; ++i) {
        snprintf(b, sizeof b, "%s\"%08X%08X\"", i ? "," : "", g_parts[i].slot, g_parts[i].hash);
        out += b;
    }
    log("window-tints: scan done, " + std::to_string(g_parts.size()) + " tint parts");
    reply(out + "]}");
}

void VISE_CALL on_tick(void*, double) {
    if (guard::active()) {
        const Mouse m = guard::poll();
        char b[200];
        snprintf(b, sizeof b, "{\"kind\":\"mouse\",\"usable\":%s,\"down\":%s,\"look\":%s,\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"press\":%u,\"px\":%d,\"py\":%d}",
                 m.usable ? "true" : "false", m.down ? "true" : "false", m.look ? "true" : "false", m.x, m.y, m.w, m.h, m.press, m.px, m.py);
        reply(b);
    }
    if (!g_scan.on) return;
    scan_step();
    if (!g_scan.on) reply_scan(nullptr);
}

// Requests are plain text: "scan", "dump", "fit <lo> <hi> <part>", "take <lo> <hi> <part>" (hex).
void VISE_CALL on_request(void*, vise_str_view_t, vise_str_view_t payload) {
    std::string s(payload.data ? payload.data : "", payload.data ? payload.len : 0);
    if (s.size() < 2 || s.size() > 100 || s.front() != '"' || s.back() != '"') return;
    s = s.substr(1, s.size() - 2);

    if (s == "open") {
        if (guard::install()) return guard::renew();
        static bool said = false;
        if (!said) log("window-tints: could not capture the mouse in this runner");
        said = true;
        return reply("{\"kind\":\"nomouse\"}");
    }
    if (s == "close") return guard::release();
    if (s == "type") return guard::type_on();
    if (s == "typed") return guard::type_off();
    if (s == "scan") {
        if (!g_scan.on)
            if (const char* err = scan_begin()) return reply_scan(err);
        return reply("{\"kind\":\"busy\"}");
    }
    if (s.compare(0, 6, "plate ") == 0) {
        unsigned long long a = 0, b = 0;
        if (sscanf(s.c_str() + 6, "%llx %llx", &a, &b) != 2 || (!a && !b)) return;
        return reply("{\"kind\":\"plate\",\"car\":\"" + s.substr(6) + "\",\"plate\":\"" + read_plate(a, b) + "\"}");
    }
    if (g_scan.on) return;
    if (s == "dump") {
        const char* err = dump();
        return reply(std::string("{\"kind\":\"dump\",\"error\":\"") + (err ? err : "") + "\"}");
    }

    if (s.compare(0, 5, "read ") == 0) {
        unsigned long long a = 0, b = 0;
        std::vector<const Part*> on;
        if (sscanf(s.c_str() + 5, "%llx %llx", &a, &b) != 2 || (!a && !b)) return;
        const bool good = read_car(a, b, &on);
        std::string out = std::string("{\"kind\":\"read\",\"ok\":") + (good ? "true" : "false") + ",\"parts\":[";
        char t[24];
        for (size_t i = 0; i < on.size(); ++i) {
            snprintf(t, sizeof t, "%s\"%08X%08X\"", i ? "," : "", on[i]->slot, on[i]->hash);
            out += t;
        }
        return reply(out + "]}");
    }

    char verb[8] = {};
    unsigned long long lo = 0, hi = 0;
    unsigned part = 0;
    if (sscanf(s.c_str(), "%7s %llx %llx %x", verb, &lo, &hi, &part) != 4 || (!lo && !hi)) return;
    const bool fit = !strcmp(verb, "fit"), take = !strcmp(verb, "take");
    if (!fit && !take) return;
    bool ok = false;
    if (find(part)) {
        Unlock unlock;
        const uint64_t args[4] = {lo, hi, part, 0};
        ok = call(fit ? kAdd : kRemove, args, fit ? 4 : 3);
    }
    char b[96];
    snprintf(b, sizeof b, "{\"kind\":\"%s\",\"part\":\"%08X\",\"ok\":%s}", verb, part, ok ? "true" : "false");
    reply(b);
}

}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    // Needs events (ABI 1.3) and nothing newer, so older VISE releases work too.
    if (!host || !info || host->abi_major != VISE_ABI_MAJOR || host->abi_minor < 3 ||
        host->size < offsetof(vise_host_api_v1, emit_event) + sizeof host->emit_event)
        return VISE_ERR_ABI_MISMATCH;
    if (const auto st = vise::fill_info(info, "window-tints", "2.5.0", "window-tints"); st != VISE_OK) return st;
    info->abi_minor = 3;
    g_host = host;
    static constexpr char name[] = "wtints:request";
    vise_handle_t t{}, h{};
    if (const auto st = host->register_tick(host->ctx, &on_tick, nullptr, &t); st != VISE_OK) return st;
    return host->subscribe_event(host->ctx, {name, sizeof name - 1}, &on_request, nullptr, &h);
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) { guard::uninstall(); }
