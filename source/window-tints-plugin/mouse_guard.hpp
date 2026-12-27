// Mouse capture for the tint panel. Adapted from VI-Stance's GameInputGuard (MIT, embrayage and VI-Stance
// contributors), which adapted VISE's HostKeyIatGuard (MIT, letilav0/VISE). Only the MOUSE is kept from the game:
// the keyboard and controller pass through untouched, except while a number is being typed into a menu. It works on the runner's own imports, in memory, and it is
// a lease: if the menu script stops, the mouse goes back to the game within a second.
#pragma once
#include <cstdint>

struct Mouse {
    bool usable = false, down = false, look = false;
    int x = 0, y = 0, w = 0, h = 0;
    unsigned press = 0;
    int px = 0, py = 0;
};

#ifdef _WIN32
#include <windows.h>
#include <atomic>
#include <cstddef>
#include <cstring>

namespace guard {
enum { kAsync, kState, kKeyState, kRaw, kDispW, kDispA, kSetCursor, kCount };
inline std::atomic<void*> orig[kCount];
inline std::atomic<bool> on{false}, look{false};
inline std::atomic<uint64_t> until{0};
inline std::atomic<unsigned> drain{0}, clicks{0};
inline std::atomic<uint64_t> typing{0};       // keys are kept from the game until this time
inline std::atomic<bool> key_drain[256];      // still held from typing: the game sees it after it is let go
inline std::atomic<HWND> window{nullptr};
inline std::atomic<WNDPROC> prev_proc{nullptr};
struct Patch { void** slot; void* was; void* now; };
inline Patch patches[64];
inline int patch_count = 0;

template <class F> F real(int i) { return reinterpret_cast<F>(orig[i].load(std::memory_order_acquire)); }
inline bool locked() { const uint64_t t = until.load(std::memory_order_acquire); return on.load() && t && GetTickCount64() < t; }
inline unsigned bit(int vk) { return vk == VK_LBUTTON ? 1u : vk == VK_RBUTTON ? 2u : vk == VK_MBUTTON ? 4u : vk == VK_XBUTTON1 ? 8u : vk == VK_XBUTTON2 ? 16u : 0u; }

inline bool typing_now() { const uint64_t t = typing.load(std::memory_order_acquire); return on.load() && t && GetTickCount64() < t; }
inline SHORT filter(int vk, SHORT v) {
    const unsigned b = bit(vk);
    if (!b) {
        if (vk < 0 || vk > 255) return v;
        if (typing_now()) return 0;
        if (key_drain[vk].load()) {
            if (v & 0x8000) return 0;
            key_drain[vk].store(false);
        }
        return v;
    }
    if (locked()) return 0;
    if (drain.load() & b) {  // a button still held from the panel does not fire a gun
        if (v & 0x8000) return 0;
        drain.fetch_and(~b);
    }
    return v;
}
inline SHORT WINAPI h_async(int vk) { auto f = real<SHORT(WINAPI*)(int)>(kAsync); return filter(vk, f ? f(vk) : 0); }
inline SHORT WINAPI h_key(int vk) { auto f = real<SHORT(WINAPI*)(int)>(kKeyState); return filter(vk, f ? f(vk) : 0); }
inline BOOL WINAPI h_state(PBYTE s) {
    auto f = real<BOOL(WINAPI*)(PBYTE)>(kState);
    const BOOL r = f ? f(s) : FALSE;
    if (r && s) for (int vk = 0; vk < 256; ++vk)
        if ((s[vk] & 0x80) && !filter(vk, static_cast<SHORT>(0x8000))) s[vk] = 0;
    return r;
}
inline UINT WINAPI h_raw(HRAWINPUT in, UINT cmd, LPVOID data, PUINT size, UINT head) {
    auto f = real<UINT(WINAPI*)(HRAWINPUT, UINT, LPVOID, PUINT, UINT)>(kRaw);
    const UINT r = f ? f(in, cmd, data, size, head) : static_cast<UINT>(-1);
    if (cmd == RID_INPUT && data && r != static_cast<UINT>(-1) && r >= offsetof(RAWINPUT, data) + sizeof(RAWKEYBOARD) && typing_now()) {
        auto* p = static_cast<RAWINPUT*>(data);
        if (p->header.dwType == RIM_TYPEKEYBOARD) {
            p->data.keyboard.Flags |= RI_KEY_BREAK;  // the game sees every key as let go
            p->data.keyboard.Message = WM_KEYUP;
        }
    }
    if (cmd == RID_INPUT && data && r != static_cast<UINT>(-1) && r >= offsetof(RAWINPUT, data) + sizeof(RAWMOUSE) && locked()) {
        auto* p = static_cast<RAWINPUT*>(data);
        if (p->header.dwType == RIM_TYPEMOUSE) {
            if (!look.load()) p->data.mouse.lLastX = p->data.mouse.lLastY = 0;
            p->data.mouse.usButtonFlags = p->data.mouse.usButtonData = 0;
            p->data.mouse.ulRawButtons = 0;
        }
    }
    return r;
}
inline bool swallow(UINT m) {
    if ((m == WM_KEYDOWN || m == WM_CHAR || m == WM_SYSKEYDOWN || m == WM_SYSCHAR) && typing_now()) return true;
    if (m < WM_LBUTTONDOWN || m > WM_MOUSEHWHEEL || !locked()) return false;
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) clicks.fetch_add(1);
    return true;
}
inline LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (swallow(m)) return 0;
    const WNDPROC p = prev_proc.load();
    return p ? CallWindowProcW(p, w, m, a, b) : DefWindowProcW(w, m, a, b);
}
inline LRESULT dispatch(int i, const MSG* m) {
    if (m && swallow(m->message)) return 0;
    auto f = real<LRESULT(WINAPI*)(const MSG*)>(i);
    return f ? f(m) : 0;
}
inline LRESULT WINAPI h_dispw(const MSG* m) { return dispatch(kDispW, m); }
inline LRESULT WINAPI h_dispa(const MSG* m) { return dispatch(kDispA, m); }
inline BOOL WINAPI h_cursor(int x, int y) {  // runners pull the pointer back to the middle for mouse look
    if (locked() && !look.load()) return TRUE;
    auto f = real<BOOL(WINAPI*)(int, int)>(kSetCursor);
    return f ? f(x, y) : FALSE;
}

inline void pin(void* code) {  // other plugins may still call through us, so the code has to stay loaded
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, static_cast<LPCWSTR>(code), &m);
}
inline bool swap(void** slot, void* expected, void* next) {
    DWORD old = 0, x = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    const bool ok = InterlockedCompareExchangePointer(slot, next, expected) == expected;
    VirtualProtect(slot, sizeof(void*), old, &x);
    return ok;
}

inline int install() {
    if (patch_count) return patch_count;
    static const char* const names[kCount] = {"GetAsyncKeyState", "GetKeyboardState", "GetKeyState", "GetRawInputData",
                                              "DispatchMessageW", "DispatchMessageA", "SetCursorPos"};
    void* const mine[kCount] = {reinterpret_cast<void*>(&h_async), reinterpret_cast<void*>(&h_state), reinterpret_cast<void*>(&h_key),
                                reinterpret_cast<void*>(&h_raw), reinterpret_cast<void*>(&h_dispw), reinterpret_cast<void*>(&h_dispa),
                                reinterpret_cast<void*>(&h_cursor)};
    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x100000) return 0;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return 0;
    const uint64_t len = nt->OptionalHeader.SizeOfImage;
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress || dir.VirtualAddress >= len || dir.Size > len - dir.VirtualAddress) return 0;
    const auto* desc = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
    for (unsigned d = 0; d < dir.Size / sizeof *desc && desc[d].Name; ++d) {
        const uint64_t names_at = desc[d].OriginalFirstThunk, slots_at = desc[d].FirstThunk;
        if (desc[d].Name >= len || !names_at || names_at >= len || !slots_at || slots_at >= len) continue;
        if (_stricmp(reinterpret_cast<const char*>(base + desc[d].Name), "user32.dll")) continue;
        for (uint64_t o = 0; names_at + o + 8 <= len && slots_at + o + 8 <= len; o += 8) {
            const uint64_t v = *reinterpret_cast<const uint64_t*>(base + names_at + o);
            if (!v) break;
            if (IMAGE_SNAP_BY_ORDINAL64(v) || v + 64 >= len) continue;
            const char* name = reinterpret_cast<const char*>(base + v + 2);
            for (int i = 0; i < kCount; ++i) {
                if (strcmp(name, names[i]) || patch_count >= 64) continue;
                auto** slot = reinterpret_cast<void**>(base + slots_at + o);
                void* was = *slot;
                void* have = orig[i].load();
                if (!was || was == mine[i] || (have && have != was)) continue;
                pin(was);
                orig[i].store(was, std::memory_order_release);
                if (swap(slot, was, mine[i])) patches[patch_count++] = {slot, was, mine[i]};
            }
        }
    }
    on.store(patch_count > 0);
    if (patch_count) pin(reinterpret_cast<void*>(&h_async));
    return patch_count;
}

inline void attach(HWND w) {
    const HWND now = window.load();
    if (now == w || (now && IsWindow(now))) return;
    const auto p = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(w, GWLP_WNDPROC));
    if (!p || p == proc) return;
    prev_proc.store(p);
    window.store(w);
    SetLastError(0);
    const auto was = SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&proc));
    if (was) prev_proc.store(reinterpret_cast<WNDPROC>(was));
    else if (GetLastError()) window.store(nullptr);
}

inline void renew() { drain.store(0); until.store(GetTickCount64() + 1000, std::memory_order_release); }
inline void type_on() { typing.store(GetTickCount64() + 1000, std::memory_order_release); }
inline void type_off() {
    if (typing.exchange(0)) for (auto& k : key_drain) k.store(true);
}
inline void release() {
    type_off();
    look.store(false); if (until.exchange(0)) drain.store(31); }
inline bool active() { return locked(); }

inline void uninstall() {
    release();
    on.store(false);
    const HWND w = window.load();
    if (w && IsWindow(w) && reinterpret_cast<WNDPROC>(GetWindowLongPtrW(w, GWLP_WNDPROC)) == proc) {
        SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(prev_proc.load()));
        window.store(nullptr);
    }
    while (patch_count) { --patch_count; swap(patches[patch_count].slot, patches[patch_count].now, patches[patch_count].was); }
}

inline Mouse poll() {
    static Mouse m;
    static bool ignore = true;
    static unsigned seen = 0;
    const HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    POINT p{};
    RECT r{};
    m.usable = pid == GetCurrentProcessId() && GetCursorPos(&p) && ScreenToClient(w, &p) && GetClientRect(w, &r);
    if (m.usable) attach(w);
    m.look = m.usable && (GetAsyncKeyState(VK_RBUTTON) & 0x8000);  // hold right button: look around
    look.store(m.look);
    m.x = p.x, m.y = p.y, m.w = r.right, m.h = r.bottom;
    const bool held = GetAsyncKeyState(VK_LBUTTON) & 0x8000;
    const unsigned c = clicks.load();
    if (!m.usable || m.look) ignore = held;
    else if (!held) ignore = false;
    const bool down = m.usable && !m.look && !ignore && held;
    // A click shorter than one game frame is only seen as a window message.
    const bool quick = m.usable && !m.look && !held && !m.down && c != seen;
    if ((down && !m.down) || quick) { ++m.press; m.px = p.x; m.py = p.y; }
    seen = c;
    m.down = down;
    return m;
}
}  // namespace guard
#else
namespace guard {
inline bool g_on = false;
inline int install() { return 1; }
inline void renew() { g_on = true; }
inline void release() { g_on = false; }
inline void type_on() {}
inline void type_off() {}
inline bool active() { return g_on; }
inline void uninstall() { g_on = false; }
inline Mouse poll() { return {}; }
}  // namespace guard
#endif
