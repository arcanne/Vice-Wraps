// Cracks in the decals on a windshield: where the shots went through it (car_wraps.luau knows) and the pictures of its sheets in,
// for each piece that gets a new crack a fresh sheet out. Those are blank and lie ready since the start; each is used once, since the
// game reads a picture only one time.
struct Crackle {
    using Bytes = std::vector<uint8_t>; struct Image { int w = 0, h = 0; std::vector<float> px; }; template <class T> using vector = std::vector<T>;
    #include "../editor/blocks.inc"
    static Image half(const Image& a) { Image o; o.w = std::max(1, a.w / 2); o.h = std::max(1, a.h / 2); o.px.resize((size_t)o.w * o.h * 4); for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) for (int c = 0; c < 4; ++c) { float s = 0; for (int k = 0; k < 4; ++k) s += a.px[((size_t)std::min(a.h - 1, y * 2 + k / 2) * a.w + std::min(a.w - 1, x * 2 + k % 2)) * 4 + c]; o.px[((size_t)y * o.w + x) * 4 + c] = s / 4; } return o; }
    static Bytes packed(Image im) { vector<Bytes> l; for (int i = 0; i < 7; ++i) { if (i) im = half(im); l.push_back(encode(im)); } return tiled(l, 256, 256); }
    static const vector<uint32_t>& order() {  // where each 4 x 4 dots of the biggest size are
        static const vector<uint32_t> o = [] { vector<Bytes> l; for (int i = 0; i < 7; ++i) { const int n = std::max(1, 64 >> i); l.emplace_back((size_t)n * n * 16, (uint8_t)0); if (!i) for (uint32_t k = 0; k < 4096; ++k) { const uint32_t v = k + 1; memcpy(&l[0][k * 16], &v, 4); } } const Bytes t = tiled(l, 256, 256); vector<uint32_t> w(4096); for (size_t i = 0; i + 16 <= t.size(); i += 16) { uint32_t v; memcpy(&v, &t[i], 4); if (v && v <= 4096) w[v - 1] = (uint32_t)i; } return w; }(); return o; }
    static bool open(const uint8_t* b, Image& im) {  // only the kind that encode() writes
        im.w = im.h = 256; im.px.resize(256 * 256 * 4); static const int W[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64}; const auto& at = order();
        for (int k = 0; k < 4096; ++k) { const uint8_t* q = b + at[k]; int n = 0; const auto bits = [&](int c) { int v = 0; for (int i = 0; i < c; ++i, ++n) v |= (q[n / 8] >> n % 8 & 1) << i; return v; }; if (bits(7) != 64) return false; int e[2][4]; for (int c = 0; c < 4; ++c) { e[0][c] = bits(7) * 2; e[1][c] = bits(7) * 2; } const int p0 = bits(1), p1 = bits(1);
            for (int i = 0; i < 16; ++i) { const int w = W[bits(i ? 4 : 3)]; float* o = &im.px[((size_t)(k / 64 * 4 + i / 4) * 256 + k % 64 * 4 + i % 4) * 4]; for (int c = 0; c < 4; ++c) o[c] = (float)(((64 - w) * (e[0][c] + p0) + w * (e[1][c] + p1) + 32) >> 6); } }
        return true; }
    std::thread& work = *new std::thread; std::atomic<int> state{0}; std::string name, film, found; uint32_t car = 0; size_t fresh = 0; std::vector<std::pair<cracks::P3, cracks::P3>> shots; std::map<uint32_t, std::vector<cracks::Patch>> glass; std::set<uint64_t> used; int all = 0, on = 0, short_ = 0; double ms = 0;
    static std::string file(uint32_t car, int set, int k) { char b[60]; snprintf(b, sizeof b, "vwg_s%08x_%d_%d", car, set, k); return b; }
    void run() {
        const ULONGLONG t0 = GetTickCount64(); found.clear(); on = short_ = 0; auto [it, first] = glass.try_emplace(car);
        if (first) { char b[60]; snprintf(b, sizeof b, "\\scripts\\vice_wraps\\glass_%08x.txt", car); const std::string s = whole_file(home + b); const char* p = s.c_str(); while (*p == 'S') { char* e; cracks::Patch q; q.k = (int)strtol(p + 1, &e, 10); for (auto& c : q.p) { c.x = strtof(e, &e); c.y = strtof(e, &e); c.z = strtof(e, &e); } if (*e != '\n') break; it->second.push_back(q); p = e + 1; } }
        std::vector<cracks::Hit> hits; size_t from = 0; for (size_t i = 0; i < shots.size(); ++i) { if (i == fresh) from = hits.size(); cracks::Hit h; if (!cracks::where(it->second, shots[i].first, shots[i].second, h)) continue; bool same = false; for (auto& o : hits) { const auto d = o.at - h.at; same = same || cracks::dot(d, d) < .012f * .012f; } if (!same) hits.push_back(h); } on = (int)hits.size();
        if (on > (int)from) for (auto& q : it->second) {
            const Bytes f = whole(home + "\\mods\\textures\\" + film + "_" + std::to_string(q.k) + ".dgtex"); if (f.size() != kPane + 512) continue; Image im; if (!open(&f[512], im)) continue; std::vector<uint8_t> solid(256 * 256); for (size_t i = 0; i < solid.size(); ++i) solid[i] = (uint8_t)im.px[i * 4 + 3];
            std::vector<float> c; if (!cracks::draw(q, hits, from, solid, c)) continue; cracks::paint(im.px, c); bool done = false;
            for (int r = 0; r < 10 && !done; ++r) { const uint64_t id = (uint64_t)car << 32 | (uint64_t)(100 + r) << 16 | (uint64_t)q.k; uint64_t p = 0; { std::lock_guard<std::mutex> g(pane_lock); if (used.count(id)) continue; const auto a = panes.find(id); if (a == panes.end()) continue; p = a->second; } used.insert(id);
                if (!pane_good(p, id) || GetFileAttributesA((home + "\\mods\\stream\\addon\\" + file(car, 100 + r, q.k) + "_e.zdr").c_str()) == INVALID_FILE_ATTRIBUTES) continue; const Bytes t = packed(im); if (t.size() != kPane || !copy_out(p, t.data(), kPane)) continue; found += (found.empty() ? "" : " ") + std::to_string(q.k) + "=" + file(car, 100 + r, q.k); done = true; }
            if (!done) ++short_; }
        ms = (double)(GetTickCount64() - t0); state = 2; }
    static Bytes whole(const std::string& f) { const std::string s = whole_file(f); return Bytes(s.begin(), s.end()); }
    // "crack <model> <sheets> <how many of the shots are drawn already> <from and to of each shot, on the car>"
    void order_(const std::string& s) {
        char m[20], n[60]; int f = 0, at = 0; if (s.size() > 8000 || !only(s, "0123456789abcdefABCDEFvwgs_.- ") || sscanf(s.c_str(), "%16s %59s %d%n", m, n, &f, &at) != 3) return; if (state || !looked) { said(n, "wait"); return; }
        std::vector<float> v; const char* p = s.c_str() + at; for (;;) { char* e; const float x = strtof(p, &e); if (e == p) break; v.push_back(x); p = e; } if (v.empty() || v.size() % 6 || v.size() > 360) return; shots.clear(); for (size_t i = 0; i < v.size(); i += 6) shots.push_back({{v[i], v[i + 1], v[i + 2]}, {v[i + 3], v[i + 4], v[i + 5]}});
        const uint64_t w = strtoull(m, nullptr, 16); car = (uint32_t)(w ^ w >> 32); name = film = n; for (auto& [a, b] : glass_on) if (b == name) film = a; fresh = (size_t)std::clamp(f, 0, (int)shots.size()); if (work.joinable()) work.join(); state = 1; work = std::thread([this] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); run(); }); }
    static void said(const std::string& n, const std::string& t) { send_event("vicewraps:cracked", "{\"name\":\"" + n + "\",\"on\":\"" + t + "\"}"); }
    void tick() { if (state != 2) return; line("CRACKS %zu shots, %d on the glass: %s%s, %.0f ms", shots.size(), on, found.empty() ? "no decal there" : found.c_str(), short_ ? ", none left for some" : "", ms); state = 0; said(name, found); }
} crackle;
