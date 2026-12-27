// The Car side: a whole car in 3D, and decals on it. Part of app.cpp.
#include "wraps.hpp"
#include "paintfile.hpp"
#include "glass.hpp"
namespace c3 = car3d;
enum { C_DECAL = 7000, C_CAR, C_PICK, C_SIDE, C_FLIPX = C_SIDE + 5, C_FLIPY, C_TWIN, C_ALL, C_QUARTER, C_CENTER, C_COPY, C_DEL, C_UP, C_DOWN, C_NEW, C_OPEN, C_SEARCH, C_SIZE, C_TURN, C_SOLID, C_GET, C_ROW = 7100, C_EYE = 7500, C_LOCK = 7900, C_LIST = 8300, C_WRAP = 8700, C_WRAP_X = 9700, C_INK = 12000, C_INK_OWN = C_INK + 15, C_PIPETTE, C_INK_OFF, C_COLOR, C_CUT, C_GROUP, C_SPREAD_X, C_SPREAD_Y, C_SHAPE, C_WORDS, C_TEXT, C_FONT, C_FLAT, C_BRING, C_PEN, C_LINE, C_POINTS, C_THICK, C_GUIDE, C_KEEP, C_SWAP, C_SHOT, C_KEYS, C_COVER, C_GLASS, C_NUM = 12100 };
constexpr int PATH = 900;  // the shape of what was drawn by hand
constexpr int MOST_DECALS = 200;
static bool searching = false; static wstring search;
static wraps::Wrap wrap; static std::shared_ptr<c3::Car> car; static int cs = -1;                       // cs: the chosen decal
static std::vector<c3::Decal> cs_was; static std::vector<std::vector<c3::Decal>> cpast, cfuture; static bool cdirty = false;
static c3::Camera cam, cam_to; static bool cam_moves = false; static c3::Frame cfr; static std::vector<uint32_t> cpx; static int cpw = 0, cph = 0, cmany = 0;
static bool look_old = true, shade_old = true, minis_old = true; static ULONGLONG moved_at = 0;
static bool swapping = false; static double v_line = 0;
static std::vector<c3::Decal> ckeep; static std::vector<c3::Placed> cput; static bool put_old = true;
static c3::Frame mini_fr[c3::SIDES]; static std::unique_ptr<G::Bitmap> mini[c3::SIDES]; static bool mini_cars = true;
static int cgrip = -1, carry = -1; static float cgx, cgy; static c3::Decal cgrip_was; static bool spinning = false, sliding = false; static POINT spin0; static c3::Camera cam0; static bool spun = false;
static int row_c = 0, row_c_held = -1, row_c_to = -1; static int list_from = 0, list_rows = 1, list_cols = 1, wraps_from = 0;
static std::atomic<int> getting{0}; static std::thread getter; static std::string wanted; static wstring car_wanted_text;  // a car is being read
static double v_size = 0, v_turn = 0, v_solid = 100;
static bool texting = false, bring = false, flat_view = false, piping = false, boxing = false; static int numbering = -1, chover = -1; static wstring num_text; static Rgb body{70, 20, 90};
static c3::Decal cbox_now; static std::vector<c3::Decal> kept; static Rgb last_ink{255, 46, 147}; static POINT box0; static bool flat3_old = true;
static struct { bool on = false; float at = 0; } line_x, line_y;  // what a decal lines up with
struct Saved { fs::path file; std::string car; wstring name; bool set = false; }; static std::vector<Saved> saved;

static wstring car_title(const std::string& n) {  // "blista2" -> "Blista 2"
    wstring o; for (size_t i = 0; i < n.size(); ++i) { const char c = n[i]; if (c == '_') { o += L' '; continue; } const bool first = o.empty() || o.back() == L' '; if (i && c >= '0' && c <= '9' && !(n[i - 1] >= '0' && n[i - 1] <= '9') && !first) o += L' '; o += (wchar_t)(first && c >= 'a' && c <= 'z' ? c - 32 : c); } return o;
}
static std::string narrow(const wstring& w) { std::string o((size_t)WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), o.data(), (int)o.size(), nullptr, nullptr); return o; }
static fs::path wraps_folder() { return folder / L"Wraps"; }
static fs::path sets_folder() { return folder / L"Sets"; }
static fs::path wrap_file(const wraps::Wrap& w) { return wraps_folder() / (car_title(w.car) + L" - " + clean(w.name) + L".vww"); }
static void list_wraps() {
    saved.clear(); std::error_code e; for (auto& f : fs::directory_iterator(wraps_folder(), e)) if (low(f.path().extension().wstring()) == L".vww") {
        std::ifstream i(f.path(), std::ios::binary); std::vector<uint8_t> b(400); i.read((char*)b.data(), 400); b.resize((size_t)i.gcount()); Saved s; s.file = f.path(); if (wraps::peek(b, s.car, s.name) && car_number(s.car)) saved.push_back(s); }
    std::sort(saved.begin(), saved.end(), [](auto& a, auto& b) { return a.file < b.file; }); std::vector<fs::path> sets; for (auto& f : fs::directory_iterator(sets_folder(), e)) if (low(f.path().extension().wstring()) == L".vws") sets.push_back(f.path()); std::sort(sets.begin(), sets.end()); for (auto& f : sets) saved.push_back({f, "", f.stem().wstring(), true});
}
static c3::Decal* cchosen() { return cs >= 0 && cs < (int)wrap.d.size() ? &wrap.d[cs] : nullptr; }
static void again3d() { flat3_old = true; shade_old = put_old = true; InvalidateRect(win, nullptr, FALSE); }
static void look3d() { look_old = true; moved_at = GetTickCount64(); InvalidateRect(win, nullptr, FALSE); }
static void sync() {  // the chosen one is one of the picked ones
    if (cs >= (int)wrap.d.size()) cs = -1; if (cs < 0 || !wrap.d[cs].on.v) for (auto& d : wrap.d) d.on.v = false; if (cs >= 0) wrap.d[cs].on.v = true;
}
static int picked() { sync(); int n = 0; for (auto& d : wrap.d) n += d.on.v; return n; }
static void pick(int i, bool more = false) {  // with all of its group
    if (!more) for (auto& d : wrap.d) d.on.v = false; if (i < 0 || i >= (int)wrap.d.size()) { cs = -1; return; }
    const bool off = more && wrap.d[i].on.v; const int g = wrap.d[i].group; for (int k = 0; k < (int)wrap.d.size(); ++k) if (k == i || (g && wrap.d[k].group == g)) wrap.d[k].on.v = !off;
    if (!off) cs = i; else { cs = -1; for (int k = 0; k < (int)wrap.d.size(); ++k) if (wrap.d[k].on.v) cs = k; }
}
template <class F> static void all_picked(F f) { sync(); for (auto& d : wrap.d) if (d.on.v) f(d); }
static bool seen_from(const c3::Decal& d, int side, c3::Decal& o) {  // the same decal the way that side counts; false when it isn't on it
    if (d.side == side) { o = d; return true; } if (d.side > 1 || side > 1) return false; o = c3::other(d); o.twin = d.twin; return true;
}
static void reach_of(const c3::Decal& d, float& x, float& y) { const float t = d.turn * 3.14159265f / 180, c = std::fabs(std::cos(t)), n = std::fabs(std::sin(t)); x = (d.w * c + d.h * n) / 2; y = (d.w * n + d.h * c) / 2; }
static c3::Decal hand() {  // what the handles are around: one decal, or a box around several
    if (picked() < 2) return wrap.d[cs]; if (cgrip >= 0) return cbox_now; c3::Decal b = wrap.d[cs], q; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; bool stuck = false;
    for (auto& d : wrap.d) if (d.on.v && seen_from(d, b.side, q)) { float a, c; reach_of(q, a, c); x0 = std::min(x0, q.x - a); x1 = std::max(x1, q.x + a); y0 = std::min(y0, q.y - c); y1 = std::max(y1, q.y + c); stuck = stuck || d.locked; }
    b.x = (x0 + x1) / 2; b.y = (y0 + y1) / 2; b.w = x1 - x0; b.h = y1 - y0; b.turn = 0; b.locked = stuck; b.hidden = false; return b;
}
static void take_hand(const c3::Decal& was, const c3::Decal& now, const std::vector<c3::Decal>& before) {  // several follow the box around them
    const float k = now.w / std::max(was.w, 1e-6f), a = now.turn - was.turn, t = a * 3.14159265f / 180, c = std::cos(t), n = std::sin(t);
    for (size_t i = 0; i < wrap.d.size() && i < before.size(); ++i) { c3::Decal q; if (!wrap.d[i].on.v || !seen_from(before[i], was.side, q)) continue; const float x = (q.x - was.x) * k, y = (q.y - was.y) * k; q.x = now.x + x * c + y * n; q.y = now.y - x * n + y * c; q.w *= k; q.h *= k; q.turn = std::remainder(q.turn + a, 360.f); if (before[i].side != was.side) { const int tw = q.twin; q = c3::other(q); q.twin = tw; } q.on.v = true; wrap.d[i] = q; }
}
static void c_snap() { sync(); cs_was = wrap.d; }
static void c_commit() { if (cs_was == wrap.d) return; cpast.push_back(std::move(cs_was)); if (cpast.size() > 200) cpast.erase(cpast.begin()); cfuture.clear(); cdirty = true; minis_old = true; again3d(); }
template <class F> static void c_edit(F f) { c_snap(); f(); c_commit(); }
static void c_undo(bool forward) { auto &a = forward ? cfuture : cpast, &b = forward ? cpast : cfuture; if (a.empty()) return; b.push_back(wrap.d); wrap.d = std::move(a.back()); a.pop_back(); cs = -1; for (int i = 0; i < (int)wrap.d.size(); ++i) if (wrap.d[i].on.v) cs = i; cdirty = minis_old = true; again3d(); }

// a picture for the car: nothing empty around it, and no larger than it can ever show
static std::shared_ptr<const c3::Image> image_of(const std::vector<uint8_t>& file) {
    static std::vector<std::weak_ptr<const c3::Image>> known; static std::mutex one; std::lock_guard<std::mutex> l0(one); const uint64_t id = project::check(file); for (auto& k : known) if (auto p = k.lock(); p && p->id == id && p->file.size() == file.size()) return p;
    std::vector<uint8_t> p; int w = 0, h = 0; if (!decode(file, p, w, h) || w < 1 || h < 1) return nullptr;
    int x0 = w, y0 = h, x1 = -1, y1 = -1; for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (p[((size_t)y * w + x) * 4 + 3] > 8) { x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y); } if (x1 < 0) return nullptr;
    const int a = x1 - x0 + 1, b = y1 - y0 + 1, k = max(1, (int)std::ceil(max(a, b) / 1400.)), W = max(1, a / k), H = max(1, b / k); std::vector<uint8_t> o((size_t)W * H * 4);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { int s[4] = {}; for (int j = 0; j < k; ++j) for (int i = 0; i < k; ++i) { const uint8_t* q = &p[((size_t)min(y0 + y * k + j, h - 1) * w + min(x0 + x * k + i, w - 1)) * 4]; for (int c = 0; c < 3; ++c) s[c] += q[c] * q[3]; s[3] += q[3]; } uint8_t* q = &o[((size_t)y * W + x) * 4]; for (int c = 0; c < 3; ++c) q[c] = (uint8_t)(s[3] ? s[c] / s[3] : 0); q[3] = (uint8_t)(s[3] / (k * k)); }
    auto r = c3::make_image(o, W, H); r->file = file; r->id = id; known.push_back(r); if (known.size() > 400) known.erase(std::remove_if(known.begin(), known.end(), [](auto& q) { return q.expired(); }), known.end()); return r;
}
static G::Bitmap* small_of(const c3::Image& im) {  // for the list
    static std::vector<std::pair<uint64_t, std::unique_ptr<G::Bitmap>>> all; for (auto& a : all) if (a.first == im.id) return a.second.get();
    size_t n = 0; while (n + 1 < im.l.size() && im.l[n].w > S(80)) ++n; const auto& q = im.l[n]; auto b = std::make_unique<G::Bitmap>(q.w, q.h, PixelFormat32bppPARGB); G::BitmapData d; G::Rect r(0, 0, q.w, q.h);
    if (b->LockBits(&r, G::ImageLockModeWrite, PixelFormat32bppPARGB, &d) == G::Ok) { for (int y = 0; y < q.h; ++y) for (int x = 0; x < q.w; ++x) { const float* p = &q.px[((size_t)y * q.w + x) * 4]; auto* o = (uint8_t*)d.Scan0 + y * d.Stride + x * 4; for (int c = 0; c < 4; ++c) o[c] = (uint8_t)std::lround(std::clamp(p[c == 3 ? 3 : 2 - c], 0.f, 1.f) * 255); } b->UnlockBits(&d); }
    if (all.size() > 300) all.erase(all.begin()); all.push_back({im.id, std::move(b)}); return all.back().second.get();
}

// ---- the camera ----
static float car_far() { return car ? std::clamp((car->m.hi.y - car->m.lo.y) * 1.28f, 3.f, 40.f) : 6.5f; }
static c3::Camera cam_fit(c3::Camera c) {  // as close as shows all of it
    c.far_ = car_far(); if (!car) return c; const RECT r = canvas(); const float w = (float)max(r.right - r.left, 50L), h = (float)max(r.bottom - r.top, 50L);
    for (int n = 0; n < 12; ++n) { const auto l = c3::lens(c, (int)w, (int)h); float most = 0; for (int i = 0; i < 8; ++i) { float x, y; const c3::F3 p{(i & 1 ? car->m.hi : car->m.lo).x, (i & 2 ? car->m.hi : car->m.lo).y, (i & 4 ? car->m.hi : car->m.lo).z}; if (!c3::project(l, p, x, y)) { most = 3; break; } most = std::max({most, std::fabs(x - w / 2) / (w * .51f), std::fabs(y - h / 2) / (h * .46f)}); } c.far_ *= .4f + .6f * most; } return c;
}
static c3::Camera cam_home() { c3::Camera c; if (car) c.at = {0, (car->m.lo.y + car->m.hi.y) / 2, (car->m.lo.z + car->m.hi.z) / 2 - .06f}; c.turn = 145; c.tilt = 13; return cam_fit(c); }
static void cam_go(c3::Camera to) { while (to.turn - cam.turn > 180) to.turn -= 360; while (to.turn - cam.turn < -180) to.turn += 360; cam_to = to; cam_moves = true; SetTimer(win, 5, 15, nullptr); }
static void cam_side(int s) { c3::Camera c = cam_home(); c.turn = s == c3::LEFT ? 180.f : s == c3::RIGHT ? 0.f : s == c3::BACK ? -90.f : 90.f; c.tilt = s == c3::TOP ? 89.f : 4.f; cam_go(cam_fit(c)); }
static void cam_step() {
    const float k = .24f; cam.turn += (cam_to.turn - cam.turn) * k; cam.tilt += (cam_to.tilt - cam.tilt) * k; cam.far_ += (cam_to.far_ - cam.far_) * k; cam.at = cam.at + (cam_to.at - cam.at) * k;
    if (std::fabs(cam_to.turn - cam.turn) + std::fabs(cam_to.tilt - cam.tilt) + std::fabs(cam_to.far_ - cam.far_) * 10 < .25f) { cam = cam_to; cam_moves = false; KillTimer(win, 5); } look3d();
}
static int side_seen() {  // the side that faces the viewer most
    const float a = cam.turn * 3.14159265f / 180, b = cam.tilt * 3.14159265f / 180; const c3::F3 to{std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b)}; int best = 0; float most = -2; for (int i = 0; i < c3::SIDES; ++i) { const float d = c3::dot(to, c3::SIDE[i].out) * (i == c3::TOP ? .95f : i >= c3::FRONT ? .9f : 1.f); if (d > most) { most = d; best = i; } } return best;
}

// ---- cars ----
static void car_there(std::shared_ptr<c3::Car> c, const std::string& n) {
    car = std::move(c); wrap.car = n; cam = cam_home(); cam_moves = false; look_old = shade_old = put_old = minis_old = mini_cars = true; InvalidateRect(win, nullptr, FALSE);
}
struct Got { std::shared_ptr<c3::Car> car; std::string name, problem; };
static void get_car(const std::string& n) {  // from this program's own folder, or out of the game
    if (getting) { say(L"Still reading a car. One moment.", TEXT); return; }
    getting = 1; wanted = n; { std::lock_guard<std::mutex> l(guard); car_wanted_text = L"Opening the " + car_title(n); } if (getter.joinable()) getter.join();
    getter = std::thread([n, root = home_] {
        auto* g = new Got; g->name = n; auto c = std::make_shared<c3::Car>(); bool ok = false;
        try { ok = load_car(n, c->m); if (!ok) { Report r; r.progress = [](double, const std::string& t) { { std::lock_guard<std::mutex> l(guard); car_wanted_text = wide(t); } PostMessageW(win, WM_APP + 1, 0, 0); }; ok = fetch_car(root, n, c->m, r); g->problem = r.problem; } if (ok) { c->prepare(); g->car = c; } } catch (const std::exception& e) { g->problem = e.what(); }
        PostMessageW(win, WM_APP + 6, 0, (LPARAM)g);
    });
    InvalidateRect(win, nullptr, FALSE);
}
static wraps::Wrap wrap_next; static bool next_there = false;  // what opens when its car is there
static void pen_off(); static void fresh_wrap(wraps::Wrap w) { pen_off(); wrap = std::move(w); cs = -1; cpast.clear(); cfuture.clear(); cdirty = false; body = wrap.body; paint = wrap.paint; put_old = shade_old = minis_old = flat3_old = true; }
static std::vector<c3::Decal> bringing; static float bring_long = 0, bring_mid = 0;
static void got_car(Got* g) {
    getting = 0; if (getter.joinable()) getter.join(); std::unique_ptr<Got> own(g);
    if (!g->car) { next_there = false; bringing.clear(); say(g->problem.empty() ? L"That car couldn't be opened." : wide(g->problem), RED); return; }
    if (next_there) { fresh_wrap(wrap_next); next_there = false; } else { wraps::Wrap w; w.paint = paint; w.body = body; w.name = L"My Wrap"; fresh_wrap(w); }
    car_there(g->car, g->name);
    if (!bringing.empty()) {  // the decals of the last car come along, as far along this one as they were there
        const float k = (car->m.hi.y - car->m.lo.y) / std::max(bring_long, .1f), up = (car->m.hi.z + car->m.lo.z) / 2 - bring_mid; c_snap(); wrap.d = std::move(bringing); bringing.clear(); for (auto& d : wrap.d) { if (d.side < 2) d.x *= k; else if (d.side == c3::TOP) d.y *= k; if (d.side != c3::TOP) d.y += up; d.on.v = false; } cs_was.clear(); c_commit(); say(L"Your decals came along. Check where they ended up."); }
    if (wrap.name == L"My Wrap" && wrap.d.empty()) for (int i = 2; std::any_of(saved.begin(), saved.end(), [&](auto& s) { return s.car == wrap.car && low(s.name) == low(wrap.name); }); ++i) wrap.name = L"My Wrap " + std::to_wstring(i);
    if (wrap.d.empty() || !cdirty) say(wrap.d.empty() ? L"Drag a decal from below onto the car. Drag next to a decal to turn the car, scroll to come closer." : L"Opened.");
}
static wstring& car_field() { return searching ? search : numbering >= 0 ? num_text : texting && cchosen() ? cchosen()->text : wrap.name; }
static bool save_wrap();
static bool may_leave_wrap() { if (!cdirty || wrap.d.empty()) return true; const int a = 
    MessageBoxW(win, L"Save this wrap first?", TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (a == IDCANCEL) return false; return a != IDYES || save_wrap(); }
static std::string stamp_of(const fs::path& f); static std::string wrap_seen;
static bool save_wrap() {
    const wstring n = clean(wrap.name); if (n.empty()) { say(L"Give the wrap a name first.", RED); return false; } wrap.name = n; wrap.paint = paint; wrap.body = body; std::error_code e; fs::create_directories(wraps_folder(), e);
    if (!write_all(wrap_file(wrap), wraps::save(wrap))) { say(L"I couldn't save into My Decals\\Wraps.", RED); return false; } cdirty = false; wrap_seen = stamp_of(wrap_file(wrap)); { std::error_code e2; fs::remove(folder / L"Editable" / L"autosave.vww", e2); } list_wraps(); return true;
}
static void open_wrap(const Saved& s) {
    std::vector<uint8_t> b; wraps::Wrap w; if (!slurp(s.file, b) || !wraps::load(b, w, image_of) || !car_number(w.car)) { say(L"That wrap couldn't be opened.", RED); return; } wrap_seen = stamp_of(s.file);
    if (car && wrap.car == w.car) { fresh_wrap(w); InvalidateRect(win, nullptr, FALSE); say(L"Opened."); return; } wrap_next = std::move(w); next_there = true; get_car(wrap_next.car);
}

// ---- where things are ----
static bool lens_of(c3::Lens& l) { const RECT r = canvas(); l = c3::lens(cam, r.right - r.left, r.bottom - r.top); return r.right > r.left && r.bottom > r.top; }
static void ready_put() { if (put_old && car) { cput = c3::place(*car, wrap.d, ckeep); put_old = false; } }
static bool covers(const c3::Decal& d) { return d.twin == c3::COVER; }
static void cover_with(c3::Decal& d) { const float k = 1.5f / max(max(d.w, d.h), .01f); d.side = c3::TOP; d.twin = c3::COVER; d.x = d.y = 0; d.turn = 0; d.w *= k; d.h *= k; }
static const c3::Placed* put_of(int i) { ready_put(); for (auto& p : cput) if (p.from == i && !p.copy) return &p; return nullptr; }
static float depth_at(const c3::Placed& p, float x, float y) { if (!p.z || !p.sheet->nu) return .8f; const auto& s = *p.sheet; const int a = std::clamp((int)((x - s.u0) / s.CELL), 0, s.nu - 1), b = std::clamp((int)((y - s.v0) / s.CELL), 0, s.nv - 1); return (*p.z)[(size_t)b * s.nu + a]; }
static c3::F3 point_of(const c3::Placed& p, float x, float y, bool follow = true) { return p.s->right * x + p.s->up * y + p.s->out * (depth_at(p, follow ? x : p.x, follow ? y : p.y) + .008f); }
struct Spot { bool hit = false; c3::F3 P, N; bool away = false, painted = false; float fine = .003f; };
static Spot under(int mx, int my) {  // the bodywork under the mouse
    Spot o; const RECT r = canvas(); if (!car || !cfr.w || mx < r.left || my < r.top || mx >= r.right || my >= r.bottom) return o;
    const int k = max(cmany, 1), x = (mx - r.left) * k, y = (my - r.top) * k; if (x >= cfr.w || y >= cfr.h) return o; const size_t c = (size_t)y * cfr.w + x; const int t = cfr.tri[c]; if (t < 0) return o;
    o.hit = true; o.P = cfr.spot(car->m, c); o.N = cfr.faces(car->m, c); o.away = car->m.away[t]; o.painted = car->m.kind[t] <= c3::TRIM_PAINT; return o;
}
static bool on_skin(int mx, int my, float& x, float& y) { const Spot s = under(mx, my); if (!s.hit || !s.painted || !car->skin.ok) return false; float u[2], v[2], more; car->skin.at(s.P, s.N, u, v, more); x = -u[more > .5f]; y = -v[more > .5f]; return true; }  // where the mouse is on the unfolded car
static bool on_plane(int mx, int my, int side, float z, float& x, float& y) {  // where the mouse is on a flat board at that depth
    c3::Lens l; if (!lens_of(l)) return false; const RECT r = canvas(); const auto& s = c3::SIDE[side]; const c3::F3 d = c3::ray(l, mx - r.left + .5f, my - r.top + .5f); const float f = c3::dot(d, s.out); if (std::fabs(f) < .08f) return false;
    const float t = (z - c3::dot(l.eye, s.out)) / f; if (t <= 0 || t > 100) return false; const c3::F3 p = l.eye + d * t; x = c3::dot(p, s.right); y = c3::dot(p, s.up); return true;
}
static int decal_under(int mx, int my, bool& copy) {
    const Spot s = under(mx, my); if (!s.hit || !s.painted) return -1; ready_put(); float a, b, f; const bool pattern = cs >= 0 && covers(wrap.d[cs]);  // a pattern over the whole car only moves when it is the chosen one: else there would be no paint left to turn the car by
    for (auto& p : cput) if (p.from == cs && cs >= 0 && !pattern && !wrap.d[cs].locked && c3::lands(p, s.P, s.N, s.away, s.fine, a, b, f)) { copy = p.copy; return cs; }
    for (size_t i = cput.size(); i-- > 0;) { const auto& p = cput[i]; if (p.d->locked || (p.skin && p.from != cs)) continue; float c[4] = {}; c3::Decal whole = *p.d; whole.cut = false; c3::Placed one = p; one.d = &whole; c3::put({one}, s.P, s.N, s.away, s.fine, c); if (c[3] > .04f) { copy = p.copy; return p.from; } } return -1;
}
static void corner_of(const c3::Decal& d, int h, float& x, float& y) {  // 0..3 corners from the top left, 4..7 sides from the top, 8 the one that turns it
    static const float X[] = {-1, 1, 1, -1, 0, 1, 0, -1, 0}, Y[] = {-1, -1, 1, 1, -1, 0, 1, 0, -1}; const float t = d.turn * 3.14159265f / 180, c = std::cos(t), n = std::sin(t), lx = X[h] * d.w / 2, ly = Y[h] * d.h / 2 - (h == 8 ? .045f * cam.far_ : 0); x = d.x + lx * c - ly * n; y = d.y - lx * n - ly * c;
}
static bool see(const c3::Lens& l, c3::F3 p, G::PointF& o) { const RECT r = canvas(); float x, y; if (!c3::project(l, p, x, y)) return false; o = {x + r.left, y + r.top}; return true; }
static bool faces_us(int side) { c3::Lens l; if (!lens_of(l)) return false; const auto& s = c3::SIDE[side]; const c3::F3 c = car ? (car->m.lo + car->m.hi) * .5f : c3::F3{}; return c3::dot(c3::unit(l.eye - c), s.out) > .06f; }
// The box of the chosen one on the screen: how thin it is, and whether the mouse is in it.
static bool box_seen(const c3::Lens& l, const c3::Decal& d, const c3::Placed& p, float& thin, int mx, int my) {
    G::PointF q[4]; for (int h = 0; h < 4; ++h) { float x, y; corner_of(d, h, x, y); if (!see(l, point_of(p, x, y, false), q[h])) { thin = 1e9f; return false; } }
    const auto far_from = [&](int a, int b, int c) { const float x = q[b].X - q[a].X, y = q[b].Y - q[a].Y; return std::fabs((q[c].X - q[a].X) * y - (q[c].Y - q[a].Y) * x) / std::max(std::hypot(x, y), 1e-3f); };
    thin = std::min(far_from(0, 1, 2), far_from(1, 2, 3)); bool in = false; for (int i = 0, j = 3; i < 4; j = i++) if ((q[i].Y > my) != (q[j].Y > my) && mx < (q[j].X - q[i].X) * (my - q[i].Y) / (q[j].Y - q[i].Y) + q[i].X) in = !in; return in;
}
static int cgrip_under(int mx, int my) {  // 9: in the box, to move it
    if (!cchosen() || flat_view) return -1; const c3::Decal it = hand(), *d = &it; const bool many = picked() > 1; if (d->locked || d->hidden || covers(*d) || !faces_us(d->side)) return -1; const auto* p = put_of(cs); c3::Lens l; if (!p || !lens_of(l)) return -1; int best = -1; double near_ = S(11); float thin; const bool in = box_seen(l, *d, *p, thin, mx, my) && GetKeyState(VK_MENU) >= 0; if (in && thin < S(46)) return 9;  // too small for handles and a middle: all of it moves
    for (int h = 8; h >= 0; --h) { if ((many || thin < S(46)) && h > 3 && h < 8) continue; float x, y; corner_of(*d, h, x, y); G::PointF q; if (see(l, point_of(*p, x, y, false), q)) if (const double e = std::hypot(q.X - mx, q.Y - my); e < near_) { near_ = e; best = h; } } return best < 0 && in ? 9 : best;
}

// ---- drawing ----
static c3::Look look_now() { c3::Look k; const Rgb c = paint ? PAINTS[paint].c : body; const float v[3] = {c.r / 255.f, c.g / 255.f, c.b / 255.f}; for (int i = 0; i < 3; ++i) k.paint[i] = std::pow(v[i], 2.2f) * .92f + .004f; k.ground = car ? car->m.lo.z - .13f : -.6f;
    if (car) for (uint8_t q : car->m.kind) if (q == c3::TYRE) { float z = 9; for (size_t t = car->m.T.size(); t-- > 0 && car->m.kind[t] >= c3::TYRE;) for (uint32_t v2 : car->m.T[t]) z = std::min(z, car->m.P[v2].z); k.ground = z; break; }
    static const float T[3] = {.0065f, .0075f, .017f}, L[3] = {.012f, .0095f, .022f}, W[3] = {.085f, .018f, .036f}; memcpy(k.top, T, 12); memcpy(k.low, L, 12); memcpy(k.glow, W, 12); return k; }
static void draw_car(const RECT r) {
    const int w = r.right - r.left, h = r.bottom - r.top; if (w < 8 || h < 8) return; static c3::Look k; static const c3::Car* of = nullptr; static int of_paint = -1;
    const int now_paint = paint | (paint ? 0 : (body.r << 16 | body.g << 8 | body.b) << 3); if (of != car.get() || of_paint != now_paint) { k = look_now(); of = car.get(); if (of_paint != now_paint) { of_paint = now_paint; shade_old = minis_old = true; } }
    const bool moving = cam_moves || spinning || sliding || cgrip >= 0 || held >= 7000 || GetTickCount64() - moved_at < 140; const int many = moving ? 1 : 2; if (moving) SetTimer(win, 4, 160, nullptr);
    if (look_old || w != cpw || h != cph || many != cmany) { cfr.look(car->m, c3::lens(cam, w * many, h * many), w * many, h * many); cpw = w; cph = h; cmany = many; cpx.resize((size_t)w * h); look_old = false; shade_old = true; }
    if (shade_old) { ready_put(); c3::draw(cfr, *car, cput, k, cpx.data(), w, many); shade_old = false; }
    for (int y = 0; y < h; ++y) memcpy(dib_px + (size_t)(y + r.top) * dw + r.left, &cpx[(size_t)y * w], (size_t)w * 4);
}
static void make_minis() {
    if (!car || !minis_old || cgrip >= 0 || held >= 0 || cam_moves) return; minis_old = false; ready_put(); c3::Look k = look_now(); k.clear = true; const c3::Camera keep = cam;
    for (int s = 0; s < c3::SIDES; ++s) {
        const int w = S(s < 2 ? 100 : 62), h = S(s < 2 ? 34 : 40);
        if (mini_cars || mini_fr[s].w != w * 2) { c3::Camera c; c.at = (car->m.lo + car->m.hi) * .5f; c.fov = 6; c.turn = s == c3::LEFT ? 180.f : s == c3::RIGHT ? 0.f : s == c3::BACK ? -90.f : 90.f; c.tilt = s == c3::TOP ? 89.9f : 3.f; const auto z = car->m.hi - car->m.lo; const float W = s < 2 ? z.y : z.x + .1f, H = s == c3::TOP ? z.y : z.z + .12f; c.at.z -= s == c3::TOP ? 0 : .06f; const float need = std::max(H, W * h / w) * 1.02f; c.far_ = need / 2 / std::tan(3 * 3.14159265f / 180); mini_fr[s].look(car->m, [&] { auto l = c3::lens(c, w * 2, h * 2); l.k = h * 2 / need * c.far_; return l; }(), w * 2, h * 2); }
        std::vector<uint32_t> px((size_t)w * h); c3::draw(mini_fr[s], *car, cput, k, px.data(), w, 2); auto b = std::make_unique<G::Bitmap>(w, h, PixelFormat32bppPARGB); G::BitmapData d; G::Rect r(0, 0, w, h); if (b->LockBits(&r, G::ImageLockModeWrite, PixelFormat32bppPARGB, &d) == G::Ok) { for (int y = 0; y < h; ++y) memcpy((uint8_t*)d.Scan0 + y * d.Stride, &px[(size_t)y * w], (size_t)w * 4); b->UnlockBits(&d); } mini[s] = std::move(b);
    }
    cam = keep; mini_cars = false;
}
// ---- drawing by hand ----
struct PenPoint { float x, y, hx = 0, hy = 0; };
static struct { bool on = false, line = false, closed = false; int side = 0, edit = -1, held = -1, kind = 0, now = -1; float width = .04f; std::vector<PenPoint> p; c3::Placed at{}; c3::Decal was; } pen;  // kind: 0 the point, 1 and 2 its two pulls
static void pen_depth(float x, float y) { auto& s = car->sheet[pen.side]; pen.at = {}; pen.at.s = &c3::SIDE[pen.side]; pen.at.sheet = &s; pen.at.x = x; pen.at.y = y; if (s.nu) if (const int l = c3::piece_at(s, x, y); l >= 0) { pen.at.z = &c3::whole(s, l); pen.at.with = &s.with[l]; pen.at.more = &s.more[l]; } }
static void path_loop(const std::vector<PenPoint>& p, bool closed, std::vector<std::pair<float, float>>& o, int steps = 20) {
    o.clear(); const size_t n = p.size(); if (!n) return; o.push_back({p[0].x, p[0].y}); for (size_t i = 0; i + 1 < n + (closed && n > 2); ++i) { const auto &a = p[i], &b = p[(i + 1) % n]; const bool flat = !a.hx && !a.hy && !b.hx && !b.hy; for (int k = flat ? steps : 1; k <= steps; ++k) { const float t = (float)k / steps, u = 1 - t, A = u * u * u, B = 3 * u * u * t, C = 3 * u * t * t, D = t * t * t; o.push_back({A * a.x + B * (a.x + a.hx) + C * (b.x - b.hx) + D * b.x, A * a.y + B * (a.y + a.hy) + C * (b.y - b.hy) + D * b.y}); } }
}
static bool path_decal(c3::Decal& d, const std::vector<PenPoint>& p, bool closed, float line) {  // makes the decal: its place, its size and its picture
    std::vector<std::pair<float, float>> o; path_loop(p, closed, o); if (o.size() < 2) return false; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; for (auto& q : o) { x0 = std::min(x0, q.first); x1 = std::max(x1, q.first); y0 = std::min(y0, q.second); y1 = std::max(y1, q.second); }
    const float out = line / 2 + .002f; x0 -= out; y0 -= out; x1 += out; y1 += out; d.x = (x0 + x1) / 2; d.y = (y0 + y1) / 2; d.w = d.path_w = x1 - x0; d.h = d.path_h = y1 - y0; d.closed = closed; d.line = line; d.shape = PATH; d.path.clear(); for (auto& q : p) for (float v : {q.x - d.x, q.y - d.y, q.hx, q.hy}) d.path.push_back(v);
    const float k = std::min({1300 / std::max(d.w, d.h), 1600.f, 8000.f}); const int w = max(4, (int)std::ceil(d.w * k)), h = max(4, (int)std::ceil(d.h * k)); std::vector<G::PointF> v; for (auto& q : o) v.push_back({(q.first - x0) / d.w * w, (y1 - q.second) / d.h * h});
    std::vector<uint8_t> px((size_t)w * h * 4); { G::Bitmap b(w, h, w * 4, PixelFormat32bppARGB, px.data()); G::Graphics g(&b); g.SetSmoothingMode(G::SmoothingModeAntiAlias); g.SetPixelOffsetMode(G::PixelOffsetModeHalf); if (line > 0) { G::Pen n(G::Color(255, 255, 255, 255), line * k); n.SetLineJoin(G::LineJoinRound); n.SetStartCap(G::LineCapFlat); n.SetEndCap(G::LineCapFlat); if (closed) g.DrawPolygon(&n, v.data(), (int)v.size()); else g.DrawLines(&n, v.data(), (int)v.size()); } else { G::SolidBrush b2(G::Color(255, 255, 255, 255)); g.FillPolygon(&b2, v.data(), (int)v.size()); } }
    // the picture is used from edge to edge, so nothing may be trimmed off it: two dots that can't be seen hold the corners
    for (size_t c : {(size_t)0, (size_t)w * h - 1}) if (px[c * 4 + 3] < 9) { px[c * 4] = px[c * 4 + 1] = px[c * 4 + 2] = 255; px[c * 4 + 3] = 9; }
    d.img = image_of(encode(px, w, h)); return d.img != nullptr;
}
static std::vector<PenPoint> path_points(const c3::Decal& d) {  // where its points are now, before it was turned
    std::vector<PenPoint> p; const float kx = d.w / std::max(d.path_w, 1e-4f) * (d.flip_x ? -1 : 1), ky = d.h / std::max(d.path_h, 1e-4f) * (d.flip_y ? -1 : 1); for (size_t i = 0; i + 3 < d.path.size(); i += 4) p.push_back({d.x + d.path[i] * kx, d.y + d.path[i + 1] * ky, d.path[i + 2] * kx, d.path[i + 3] * ky}); return p;
}
static void spin_points(std::vector<PenPoint>& p, float cx, float cy, float turn) { const float t = turn * 3.14159265f / 180, c = std::cos(t), n = std::sin(t); for (auto& q : p) { const float x = q.x - cx, y = q.y - cy, hx = q.hx, hy = q.hy; q.x = cx + x * c + y * n; q.y = cy - x * n + y * c; q.hx = hx * c + hy * n; q.hy = -hx * n + hy * c; } }
static void redo_path(c3::Decal& d, std::vector<PenPoint> seen_, float line) {  // from points the way they are seen
    const float turn = d.turn, cx = d.x, cy = d.y; spin_points(seen_, cx, cy, -turn); path_decal(d, seen_, d.closed, line); std::vector<PenPoint> m{{d.x, d.y}}; spin_points(m, cx, cy, turn); d.x = m[0].x; d.y = m[0].y; d.turn = turn; d.flip_x = d.flip_y = false;
}
static void pen_start(bool line) { pick(-1); pen.on = true; pen.line = line; pen.closed = false; pen.edit = pen.held = pen.now = -1; pen.p.clear(); fly = 0; flat_view = false; say(line ? L"Click along the line. Drag while you click to bend it. Enter or a double click ends it." : L"Click around the shape. Drag while you click to bend it. Click the first point to close it."); }
static void pen_edit() { auto* d = cchosen(); if (!d || d->shape != PATH) return; pen.on = true; pen.line = d->line > 0; pen.closed = d->closed; pen.edit = cs; pen.held = pen.now = -1; pen.side = d->side; pen.p = path_points(*d); spin_points(pen.p, d->x, d->y, d->turn); pen_depth(d->x, d->y); c_snap(); pen.was = *d; say(L"Drag the points. Ctrl+click the line adds one, Delete removes one, a double click makes it round or sharp. Enter when it's right."); }
static void pen_end(bool keep) {
    if (!pen.on) return; pen.on = false; pen.held = -1; if (pen.edit >= 0) { if (pen.edit < (int)wrap.d.size() && !keep) wrap.d[pen.edit] = pen.was; put_old = true; if (keep) c_commit(); again3d(); say(L""); return; }
    while (pen.p.size() > 1 && std::hypot(pen.p.back().x - pen.p[pen.p.size() - 2].x, pen.p.back().y - pen.p[pen.p.size() - 2].y) < .002f) pen.p.pop_back(); if (!keep || pen.p.size() < (pen.line ? 2u : 3u)) { say(keep ? L"That needs a few more points." : L""); InvalidateRect(win, nullptr, FALSE); return; }
    c3::Decal d; d.side = pen.side; d.inked = true; d.ink = {last_ink.r / 255.f, last_ink.g / 255.f, last_ink.b / 255.f}; d.title = pen.line ? L"Line" : L"Drawing"; if ((int)wrap.d.size() >= MOST_DECALS || !path_decal(d, pen.p, pen.closed || !pen.line, pen.line ? pen.width : 0)) return;
    c_edit([&] { pick(-1); wrap.d.push_back(d); cs = (int)wrap.d.size() - 1; }); say(L"Its color and points can be changed on the left.");
}
static bool pen_spot(int mx, int my, float& x, float& y) {
    if (pen.p.empty() && pen.edit < 0) { const Spot s = under(mx, my); if (!s.hit || !s.painted) return false; float most = .3f; pen.side = -1; for (int i = 0; i < c3::SIDES; ++i) if (const float g = c3::dot(s.N, c3::SIDE[i].out) + (i == side_seen() ? .15f : 0); g > most) { most = g; pen.side = i; } if (pen.side < 0) return false; x = c3::dot(s.P, c3::SIDE[pen.side].right); y = c3::dot(s.P, c3::SIDE[pen.side].up); pen_depth(x, y); return true; }
    const Spot s = under(mx, my); if (s.hit && s.painted && c3::dot(s.N, c3::SIDE[pen.side].out) > .2f) { x = c3::dot(s.P, c3::SIDE[pen.side].right); y = c3::dot(s.P, c3::SIDE[pen.side].up); return true; } return on_plane(mx, my, pen.side, depth_at(pen.at, pen.at.x, pen.at.y), x, y);
}
static bool pen_seen(const c3::Lens& l, float x, float y, G::PointF& o) { return see(l, point_of(pen.at, x, y), o); }
static void pen_live() { if (pen.edit >= 0 && pen.edit < (int)wrap.d.size()) { auto d = pen.was; redo_path(d, pen.p, d.line); d.on.v = true; wrap.d[pen.edit] = d; put_old = true; again3d(); } }
static void pen_down(int mx, int my, bool twice) {
    c3::Lens l; if (!lens_of(l)) return; const auto near_ = [&](float x, float y) { G::PointF q; return pen_seen(l, x, y, q) && std::hypot(q.X - mx, q.Y - my) < S(9); }; pen.held = -1;
    if (twice && pen.edit < 0) { if (!pen.p.empty()) pen.p.pop_back(); pen_end(true); return; }
    if (pen.now >= 0 && pen.now < (int)pen.p.size()) { const auto& q = pen.p[pen.now]; if (q.hx || q.hy) { if (near_(q.x + q.hx, q.y + q.hy)) { pen.held = pen.now; pen.kind = 1; return; } if (near_(q.x - q.hx, q.y - q.hy)) { pen.held = pen.now; pen.kind = 2; return; } } }
    for (int i = 0; i < (int)pen.p.size(); ++i) if (near_(pen.p[i].x, pen.p[i].y)) {
        if (!i && pen.edit < 0 && pen.p.size() > 2) { pen.closed = true; pen_end(true); return; }
        if (twice) { auto& q = pen.p[i]; if (q.hx || q.hy) q.hx = q.hy = 0; else { const int n = (int)pen.p.size(); const auto &a = pen.p[pen.closed ? (i + n - 1) % n : max(0, i - 1)], &b = pen.p[pen.closed ? (i + 1) % n : min(n - 1, i + 1)]; q.hx = (b.x - a.x) / 6; q.hy = (b.y - a.y) / 6; } pen_live(); return; }
        pen.held = pen.now = i; pen.kind = 0; return; }
    if (pen.edit >= 0) {
        if (GetKeyState(VK_CONTROL) < 0) { int best = -1; float near2 = (float)S(14); const int n = (int)pen.p.size(); for (int i = 0; i + 1 < n + pen.closed; ++i) { std::vector<std::pair<float, float>> o; path_loop({pen.p[i], pen.p[(i + 1) % n]}, false, o); const size_t many = o.size() < 3 ? 20 : 1; for (size_t k = 0; k + 1 < o.size(); ++k) for (size_t j = 0; j < many; ++j) { const float t = (float)j / many; G::PointF q; if (pen_seen(l, o[k].first + (o[k + 1].first - o[k].first) * t, o[k].second + (o[k + 1].second - o[k].second) * t, q)) if (const float e = (float)std::hypot(q.X - mx, q.Y - my); e < near2) { near2 = e; best = i; } } } float x, y; if (best >= 0 && pen_spot(mx, my, x, y)) { pen.p.insert(pen.p.begin() + best + 1, {x, y}); pen.held = pen.now = best + 1; pen.kind = 0; pen_live(); return; } }
        pen_end(true); return; }
    float x, y; if (!pen_spot(mx, my, x, y)) { say(L"Start on the car's paint."); return; } if (shift_down() && !pen.p.empty()) { const auto& a = pen.p.back(); const float dx = x - a.x, dy = y - a.y, r = std::hypot(dx, dy), t = std::round(std::atan2(dy, dx) / .7853982f) * .7853982f; x = a.x + r * std::cos(t); y = a.y + r * std::sin(t); } pen.p.push_back({x, y}); pen.held = pen.now = (int)pen.p.size() - 1; pen.kind = 1;
}
static void pen_move(int mx, int my) {
    if (pen.held < 0) return; float x, y; if (!pen_spot(mx, my, x, y)) return; auto& q = pen.p[pen.held]; if (!pen.kind) { q.x = x; q.y = y; } else { float dx = x - q.x, dy = y - q.y; if (pen.kind == 2) { dx = -dx; dy = -dy; } if (std::hypot(dx, dy) < .008f * cam.far_ * (pen.edit < 0 ? 1 : 0)) dx = dy = 0; q.hx = dx; q.hy = dy; } if (pen.edit >= 0) pen_live(); InvalidateRect(win, nullptr, FALSE);
}
static void draw_pen(G::Graphics& g, G::RectF view) {
    c3::Lens l; if (!pen.on || pen.p.empty() || !lens_of(l)) return; g.SetClip(view); std::vector<std::pair<float, float>> o; auto pts = pen.p; float x, y; if (pen.edit < 0 && pen.held < 0 && mouse.x >= 0 && on_canvas(mouse.x, mouse.y) && pen_spot(mouse.x, mouse.y, x, y)) pts.push_back({x, y}); path_loop(pts, pen.closed, o, 14); std::vector<G::PointF> v; G::PointF q;
    for (size_t i = 0; i < o.size(); ++i) { const int n = i && std::hypot(o[i].first - o[i - 1].first, o[i].second - o[i - 1].second) > .1f ? 12 : 1; for (int k = 1; k <= n; ++k) { const float t = (float)k / n; const auto& a = o[i ? i - 1 : 0]; if (pen_seen(l, a.first + (o[i].first - a.first) * t, a.second + (o[i].second - a.second) * t, q)) v.push_back(q); } }
    if (v.size() > 1) { G::Pen a(G::Color(170, 0, 0, 0), (float)S(4)), b(BLUE, (float)S(2)); g.DrawLines(&a, v.data(), (int)v.size()); g.DrawLines(&b, v.data(), (int)v.size()); } G::SolidBrush w(G::Color(255, 255, 255, 255)), c(BLUE), e(WARM); G::Pen t(WARM, (float)(1.3 * dpi));
    if (pen.now >= 0 && pen.now < (int)pen.p.size()) { const auto& a = pen.p[pen.now]; G::PointF m, h1, h2; if ((a.hx || a.hy) && pen_seen(l, a.x, a.y, m) && pen_seen(l, a.x + a.hx, a.y + a.hy, h1) && pen_seen(l, a.x - a.hx, a.y - a.hy, h2)) { g.DrawLine(&t, h1, h2); for (auto& z : {h1, h2}) g.FillEllipse(&e, z.X - S(4), z.Y - S(4), (float)S(8), (float)S(8)); } }
    for (int i = 0; i < (int)pen.p.size(); ++i) if (pen_seen(l, pen.p[i].x, pen.p[i].y, q)) { const float a = (float)S(!i && pen.edit < 0 && pen.p.size() > 2 ? 8 : 6), b = a - (float)S(2); g.FillEllipse(&c, q.X - a, q.Y - a, 2 * a, 2 * a); g.FillEllipse(i == pen.now ? &e : &w, q.X - b, q.Y - b, 2 * b, 2 * b); } g.ResetClip();
}
static void draw_car_handles(G::Graphics& g, G::RectF view) {
    if (pen.on) { draw_pen(g, view); return; } c3::Lens l; if (!lens_of(l)) return; g.SetClip(view); sync();
    const auto frame = [&](int i, G::Color c, float w) { const auto* q = put_of(i); if (!q || q->skin || !faces_us(q->d->side)) return; std::vector<G::PointF> o; for (int h = 0; h < 4; ++h) { float x, y; corner_of(*q->d, h, x, y); G::PointF z; if (see(l, point_of(*q, x, y, false), z)) o.push_back(z); } if (o.size() == 4) { G::Pen n(c, w); g.DrawPolygon(&n, o.data(), 4); } };
    if (chover >= 0 && chover < (int)wrap.d.size() && !wrap.d[chover].on.v && cgrip < 0 && !spinning) frame(chover, G::Color(170, 255, 255, 255), (float)(1.2 * dpi));
    const bool many = picked() > 1; if (many) for (int i = 0; i < (int)wrap.d.size(); ++i) if (wrap.d[i].on.v) frame(i, G::Color(200, 255, 138, 77), (float)(1.2 * dpi));
    if (boxing) { const float x = (float)min(box0.x, mouse.x), y = (float)min(box0.y, mouse.y), w = (float)std::abs(mouse.x - box0.x), h = (float)std::abs(mouse.y - box0.y); G::SolidBrush b(G::Color(38, 255, 92, 143)); G::Pen n(BLUE, (float)(1.2 * dpi)); g.FillRectangle(&b, x, y, w, h); g.DrawRectangle(&n, x, y, w, h); }
    if (!cchosen()) { g.ResetClip(); return; } const c3::Decal it = hand(), *d = &it; const auto* p = put_of(cs); if (d->hidden || covers(*d) || !faces_us(d->side) || !p) { g.ResetClip(); return; }
    if (cgrip == 9) for (int k = 0; k < 2; ++k) if (k ? line_y.on : line_x.on) { const float v = k ? line_y.at : line_x.at; G::PointF a, b; if (see(l, k ? point_of(*p, d->x - 3, v, false) : point_of(*p, v, d->y - 2, false), a) && see(l, k ? point_of(*p, d->x + 3, v, false) : point_of(*p, v, d->y + 2, false), b)) { G::Pen q(G::Color(255, 46, 230, 214), (float)(1.4 * dpi)), q2(G::Color(60, 46, 230, 214), (float)S(5)); g.DrawLine(&q2, a, b); g.DrawLine(&q, a, b); } }
    std::vector<G::PointF> q; float c[4][2]; for (int i = 0; i < 4; ++i) corner_of(*d, i, c[i][0], c[i][1]);
    for (int i = 0; i < 4; ++i) { const float* a = c[i]; const float* b = c[(i + 1) % 4]; G::PointF o; if (see(l, point_of(*p, a[0], a[1], false), o)) q.push_back(o); (void)b; }
    if (q.size() == 4) { G::Pen o(G::Color(160, 0, 0, 0), (float)S(3)), n(BLUE, (float)(1.5 * dpi)); g.DrawPolygon(&o, q.data(), 4); g.DrawPolygon(&n, q.data(), 4);
        if (!d->locked) { G::PointF h[9]; bool ok = true; for (int i = 0; i < 9; ++i) { float x, y; corner_of(*d, i, x, y); ok = see(l, point_of(*p, x, y, false), h[i]) && ok; }
            if (ok) { g.DrawLine(&n, h[4], h[8]); G::SolidBrush w(G::Color(255, 255, 255, 255)), k(BLUE); const float a = (float)S(6), b = (float)(4 * dpi); float thin; box_seen(l, *d, *p, thin, 0, 0); for (int i = 8; i >= 0; --i) { if ((many || thin < S(46)) && i > 3 && i < 8) continue; g.FillEllipse(&k, h[i].X - a, h[i].Y - a, 2 * a, 2 * a); g.FillEllipse(i == 8 ? &k : &w, h[i].X - b, h[i].Y - b, 2 * b, 2 * b); if (i == 8) { G::Pen z(G::Color(255, 255, 255, 255), (float)(1.4 * dpi)); g.DrawArc(&z, h[i].X - b * .8f, h[i].Y - b * .8f, b * 1.6f, b * 1.6f, 0, 280); } } } } }
    g.ResetClip();
}
static const wchar_t* const SIDE_NAME[] = {L"Left side", L"Right side", L"Top", L"Front", L"Back"};
static wstring inches(double m) { const int n = (int)std::lround(m / .0254); return n >= 100 ? std::to_wstring(n / 12) + L"\u2032 " + std::to_wstring(n % 12) + L"\u2033" : std::to_wstring(n) + L"\u2033"; }
static void number(Painter& p, int i, double y) {  // the value beside a slider: click it to type it
    const G::RectF b = F(202, y - 1, 46, 24); if (numbering == i && typing) { p.box(b, DARK, 7); p.ring(b, BLUE, 7, 1.5); p.text(num_text + L"|", b, 11.5, TEXT, 1); } else if (over == C_NUM + i) p.ring(b, HOVER, 7, 1); hits.push_back({b, C_NUM + i}); p.tips_add(b, L"Type a number. Sums like 12*2 work too");
}
static double car_panel(Painter& p, double y) {
    using namespace icons; const bool h = over == C_PICK; const G::RectF b = F(24, y, 228, 40); p.box(b, h || fly == 3 ? HOVER : CARD, 11); p.icon(I_CAR, b.X + S(22), b.Y + b.Height / 2, 20, BLUE);
    p.text(car ? car_title(wrap.car) : getting ? car_title(wanted) : L"Pick a car", {b.X + S(42), b.Y, b.Width - S(74), b.Height}, 15, TEXT, 0, true); p.icon(fly == 3 ? I_CHEVRON_UP : I_CHEVRON_DOWN, b.GetRight() - S(18), b.Y + b.Height / 2, 16, DIM); hits.push_back({b, C_PICK}); p.tips_add(b, L"Pick another car"); y += 48;
    if (!car) return y; make_minis(); const int now = side_seen();
    static const int ORDER[] = {c3::LEFT, c3::RIGHT, c3::FRONT, c3::TOP, c3::BACK};
    for (int i = 0; i < 5; ++i) { const int s = ORDER[i]; const G::RectF q = i < 2 ? F(24 + i * 117, y, 111, 44) : F(24 + (i - 2) * 78, y + 50, 72, 48); const bool on = now == s && !cam_moves, hot = over == C_SIDE + s; p.box(q, on ? TINT : hot ? HOVER : CARD, 11); if (on) p.ring(q, BLUE, 11, 1.5);
        if (auto* m = mini[s].get()) p.g.DrawImage(m, G::RectF(std::round(q.X + (q.Width - m->GetWidth()) / 2), std::round(q.Y + (q.Height - m->GetHeight()) / 2), (float)m->GetWidth(), (float)m->GetHeight())); hits.push_back({q, C_SIDE + s}); p.tips_add(q, SIDE_NAME[s]); }
    y += 106; c3::Decal* d = cchosen(); if (!d) return y;
    const c3::Decal it = hand(); const bool many = picked() > 1; if (held < 7000) { v_size = std::log(max(it.w, it.h)); v_turn = it.turn; v_solid = d->solid; } const float big = max(it.w, it.h);
    p.card(y, 102); double z = y + 9; p.line_slider(C_SIZE, I_SCALING, L"Size", numbering == 0 ? L"" : inches(big), z, std::log(.03), std::log(6.), &v_size, false); number(p, 0, z); z += 31; p.line_slider(C_TURN, I_ROTATE_CW, L"Turn", numbering == 1 ? L"" : num(v_turn, L"\u00B0"), z, -180, 180, &v_turn, std::fabs(v_turn) > .5); number(p, 1, z); z += 31; p.line_slider(C_SOLID, I_DROPLET, L"See-through", numbering == 2 ? L"" : num(v_solid, L"%"), z, 0, 100, &v_solid, d->solid < 99.5); number(p, 2, z); y += 110;
    const auto row = [&](int id, int icon, int i, int r, const wchar_t* n, int kind = 0, bool can = true) { p.ib(id, icon, F(24 + i * 38.4, y + r * 40, 36, 34), n, kind, can, L"", 17, 10); };
    row(C_GUIDE, I_IMAGE, 5, 0, d->guide ? L"Only to look at: the game doesn't get it" : L"Make it a picture to look at while you work", d->guide ? Painter::ON : 0); row(C_SWAP, I_REPLACE, 5, 1, L"Put another decal in its place", swapping ? Painter::ON : 0, !many); row(C_KEEP, I_BOOKMARK, 5, 2, L"Keep this to use again (in My wraps)");
    row(C_TWIN, I_REPEAT, 0, 0, d->twin == 0 || d->twin == c3::COVER ? L"Also on the other side" : d->twin == 1 ? L"On both sides. Click to mirror the other one" : L"On both sides, mirrored. Click for this side only", d->twin && d->twin != c3::COVER ? Painter::ON : 0, d->twin != c3::COVER); row(C_FLIPX, I_FLIP_VERTICAL_2, 1, 0, L"Flip left to right", d->flip_x ? Painter::SOFT : 0); row(C_FLIPY, I_FLIP_HORIZONTAL_2, 2, 0, L"Flip upside down", d->flip_y ? Painter::SOFT : 0); row(C_QUARTER, I_ROTATE_CW, 3, 0, L"Quarter turn"); row(C_CENTER, I_ALIGN_CENTER_VERTICAL, 4, 0, d->side < 2 ? L"Middle of the car" : L"Center it");
    row(C_ALL, I_LINK, 0, 1, d->all ? L"Also covers mirrors and spoilers" : L"Stays on the bodywork. Click to cover mirrors and spoilers too", d->all ? Painter::ON : 0, d->twin != c3::COVER); row(C_UP, I_BRING_TO_FRONT, 1, 1, L"Move up a layer", 0, cs + 1 < (int)wrap.d.size()); row(C_DOWN, I_SEND_TO_BACK, 2, 1, L"Move down a layer", 0, cs > 0); row(C_COPY, I_COPY, 3, 1, L"Copy it (Ctrl+D)", 0, wrap.d.size() < MOST_DECALS); row(C_DEL, I_TRASH_2, 4, 1, L"Remove it (Delete)", Painter::DANGER);
    int grouped = 0; for (auto& q : wrap.d) grouped += q.on.v && q.group; row(C_COLOR, I_PALETTE, 0, 2, L"Color", d->inked ? Painter::SOFT : 0); row(C_CUT, I_SCISSORS_LINE_DASHED, 1, 2, d->cut ? L"It cuts a hole into what is under it" : L"Cut a hole with it", d->cut ? Painter::ON : 0); row(C_GROUP, I_MERGE, 2, 2, grouped ? L"Take the group apart (Ctrl+G)" : L"Keep them together (Ctrl+G)", grouped ? Painter::ON : 0, many || grouped); if (!many) row(C_COVER, I_CAR, 3, 2, d->twin == c3::COVER ? L"It covers the whole car. Click to make it one decal again" : L"Cover the whole car with it, as a pattern", d->twin == c3::COVER ? Painter::ON : 0); if (!many) row(C_GLASS, I_CAR_WINDOW, 4, 2, d->glass ? L"It goes over the windows too. Click to keep it on the paint" : L"Put it over the windows too", d->glass ? Painter::ON : 0); else row(C_SPREAD_X, I_MOVE_HORIZONTAL, 3, 2, L"Same space between them, left to right", 0, picked() > 2); if (many) row(C_SPREAD_Y, I_MOVE_VERTICAL, 4, 2, L"Same space between them, top to bottom", 0, picked() > 2); y += 120;
    if (!many && d->shape == layers::WORDS) { p.field(C_TEXT, d->text, F(24, y, 186, 32), typing && texting, L"Text", false); p.ib(C_FONT, I_TYPE, F(215, y, 37, 32), L"Font", fly == 2 ? Painter::ON : 0, true, L"", 17, 10); y += 36; }
    if (!many && d->shape == PATH) { p.ib(C_POINTS, I_SPLINE, F(24, y, d->line > 0 ? 36 : 228, 32), L"Change its points", pen.on ? Painter::ON : 0, true, d->line > 0 ? L"" : L"Points", 17, 10); if (d->line > 0) { if (held != C_THICK) v_line = std::log(d->line); wchar_t t[24]; swprintf(t, 24, L"%.1f\u2033", d->line / .0254); const G::RectF r = F(68, y + 5, 134, 22); p.box({r.X, r.Y + S(9), r.Width, (float)S(4)}, G::Color(255, 48, 56, 75), 2); const float f = (float)((v_line - std::log(.004)) / (std::log(.6) - std::log(.004))), x = r.X + S(7) + (r.Width - S(14)) * std::clamp(f, 0.f, 1.f); p.box({r.X, r.Y + S(9), x - r.X, (float)S(4)}, BLUE, 2); G::SolidBrush w(G::Color(255, 255, 255, 255)); p.g.FillEllipse(&w, x - S(6), r.Y + S(5), (float)S(13), (float)S(13)); hits.push_back({r, C_THICK, std::log(.004), std::log(.6), &v_line}); p.tips_add(r, L"How thick the line is"); p.text(t, F(204, y + 5, 46, 22), 11.5, DIM, 2); } y += 36; }
    return y;
}
static void car_layers(Painter& p, G::RectF view) {
    using namespace icons; const double W = cw / dpi, x = W - 220; p.box({(float)S(x), view.Y, (float)S(208), view.Height}, PANEL, 14); p.icon(I_LAYERS, S(x + 20), S(72), 16, BLUE); p.text(L"On the car", F(x + 36, 62, 120, 20), 13, TEXT, 0, true);
    const double top = 90, room = view.GetBottom() / dpi - top - 46; const int n = (int)wrap.d.size(), show = max(1, (int)(room / ROW)); row_c = std::clamp(row_c, 0, max(0, n - show)); rows_r = F(x + 8, top, 192, show * ROW);
    if (n > show) p.text(std::to_wstring(row_c + 1) + L" - " + std::to_wstring(min(n, row_c + show)) + L" of " + std::to_wstring(n), F(x + 100, 62, 98, 20), 11.5, DIM, 2);
    if (!n) { p.icon(I_STICKER, S(x + 104), S(top + 60), 34, G::Color(255, 74, 84, 104), 1.6); p.text(L"No decals yet", F(x + 8, top + 86, 192, 20), 12.5, DIM, 1); }
    for (int k = 0; k < show && row_c + k < n; ++k) {
        const int i = n - 1 - (row_c + k); auto& d = wrap.d[i]; const G::RectF b = F(x + 8, top + k * ROW, 192, ROW - 5); const bool on = d.on.v;
        if (on) for (int q = 3; q >= 1; --q) p.box({b.X - q * S(1.5), b.Y - q * S(1.5), b.Width + 2 * q * S(1.5), b.Height + 2 * q * S(1.5)}, G::Color(18, 255, 70, 140), 11 + q * 1.5);
        p.box(b, on ? TINT : over == C_ROW + i ? HOVER : CARD, 11); if (on) p.ring(b, BLUE, 11, 1.5); const G::RectF t(b.X + S(6), b.Y + S(5), (float)S(44), b.Height - S(10)); p.box(t, G::Color(255, 52, 60, 78), 7);
        if (d.cut) p.box(t, DARK, 7); if (d.group) p.box({b.X - S(1), b.Y + S(9), (float)S(3), b.Height - S(18)}, WARM, 1.5);
        if (auto* s = small_of(*d.img)) { const float z = min((t.Width - S(6)) / s->GetWidth(), (t.Height - S(6)) / s->GetHeight()); const G::RectF at = G::RectF(t.X + (t.Width - s->GetWidth() * z) / 2, t.Y + (t.Height - s->GetHeight() * z) / 2, s->GetWidth() * z, s->GetHeight() * z); if (d.inked) { G::ColorMatrix m = {{{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 1, 0}, {d.ink[0], d.ink[1], d.ink[2], 0, 1}}}; G::ImageAttributes a; a.SetColorMatrix(&m); p.g.DrawImage(s, at, 0, 0, (float)s->GetWidth(), (float)s->GetHeight(), G::UnitPixel, &a); } else p.g.DrawImage(s, at); if (d.hidden) p.box(t, G::Color(170, 37, 44, 61), 7); }
        hits.push_back({b, C_ROW + i}); p.text(d.title, {b.X + S(57), b.Y + S(5), b.Width - S(111), b.Height / 2 - S(2)}, 12.5, d.hidden ? DIM : TEXT, 0, on); p.text(d.guide ? L"Only to look at" : d.cut ? L"Cuts a hole" : d.twin == c3::COVER ? L"Whole car" : d.twin && d.side < 2 ? L"Both sides" : SIDE_NAME[d.side], {b.X + S(57), b.Y + b.Height / 2 - S(1), b.Width - S(111), b.Height / 2 - S(3)}, 10.5, DIM);
        const G::RectF e(b.GetRight() - S(50), b.Y, (float)S(24), b.Height), o(b.GetRight() - S(26), b.Y, (float)S(24), b.Height);
        p.icon(d.hidden ? I_EYE_OFF : I_EYE, e, 15, over == C_EYE + i ? TEXT : d.hidden ? G::Color(255, 95, 105, 126) : DIM); hits.push_back({e, C_EYE + i}); p.tips_add(e, d.hidden ? L"Show" : L"Hide"); p.icon(d.locked ? I_LOCK : I_LOCK_OPEN, o, 14, over == C_LOCK + i ? TEXT : d.locked ? BLUE : G::Color(255, 95, 105, 126)); hits.push_back({o, C_LOCK + i}); p.tips_add(o, d.locked ? L"Unlock" : L"Lock: it can't be moved");
    }
    { static const int I[] = {I_ALIGN_START_VERTICAL, I_ALIGN_CENTER_VERTICAL, I_ALIGN_END_VERTICAL, I_ALIGN_START_HORIZONTAL, I_ALIGN_CENTER_HORIZONTAL, I_ALIGN_END_HORIZONTAL}; static const wchar_t* N[] = {L"Line up left edges", L"Line up centers", L"Line up right edges", L"Line up tops", L"Line up middles", L"Line up bottoms"}; const double y = view.GetBottom() / dpi - 38, e = 27.7;
      for (int i = 0; i < 6; ++i) p.ib(B_LINE_UP + i, I[i], F(x + 8 + i * e, y, e - 3, 27), N[i], 0, picked() > 1, L"", 15, 8); p.ib(B_MAGNET, I_MAGNET, F(x + 8 + 6 * e, y, e - 3, 27), magnet ? L"Snapping is on (hold Alt to move freely)" : L"Snapping is off", magnet ? Painter::ON : 0, true, L"", 15, 8); }
    if (row_c_held >= 0 && row_c_to >= 0) { const float y = (float)S(top + (n - row_c_to - row_c) * ROW - 2.5); p.box({(float)S(x + 8), y - S(1), (float)S(192), (float)S(2.5)}, BLUE, 1); }
}
static std::vector<std::string>& cars_found() {
    static std::vector<std::string> o; static wstring of = L"?"; static bool any = false; if (any && of == search) return o; any = true; of = search; o.clear(); static const auto all = [] { auto v = car_names(); std::sort(v.begin(), v.end()); return v; }(); wstring k; for (wchar_t c : low(search)) if (c != L' ') k += c;
    for (int pass = 0; pass < 2; ++pass) for (auto& n : all) if (const size_t at = wide(n).find(k); at != wstring::npos && (at == 0) == (pass == 0)) o.push_back(n); list_from = 0; return o;
}
static void car_lists(Painter& p, G::RectF view) {
    using namespace icons; if (fly == 1 || fly == 2) { draw_list(p, view); if (fly == 1) { const G::RectF b(fly_r.X, fly_r.GetBottom() + S(8), fly_r.Width, (float)S(56)); p.box({b.X + S(2), b.Y + S(4), b.Width, b.Height}, G::Color(110, 0, 0, 0), 12); p.box(b, PANEL, 10); p.ring(b, HOVER, 10, 1); hits.push_back({b, B_NOTHING}); const float w = (b.Width - S(30)) / 2; p.ib(C_PEN, I_PENCIL, {b.X + S(10), b.Y + S(10), w, (float)S(36)}, L"Draw a shape of your own, point by point", Painter::ON, true, L"Draw a shape", 17, 11); p.ib(C_LINE, I_SPLINE, {b.X + S(20) + w, b.Y + S(10), w, (float)S(36)}, L"Draw a stripe along the car", Painter::ON, true, L"Draw a line", 17, 11); fly_r.Height += S(64); } return; }
    if (fly < 3 || fly > 6) return; const auto frame = [&](double w, double h) { fly_r = {view.X + S(8), view.Y + S(8), (float)S(w), (float)S(h)}; p.box({fly_r.X + S(2), fly_r.Y + S(4), fly_r.Width, fly_r.Height}, G::Color(110, 0, 0, 0), 14); p.box(fly_r, PANEL, 13); p.ring(fly_r, HOVER, 13, 1); hits.push_back({fly_r, B_NOTHING}); };
    if (fly == 6) {
        static const wchar_t* K[][2] = {{L"1 to 5", L"Left, right, top, front, back"}, {L"Ctrl+0", L"See all of the car"}, {L"U", L"Lay the paint job flat"}, {L"Drag / right mouse", L"Turn the car"}, {L"Middle mouse", L"Move the view"}, {L"Shift+drag", L"Pick all in a box"}, {L"Shift+click", L"Pick one more"}, {L"Ctrl+Alt+click", L"Pick one out of a group"}, {L"Alt+drag", L"Drag off a copy"}, {L"Ctrl+A, G", L"Pick all, keep together"}, {L"Ctrl+C, X, V, D", L"Copy, cut, paste, copy it"}, {L"Arrows", L"Move a little, Shift for more"}, {L"Tab", L"Flip, Shift+Tab upside down"}, {L"Shift", L"Straight line, steps of 15\u00B0"}, {L"Alt while moving", L"No snapping"}, {L"Ctrl+Z, Y, S", L"Undo, redo, save"}};
        const int n = (int)std::size(K); frame(400, 50 + n * 27); p.text(L"SHORTCUTS", {fly_r.X + S(16), fly_r.Y + S(12), (float)S(200), (float)S(20)}, 11, DIM); for (int i = 0; i < n; ++i) { const float y = fly_r.Y + S(40 + i * 27); p.box({fly_r.X + S(12), y, (float)S(134), (float)S(23)}, BOX, 7); p.text(K[i][0], {fly_r.X + S(12), y, (float)S(134), (float)S(23)}, 11.5, TEXT, 1, true); p.text(K[i][1], {fly_r.X + S(158), y, (float)S(234), (float)S(23)}, 12.5, DIM); } return;
    }
    if (fly == 3) {
        const double cell = 126, rh = 32; list_cols = std::clamp((int)((view.Width / dpi - 16 - 28) / cell), 2, 5); list_rows = max(4, (int)((view.Height / dpi - 16 - 62) / rh)); frame(list_cols * cell + 28, 62 + list_rows * rh);
        const bool some = car && !wrap.d.empty(); const G::RectF s(fly_r.X + S(12), fly_r.Y + S(12), fly_r.Width - S(some ? 200 : 24), (float)S(34)); if (some) p.ib(C_BRING, I_STICKER, {fly_r.GetRight() - S(178), fly_r.Y + S(12), (float)S(166), (float)S(34)}, L"Put the decals of this car on the one you pick", bring ? Painter::ON : 0, true, L"Bring decals along", 16, 10); p.field(C_SEARCH, search, s, typing && searching, L"Search", false); auto& all = cars_found(); const int rows = ((int)all.size() + list_cols - 1) / list_cols; list_from = std::clamp(list_from, 0, max(0, rows - list_rows)); std::error_code e;
        for (int r = 0; r < list_rows; ++r) for (int c = 0; c < list_cols; ++c) { const size_t i = (size_t)(list_from + r) * list_cols + c; if (i >= all.size()) break; const G::RectF b(fly_r.X + S(12 + c * cell), fly_r.Y + S(54 + r * rh), (float)S(cell - 4), (float)S(rh - 4)); const bool on = all[i] == wrap.car && car; if (on) p.box(b, TINT, 8); else if (over == C_LIST + (int)i) p.box(b, HOVER, 8); p.text(car_title(all[i]), {b.X + S(9), b.Y, b.Width - S(12), b.Height}, 13, on ? BLUE : TEXT, 0, on); hits.push_back({b, C_LIST + (int)i}); }
        if (rows > list_rows) { const float t = fly_r.Y + S(56), len = (float)S(list_rows * rh - 8); p.box({fly_r.GetRight() - S(9), t, (float)S(4), len}, BOX, 2); p.box({fly_r.GetRight() - S(9), t + len * list_from / rows, (float)S(4), max(len * list_rows / rows, (float)S(16))}, DIM, 2); }
        if (all.empty()) p.text(L"No car is called that.", {fly_r.X, fly_r.Y + S(70), fly_r.Width, (float)S(24)}, 13, DIM, 1);
    } else if (fly == 5) {
        frame(292, 164); p.text(L"COLOR", {fly_r.X + S(16), fly_r.Y + S(12), (float)S(120), (float)S(20)}, 11, DIM); const c3::Decal* d = cchosen();
        for (int i = 0; i < 15; ++i) { const Rgb c = COLORS[i]; const G::RectF b(fly_r.X + S(14 + i % 8 * 33.5), fly_r.Y + S(38 + i / 8 * 33.5), (float)S(28), (float)S(28)); const bool on = d && d->inked && std::fabs(d->ink[0] * 255 - c.r) + std::fabs(d->ink[1] * 255 - c.g) + std::fabs(d->ink[2] * 255 - c.b) < 3; p.box(b, G::Color(255, c.r, c.g, c.b), 8); p.ring(b, on ? BLUE : over == C_INK + i ? TEXT : G::Color(255, 70, 80, 100), 8, on ? 2.5 : 1); hits.push_back({b, C_INK + i}); }
        const G::RectF b(fly_r.X + S(14 + 7 * 33.5), fly_r.Y + S(38 + 33.5), (float)S(28), (float)S(28)); p.ib(C_INK_OWN, I_PLUS, b, L"Any color", 0, true, L"", 15, 8);
        p.ib(C_PIPETTE, I_CROSSHAIR, {fly_r.X + S(14), fly_r.Y + S(114), (float)S(128), (float)S(34)}, L"Click a color on the car", piping ? Painter::ON : 0, true, L"Pick from car", 16, 10); p.ib(C_INK_OFF, I_IMAGE, {fly_r.X + S(150), fly_r.Y + S(114), (float)S(128), (float)S(34)}, L"The colors it was made with", 0, d && d->inked && d->shape < 0, L"Own colors", 16, 10);
    } else {
        const double rh = 40; list_rows = std::clamp((int)saved.size(), 1, max(4, (int)((view.Height / dpi - 60) / rh))); frame(340, 50 + list_rows * rh); p.text(L"MY WRAPS AND SETS", {fly_r.X + S(16), fly_r.Y + S(12), (float)S(200), (float)S(20)}, 11, DIM); wraps_from = std::clamp(wraps_from, 0, max(0, (int)saved.size() - list_rows));
        if (saved.empty()) p.text(L"Wraps you make show up here.", {fly_r.X + S(16), fly_r.Y + S(40), (float)S(300), (float)S(30)}, 13, DIM);
        for (int r = 0; r < list_rows && wraps_from + r < (int)saved.size(); ++r) { const int i = wraps_from + r; const auto& s = saved[i]; const G::RectF b(fly_r.X + S(10), fly_r.Y + S(40 + r * rh), fly_r.Width - S(20), (float)S(rh - 5)); const bool on = !s.set && s.car == wrap.car && low(s.name) == low(wrap.name); p.box(b, on ? TINT : over == C_WRAP + i ? HOVER : CARD, 9); p.text(s.name, {b.X + S(12), b.Y, b.Width - S(150), b.Height}, 13, TEXT, 0, true); p.text(s.set ? L"Set" : car_title(s.car), {b.GetRight() - S(140), b.Y, (float)S(100), b.Height}, 12, DIM, 2); hits.push_back({b, C_WRAP + i}); const G::RectF q(b.GetRight() - S(34), b.Y, (float)S(30), b.Height); p.icon(I_TRASH_2, q, 14, over == C_WRAP_X + i ? RED : DIM); hits.push_back({q, C_WRAP_X + i}); p.tips_add(q, s.set ? L"Remove this set" : L"Remove this wrap"); }
    }
}

// ---- doing things ----
static void car_recover(); static void car_stop_typing();
static void to_car_side(bool on) { if (pen.on) pen_end(true); swapping = piping = false;
    if (on == car_on) return; if (typing) stop_typing(); searching = false; fly = 0; car_on = on; if (paint < 1 && on) paint = 2; status_color = DIM;
    if (on) { list_wraps(); if (!car && !getting) { fly = 3; search.clear(); searching = typing = true; caret = 0; say(L"Pick the car you want to put decals on."); } else say(L"Drag a decal from below onto the car. Drag next to a decal to turn the car, scroll to come closer."); car_recover(); } else say(pic.empty() ? L"Drop a picture to make a new decal, or click one below to change it." : L""); if (fitted) fit(); InvalidateRect(win, nullptr, FALSE);
}
static bool any_color(Rgb& c); static void car_line_up(int how);
static bool put_on(int thumb, c3::Decal& d) {
    if (thumb < 0 || thumb >= (int)thumbs.size() || !car) return false; if ((int)wrap.d.size() >= MOST_DECALS) { say(L"200 decals is the most one car can have.", RED); return false; }
    std::vector<uint8_t> f; if (!slurp(thumbs[thumb].file, f) || !(d.img = image_of(f))) { say(L"That decal couldn't be opened.", RED); return false; } d.title = thumbs[thumb].file.stem().wstring(); const float k = d.img->shape(); d.w = k > 1 ? .8f : .8f * k; d.h = d.w / k; return true;
}
static void upright(c3::Decal& d) { if (d.side == c3::TOP) { const float t = cam.turn - 90; d.turn = std::remainder(std::round(-t / 90) * 90, 360.f); if (d.turn == -180) d.turn = 180; } }  // the way the viewer looks at it
static bool draw_shape(c3::Decal& d, bool words_changed = false) {  // makes the picture of a shape or text. Its height stays when the words change
    Layer l; l.kind = d.shape; l.fill = {255, 255, 255}; l.text = d.text.empty() ? L" " : d.text; l.font = d.font; l.bold = d.bold; l.italic = d.italic; double a = 1; if (d.shape == layers::WORDS) { const auto& o = layers::outline(l); a = std::max(o.w, 1e-3) / std::max(o.h, 1e-3); } else a = layers::shape_aspect(d.shape);
    const double k = a > 1 ? 1200 : 700; l.w = a > 1 ? k : k * a; l.h = a > 1 ? k / a : k; const int w = max(8, (int)std::ceil(l.w) + 8), h = max(8, (int)std::ceil(l.h) + 8); l.x = w / 2.; l.y = h / 2.; if (w > 8000 || h > 8000) return false;
    std::vector<uint8_t> px((size_t)w * h * 4); { G::Bitmap b(w, h, w * 4, PixelFormat32bppARGB, px.data()); G::Graphics g(&b); g.SetSmoothingMode(G::SmoothingModeAntiAlias); g.SetPixelOffsetMode(G::PixelOffsetModeHalf); layers::draw(g, l, {}); } for (size_t i = 0; i < px.size(); i += 4) std::swap(px[i], px[i + 2]);
    bool any = false; for (size_t i = 3; i < px.size() && !any; i += 4) any = px[i] > 8; if (!any) px[((size_t)(h / 2) * w + w / 2) * 4 + 3] = 9;
    auto im = image_of(encode(px, w, h)); if (!im) return false; d.img = im; if (words_changed) d.w = std::clamp(d.h * im->shape(), .01f, 30.f); return true;
}
static void put_in_middle(c3::Decal d);
static void add_shape(int kind) {
    if (!car) return; if ((int)wrap.d.size() >= MOST_DECALS) { say(L"200 decals is the most one car can have.", RED); return; } layers::load_fonts(); c3::Decal d; d.shape = kind; d.inked = true; d.ink = {last_ink.r / 255.f, last_ink.g / 255.f, last_ink.b / 255.f}; if (kind == layers::WORDS) { d.text = L"Your Text"; d.font = last_font; d.title = L"Text"; } else d.title = layers::shape_name(kind);
    if (!draw_shape(d)) return; const float k = d.img->shape(); d.h = kind == layers::WORDS ? .22f : k > 1 ? .5f / k : .5f; d.w = d.h * k; put_in_middle(d); if (kind == layers::WORDS) { searching = false; numbering = -1; texting = typing = fresh = true; caret = d.text.size(); say(L"Type your text."); }
}
static void redraw_words() { if (auto* d = cchosen(); d && d->shape == layers::WORDS) { draw_shape(*d, true); put_old = true; again3d(); } }
static double sum(const wchar_t*& p); static double times(const wchar_t*& p) {
    const auto one = [&](auto& self) -> double { while (*p == L' ') ++p; if (*p == L'-') { ++p; return -self(self); } if (*p == L'(') { ++p; const double v = sum(p); if (*p == L')') ++p; return v; } wchar_t* e; if (!((*p >= L'0' && *p <= L'9') || *p == L'.')) return NAN; const double v = wcstod(p, &e); p = e; return v; };
    double v = one(one); for (;;) { while (*p == L' ') ++p; if (*p == L'*') { ++p; v *= one(one); } else if (*p == L'/') { ++p; v /= one(one); } else return v; }
}
static double sum(const wchar_t*& p) { double v = times(p); for (;;) { while (*p == L' ') ++p; if (*p == L'+') { ++p; v += times(p); } else if (*p == L'-') { ++p; v -= times(p); } else return v; } }
static void set_value(int which, double v) {  // of all that is chosen: 0 size in meters, 1 turn, 2 how solid
    const c3::Decal was = hand(); c3::Decal now = was; const bool many = picked() > 1; const auto& before = held >= 7000 ? cs_was : wrap.d; const std::vector<c3::Decal> b4 = before; if (which == 2) { all_picked([&](auto& d) { d.solid = (float)std::clamp(v, 0., 100.); }); return; }
    if (which == 0) { const float k = (float)std::clamp(v, .015, 30.) / std::max(was.w, was.h); now.w *= k; now.h *= k; } else now.turn = (float)std::remainder(v, 360.); if (many) take_hand(was, now, wrap.d.size() == b4.size() ? std::vector<c3::Decal>(wrap.d) : b4); else { wrap.d[cs].w = now.w; wrap.d[cs].h = now.h; wrap.d[cs].turn = now.turn; }
}
static void car_stop_typing() {
    if (texting) { texting = false; if (auto* d = cchosen(); d && d->text.find_first_not_of(L' ') == wstring::npos) { d->text = L"Text"; redraw_words(); } fresh = false; c_commit(); }
    if (numbering >= 0) { const int n = numbering; numbering = -1; const wchar_t* p = num_text.c_str(); if (num_text.empty() || !cchosen()) return; const double v = sum(p); if (!std::isfinite(v)) { say(L"That isn't a number.", RED); return; } c_edit([&] { set_value(n, n == 0 ? v * .0254 : v); }); }
    searching = false;
}
static void add_to_middle(int thumb) { c3::Decal d; if (put_on(thumb, d)) put_in_middle(d); }
static void put_in_middle(c3::Decal d) {
    // Where there is the most room for it: bodywork that looks our way, near the middle of the view and near us.
    const RECT r = canvas(); c3::Lens l; const int seen = side_seen(); float most = -1e9f; Spot at; int side = seen; const bool eye = lens_of(l); const float ca = std::cos(cam.tilt * 3.14159265f / 180), ta = cam.turn * 3.14159265f / 180; const c3::F3 back{std::cos(ta) * ca, std::sin(ta) * ca, 0};  // the end of the car that is nearer to us counts for more
    if (eye) for (int j = 2; j < 22; ++j) for (int i = 2; i < 30; ++i) {
        const float u = i / 32.f - .5f, v = j / 24.f - .5f; const Spot s = under(r.left + (int)((u + .5f) * (r.right - r.left)), r.top + (int)((v + .5f) * (r.bottom - r.top))); if (!s.hit || !s.painted || s.away) continue;
        int k = seen; float g = c3::dot(s.N, c3::SIDE[seen].out) + .12f; for (int n = 0; n < c3::SIDES; ++n) if (const float q = c3::dot(s.N, c3::SIDE[n].out); q > g) { g = q; k = n; } if (g < .6f) continue;
        const auto& q = c3::SIDE[k]; int room = 0; for (int n = 0; n < 9; ++n) { const c3::F3 p = s.P + q.right * ((n % 3 - 1) * .45f * d.w) + q.up * ((n / 3 - 1) * .45f * d.h); G::PointF z; if (!see(l, p, z)) continue; const Spot t = under((int)z.X, (int)z.Y); if (t.hit && t.painted && std::fabs(c3::dot(t.P - s.P, q.out)) < .12f && c3::dot(t.N, q.out) > .45f) ++room; }
        const c3::F3 to = l.eye - s.P; const float far_ = std::sqrt(c3::dot(to, to)), score = room / 9.f * 1.4f + c3::dot(s.N, to) / far_ - 1.1f * std::hypot(u, v) - .1f * far_ + .4f * (s.P.x * back.x + s.P.y * back.y); if (score > most) { most = score; at = s; side = k; }
    }
    d.side = side; if (at.hit) { d.x = c3::dot(at.P, c3::SIDE[side].right); d.y = c3::dot(at.P, c3::SIDE[side].up); if (side >= c3::TOP && std::fabs(d.x) < .3f) d.x = 0; } else { d.x = 0; d.y = side == c3::TOP ? -car->m.hi.y * .6f : 0; } upright(d);
    c_snap(); pick(-1); wrap.d.push_back(d); cs = (int)wrap.d.size() - 1; put_old = true; if (d.shape != layers::WORDS) c_commit(); else again3d(); say(L"Drag it where you want it. Corners resize, sides stretch, the dot above turns it.");
}
static void take_side(int i, bool copy) { if (copy) { const int t = wrap.d[i].twin; wrap.d[i] = c3::other(wrap.d[i]); wrap.d[i].twin = t; put_old = true; } }  // the one on the other side was clicked: that is the one in hand now
static void c_move(int mx, int my) {
    c3::Decal d = cgrip_was; const auto* pl = put_of(cs); const bool many = picked() > 1; line_x.on = line_y.on = false;
    if (cgrip == 9 && covers(d)) { float x, y; if (!on_skin(mx, my, x, y)) return; d.x = x - cgx; d.y = y - cgy; }
    else if (cgrip == 9) {
        const Spot s = under(mx, my); float x, y; bool ok = false; int side = wrap.d[cs].side;
        if (s.hit && s.painted) {
            float f = c3::dot(s.N, c3::SIDE[side].out); if (f < .38f && !many) { int to = side; float most = std::max(f, .55f); for (int i = 0; i < c3::SIDES; ++i) if (const float g = c3::dot(s.N, c3::SIDE[i].out); g > most) { most = g; to = i; } if (to != side) { side = to; cgx = cgy = 0; d.side = side; d.turn = 0; upright(d); cgrip_was = d; f = most; } }
            if (f > .15f) { x = c3::dot(s.P, c3::SIDE[side].right); y = c3::dot(s.P, c3::SIDE[side].up); ok = true; }
        }
        if (!ok) ok = on_plane(mx, my, side, pl ? depth_at(*pl, pl->x, pl->y) : .8f, x, y); if (!ok) return;
        d.side = side; d.x = x - cgx; d.y = y - cgy; if (shift_down()) { if (std::fabs(d.x - cgrip_was.x) > std::fabs(d.y - cgrip_was.y)) d.y = cgrip_was.y; else d.x = cgrip_was.x; }
        if (magnet && GetKeyState(VK_MENU) >= 0) {
            float a, b; reach_of(d, a, b); std::vector<float> to[2]; if (side >= c3::TOP) to[0].push_back(0); for (auto& o : wrap.d) { c3::Decal q; if (o.on.v || o.hidden || !seen_from(o, side, q)) continue; if (o.side != side && !o.twin) continue; float u, v; reach_of(q, u, v); for (float k : {-1.f, 0.f, 1.f}) { to[0].push_back(q.x + u * k); to[1].push_back(q.y + v * k); } }
            for (int k = 0; k < 2; ++k) { float best = .0045f * cam.far_, by = 0, where = 0; bool got = false; for (float m : {0.f, -1.f, 1.f}) for (float t : to[k]) { const float mine = (k ? d.y : d.x) + (k ? b : a) * m; if (std::fabs(t - mine) < best - 1e-6f) { best = std::fabs(t - mine); by = t - mine; where = t; got = true; } } if (got) { (k ? d.y : d.x) += by; (k ? line_y.on : line_x.on) = true; (k ? line_y.at : line_x.at) = where; } }
        }
    } else {
        float x, y; if (!pl || !on_plane(mx, my, d.side, cgrip_was.w > 0 ? depth_at(*pl, cgrip_was.x, cgrip_was.y) : 0, x, y)) return;
        const auto to_own = [&](float X, float Y, float& a, float& b) { const float t = d.turn * 3.14159265f / 180, c = std::cos(t), n = std::sin(t); a = X * c - Y * n; b = -(X * n + Y * c); };
        if (cgrip == 8) { float t = d.turn + (float)((std::atan2(cgy - d.y, cgx - d.x) - std::atan2(y - d.y, x - d.x)) * 180 / 3.14159265); if (shift_down()) t = std::round(t / 15) * 15; else if (std::fabs(t - std::round(t / 45) * 45) < 2.5f) t = std::round(t / 45) * 45; d.turn = std::remainder(t, 360.f); }
        else {
            const int o = cgrip < 4 ? (cgrip + 2) % 4 : 4 + (cgrip - 2) % 4; float ox_, oy_, hx, hy; corner_of(d, o, ox_, oy_); corner_of(d, cgrip, hx, hy); float ax, ay, bx, by; to_own(hx - ox_, hy - oy_, ax, ay); to_own(hx - ox_ + x - cgx, hy - oy_ + y - cgy, bx, by);
            const float k = (ax * bx + ay * by) / std::max(ax * ax + ay * ay, 1e-9f); float rx = 1, ry = 1; if (cgrip < 4 && shift_down()) { rx = bx / ax; ry = by / ay; } else if (cgrip < 4) rx = ry = k; else if (cgrip & 1) rx = k; else ry = k;
            const float least = .015f; rx = std::clamp(rx, std::min(1.f, least / d.w), 30 / d.w); ry = std::clamp(ry, std::min(1.f, least / d.h), 30 / d.h); if (cgrip < 4 && !shift_down()) rx = ry = std::max(rx, ry); d.w *= rx; d.h *= ry; float nx, ny; corner_of(d, o, nx, ny); d.x += ox_ - nx; d.y += oy_ - ny;
        }
    }
    if (many) { cbox_now = d; take_hand(cgrip_was, d, cs_was); } else { d.on.v = true; wrap.d[cs] = d; } again3d();
}
static bool c_grab(int mx, int my) {  // from here on it moves with the mouse
    const int g0 = cgrip; cgrip = -1; const c3::Decal d = hand(); cgrip = g0; const Spot s = under(mx, my); float x, y; if (covers(d) && cgrip == 9) { if (!on_skin(mx, my, x, y)) return false; } else if (s.hit && s.painted && c3::dot(s.N, c3::SIDE[d.side].out) > .15f && cgrip == 9) { x = c3::dot(s.P, c3::SIDE[d.side].right); y = c3::dot(s.P, c3::SIDE[d.side].up); } else { const auto* p = put_of(cs); if (!on_plane(mx, my, d.side, p ? depth_at(*p, p->x, p->y) : .8f, x, y)) return false; }
    if (cgrip == 9) { cgx = x - d.x; cgy = y - d.y; } else { cgx = x; cgy = y; } cgrip_was = cbox_now = d; return true;
}
// ---- for the game ----
// Each saved wrap becomes two pictures in mods\\textures and a line in scripts\\vice_wraps\\wraps.txt.
struct Made { std::string id, stamp, line; };
static fs::path wrap_list_file(const fs::path& root) { return root / L"scripts" / L"vice_wraps" / L"wraps.txt"; }
static std::string stamp_of(const fs::path& f) { std::error_code e, e2; const auto n = fs::file_size(f, e); const auto t = fs::last_write_time(f, e2); char o[60]; snprintf(o, sizeof o, "18-%llx-%llx", (unsigned long long)n, (unsigned long long)t.time_since_epoch().count()); return e || e2 ? "" : o; }
static std::string id_of(const fs::path& f) { uint32_t h = 2166136261u; for (wchar_t c : low(f.stem().wstring())) h = (h ^ (uint32_t)c) * 16777619u; char o[12]; snprintf(o, sizeof o, "%07x", h >> 4); return o; }
static std::vector<Made> made_wraps(const fs::path& root) {
    std::vector<Made> o; std::ifstream f(wrap_list_file(root), std::ios::binary); std::string l; while (std::getline(f, l)) { while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); const auto get = [&](const char* k) { const size_t a = l.find(std::string(k) + " = \""); if (a == std::string::npos) return std::string(); const size_t b = l.find('"', a) + 1; return l.substr(b, l.find('"', b) - b); }; Made m{get("id"), get("stamp"), l}; if (!m.id.empty()) o.push_back(m); } return o;
}
static std::vector<fs::path> wrap_files() { std::vector<fs::path> v; std::error_code e; for (auto& f : fs::directory_iterator(wraps_folder(), e)) if (low(f.path().extension().wstring()) == L".vww") v.push_back(f.path()); std::sort(v.begin(), v.end()); return v; }
static fs::path picture_file(const fs::path& root, const std::string& id, char k) { return root / L"mods" / L"textures" / ("vwrap_" + id + "_" + k + ".dgtex"); }
// The small picture of a car in the game's menu.
static fs::path menu_picture(const fs::path& root, const std::string& n) { return root / L"scripts" / L"vice_wraps" / ("wrap_" + n + ".png"); }
static void make_menu_picture(const fs::path& to, const c3::Car& c, const std::vector<c3::Placed>& put, Rgb paint_) {
    constexpr int W = 354, H = 156, M = 3; c3::Look k; const float v[3] = {paint_.r / 255.f, paint_.g / 255.f, paint_.b / 255.f}; for (int i = 0; i < 3; ++i) k.paint[i] = std::pow(v[i], 2.2f) * .92f + .004f; k.clear = true;
    c3::Camera cam_; cam_.turn = 150; cam_.tilt = 13; cam_.fov = 22; cam_.at = (c.m.lo + c.m.hi) * .5f; cam_.at.z -= .06f; cam_.far_ = (c.m.hi.y - c.m.lo.y) * 2;
    for (int n = 0; n < 14; ++n) { const auto l = c3::lens(cam_, W, H); float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (size_t i = 0; i < c.m.P.size(); i += 7) { float x, y; if (!c3::project(l, c.m.P[i], x, y)) continue; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } if (x1 <= x0) return; const float most = std::max((x1 - x0) / (W - 6.f), (y1 - y0) / (H - 6.f)); cam_.at = cam_.at + l.r * (((x0 + x1) / 2 - W / 2.f) * cam_.far_ / l.k) - l.u * (((y0 + y1) / 2 - H / 2.f) * cam_.far_ / l.k); cam_.far_ *= .3f + .7f * most; }
    c3::Frame f; f.look(c.m, c3::lens(cam_, W * M, H * M), W * M, H * M); std::vector<uint32_t> px((size_t)W * H); c3::draw(f, c, put, k, px.data(), W, M); std::vector<uint8_t> o(px.size() * 4); for (size_t i = 0; i < px.size(); ++i) { const int a = px[i] >> 24; for (int q = 0; q < 3; ++q) o[i * 4 + q] = a ? (uint8_t)min(255, (int)(px[i] >> (16 - 8 * q) & 255) * 255 / a) : 0; o[i * 4 + 3] = (uint8_t)a; }
    std::error_code e; fs::create_directories(to.parent_path(), e); png(to, o, W, H);
}
// What the game's menu needs to move decals: where each one is, its small picture, and how far out the bodywork is, every 5 cm.
static fs::path edit_file(const fs::path& root, const std::string& id) { return root / L"scripts" / L"vice_wraps" / ("edit_" + id + ".txt"); }
static std::string small_picture(const fs::path& root, const c3::Image& im, const std::array<float, 3>* ink, std::vector<std::string>& pictures) {  // of a decal, for the menu. Its file's name
    std::error_code e; char b[40]; constexpr int W = 264, H = 156; std::vector<uint8_t> px((size_t)W * H * 4); const float k = std::min(W / (float)im.l[0].w, H / (float)im.l[0].h); size_t n = 0; while (n + 1 < im.l.size() && im.l[n + 1].w >= im.l[0].w * k) ++n; const auto& q = im.l[n]; const float iw = im.l[0].w * k, ih = im.l[0].h * k;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { const float u = (x + .5f - (W - iw) / 2) / iw, v = (y + .5f - (H - ih) / 2) / ih; if (u < 0 || v < 0 || u >= 1 || v >= 1) continue; const float fx = std::max(0.f, u * q.w - .5f), fy = std::max(0.f, v * q.h - .5f); const int X = (int)fx, Y = (int)fy; float r[4] = {}; for (int z = 0; z < 4; ++z) { const int a = min(X + (z & 1), q.w - 1), g = min(Y + z / 2, q.h - 1); const float m = (z & 1 ? fx - X : 1 - fx + X) * (z / 2 ? fy - Y : 1 - fy + Y); for (int h = 0; h < 4; ++h) r[h] += q.px[((size_t)g * q.w + a) * 4 + h] * m; }
            uint8_t* t = &px[((size_t)y * W + x) * 4]; if (r[3] < .004f) continue; for (int h = 0; h < 3; ++h) t[h] = (uint8_t)std::clamp((int)std::lround((ink ? (*ink)[h] : r[h] / r[3]) * 255), 0, 255); t[3] = (uint8_t)std::clamp((int)std::lround(r[3] * 255), 0, 255); }
        snprintf(b, sizeof b, "wd_%08x.png", (uint32_t)project::check(px)); const fs::path f = root / L"scripts" / L"vice_wraps" / b; fs::create_directories(f.parent_path(), e); pictures.push_back(b); if (!fs::exists(f, e) && !png(f, px, W, H)) return "";
        const fs::path raw = fs::path(f).replace_extension(L".raw"); if (fs::exists(raw, e)) return b;  // larger and as it is, to be drawn on the car while it moves: "VWL1", how wide, how tall, the dots
        size_t v = 0; while (v + 1 < im.l.size() && std::max(im.l[v].w, im.l[v].h) > 700) ++v; const auto& l = im.l[v]; std::vector<uint8_t> o(12 + (size_t)l.w * l.h * 4); const uint32_t head[3] = {0x314C5756, (uint32_t)l.w, (uint32_t)l.h}; memcpy(o.data(), head, 12);
        for (size_t i = 0; i < (size_t)l.w * l.h; ++i) { const float* r = &l.px[i * 4]; uint8_t* t = &o[12 + i * 4]; if (r[3] < .002f) continue; for (int h = 0; h < 3; ++h) t[h] = (uint8_t)std::clamp((int)std::lround((ink ? (*ink)[h] : r[h] / r[3]) * 255), 0, 255); t[3] = (uint8_t)std::clamp((int)std::lround(r[3] * 255), 0, 255); } return write_all(raw, o) ? b : "";
}
static std::string low_name(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
static bool write_edit(const fs::path& root, const std::string& id, const std::string& stamp, const wraps::Wrap& w, const c3::Car& c, std::vector<std::string>& pictures) {  // w without decals and "new" for id: a new wrap
    std::string o = "W " + id + " " + stamp + "\nC " + low_name(w.car) + "\n"; char b[300]; const auto plain = [](std::string t) { for (char& q : t) if ((unsigned char)q < 32) q = ' '; return t; }; std::error_code e; fs::create_directories(edit_file(root, id).parent_path(), e);
    for (size_t i = 0; i < w.d.size(); ++i) {
        const auto& d = w.d[i]; if (d.guide || d.hidden || !d.img) continue; const std::string pic = small_picture(root, *d.img, d.inked ? &d.ink : nullptr, pictures); if (pic.empty()) return false; std::string t = plain(narrow(d.shape == layers::WORDS && !d.text.empty() ? d.text : d.title)); if (t.empty()) t = "Decal"; if (t.size() > 60) { t.resize(60); while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) t.pop_back(); if (!t.empty() && (unsigned char)t.back() >= 0xC0) t.pop_back(); }
        snprintf(b, sizeof b, "D %d %d %.4f %.4f %.4f %.4f %.2f %.0f %d %d %s ", (int)i, d.side, d.x, d.y, d.w, d.h, d.turn, d.solid, d.twin, (int)d.locked, pic.c_str()); o += b + t + "\n"; if (const int k = d.flip_x + d.flip_y * 2 + d.cut * 4 + d.all * 8 + d.glass * 16) o += "X " + std::to_string(i) + " " + std::to_string(k) + "\n";
    }
    static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int i = 0; i < c3::SIDES; ++i) { const auto& g = c.sheet[i]; constexpr int M = 8; const int nu = (g.nu + M - 1) / M, nv = (g.nv + M - 1) / M; snprintf(b, sizeof b, "G %d %.4f %.4f %.4f %d %d", i, g.u0, g.v0, g.CELL * M, nu, nv); o += b; size_t got = 0;  // the cells follow in lines the game's scripts can take (4 KB)
        for (int y = 0; y < nv; ++y) for (int x = 0; x < nu; ++x) { if (got++ % 1500 == 0) { snprintf(b, sizeof b, "\ng %d ", i); o += b; } float most = -1e9f; for (int k = 0; k < M * M; ++k) { const int X = x * M + k % M, Y = y * M + k / M; if (X >= g.nu || Y >= g.nv) continue; const size_t at = (size_t)Y * g.nu + X; if (g.label[at] >= 0) most = std::max(most, g.z[at]); } if (most < -1e8f) o += ".."; else { const int v = std::clamp((int)std::lround((most + 10) * 200), 0, 4095); o += A[v / 64]; o += A[v % 64]; } } o += "\n"; }
    for (int i = 0; i < c3::SIDES; ++i) {  // the glass, in the same cells: a decal can be dragged over it too
        const auto& g = c.sheet[i]; const float M = g.CELL * 8; const int nu = (g.nu + 7) / 8, nv = (g.nv + 7) / 8; std::vector<float> z((size_t)nu * nv, -1e9f); const auto& s = c3::SIDE[i]; const auto dot = [](const c3::F3& a, const c3::F3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
        for (size_t t = 0; t < c.m.T.size(); ++t) { if (c.m.kind[t] != c3::GLASS) continue; const c3::F3 &P0 = c.m.P[c.m.T[t][0]], &P1 = c.m.P[c.m.T[t][1]], &P2 = c.m.P[c.m.T[t][2]]; const float a[3] = {dot(P0, s.right), dot(P0, s.up), dot(P0, s.out)}, b2[3] = {dot(P1, s.right), dot(P1, s.up), dot(P1, s.out)}, d[3] = {dot(P2, s.right), dot(P2, s.up), dot(P2, s.out)};
            const float l = std::max({std::hypot(b2[0] - a[0], b2[1] - a[1]), std::hypot(d[0] - a[0], d[1] - a[1]), std::hypot(d[0] - b2[0], d[1] - b2[1])}); const int n = std::clamp((int)std::ceil(l / (M * .5f)), 1, 80);
            for (int p = 0; p <= n; ++p) for (int q = 0; p + q <= n; ++q) { const float f = (float)p / n, h = (float)q / n; float v[3]; for (int k = 0; k < 3; ++k) v[k] = a[k] + (b2[k] - a[k]) * f + (d[k] - a[k]) * h; const int x = (int)std::floor((v[0] - g.u0) / M), y = (int)std::floor((v[1] - g.v0) / M); if (x >= 0 && y >= 0 && x < nu && y < nv) z[(size_t)y * nu + x] = std::max(z[(size_t)y * nu + x], v[2]); } }
        for (size_t k = 0; k < z.size(); ++k) { if (k % 1500 == 0) { snprintf(b, sizeof b, "%sw %d ", k ? "\n" : "", i); o += b; } if (z[k] < -1e8f) o += ".."; else { const int v = std::clamp((int)std::lround((z[k] + 10) * 200), 0, 4095); o += A[v / 64]; o += A[v % 64]; } } o += "\n"; }
    for (int k : {c3::LEFT, c3::RIGHT}) { const auto& g = c.sheet[k]; if (g.edge_x.empty() || !c.skin.ok) continue; snprintf(b, sizeof b, "E %d ", k); o += b; for (int i = 4; i < g.nu; i += 8) for (float q : {c.skin.wide.at(c3::SIDE[k].right.y * (g.u0 + (i + .5f) * g.CELL)), c.skin.high.at(c3::SIDE[k].right.y * (g.u0 + (i + .5f) * g.CELL))}) { const int v = std::clamp((int)std::lround((q + 10) * 200), 0, 4095); o += A[v / 64]; o += A[v % 64]; } o += "\n"; }  // where the top ends and each side begins
    return write_all(edit_file(root, id), {o.begin(), o.end()});
}
// Empty pairs of pictures, so that a wrap can change while the game runs (vice-wraps.cpp fills them, each one once). They have to be
// there when it starts. Most are whole; the rest go without the biggest size, for while you move decals. How many there are
// depends on what else is in mods\textures: all of it together stays under what VISE takes and below 4 GB in the game's file.
constexpr uint32_t WHOLE = 22413312, HALF = 5636096; constexpr uint8_t HALF_COLOR[16] = {0xFF, 0xC7, 0xFF, 0x91, 0x19, 0x03, 0x20, 0, 0x7F, 0x28, 0x06}, HALF_MASK[16] = {0xFF, 0xC7, 0xFF, 0x91, 0x11, 0x03, 0x20, 0, 0x95, 0x25, 0x0A};
struct Spares { int whole, all; };
static fs::path spare_file(const fs::path& root, int i) { return root / L"mods" / L"textures" / ("vice_spare_" + std::to_string(i / 2 + 1) + (i % 2 ? "_m" : "_c") + ".dgtex"); }
static Spares spares_for(const fs::path& root) {
    std::error_code e; int64_t room = 610000000 - (int64_t)wrap_files().size() * 2 * WHOLE;
    for (auto& f : fs::directory_iterator(root / L"mods" / L"textures", e)) { const wstring n = low(f.path().filename().wstring()); if (f.path().extension() == L".dgtex" && n.rfind(L"vwrap_", 0) != 0 && n.rfind(L"vice_spare_", 0) != 0 && n.rfind(L"vwg_", 0) != 0) room -= (int64_t)f.file_size(e); }
    const int half = room > 400000000 ? 12 : room > 250000000 ? 8 : 5, whole = (int)std::clamp<int64_t>((room - (int64_t)half * 2 * HALF) / (2 * WHOLE), 2, 9); return {whole, whole + half};
}
static uint32_t spare_size(const Spares& s, int i) { return i / 2 < s.whole ? WHOLE : HALF; }
static const uint8_t* spare_record(const Spares& s, int i) { const bool whole = i / 2 < s.whole; return i % 2 ? (whole ? paintfile::MASK_RECORD : HALF_MASK) : whole ? paintfile::COLOR_RECORD : HALF_COLOR; }
static bool spare_good(const fs::path& root, const Spares& s, int i) { const fs::path p = spare_file(root, i); std::error_code e; if (fs::file_size(p, e) != spare_size(s, i) + 512 || e) return false; char h[32] = {}; std::ifstream f(p, std::ios::binary); return f.read(h, 32) && !memcmp(h + 24, spare_record(s, i), 8); }  // also made the way it is done now
static bool spares_there(const fs::path& root) { const Spares s = spares_for(root); std::error_code e; for (int i = 0; i < s.all * 2; ++i) if (!spare_good(root, s, i)) return false; return !fs::exists(spare_file(root, s.all * 2), e); }
static void spare_the_rest(const fs::path& root) { std::error_code e; for (int i = spares_for(root).all * 2; i < 80; ++i) fs::remove(spare_file(root, i), e); }  // more wraps, fewer spares
static bool make_spares(const fs::path& root) {
    const Spares s = spares_for(root); std::error_code e; paintfile::Bytes b; std::vector<uint32_t> pieces;
    for (int i = 0; i < s.all * 2; ++i) {
        const uint32_t size = spare_size(s, i); if (spare_good(root, s, i)) continue; const bool whole = size == WHOLE; b.assign(size, 0); pieces = {65536, 65536, 262144, 1048576}; for (int k = 0; k < (whole ? 20 : 4); ++k) pieces.push_back(1048576);
        const uint64_t mark = 0x3130455241505356ull ^ 0xA5C396E15A3C691Eull, v[4] = {mark, (uint64_t)i, ~mark, size}; memcpy(&b[0], v, 32); memcpy(&b[size - 32], v, 32);
        if (!paintfile::write(spare_file(root, i), 0xFFFFF5A180000001ull + i / 2 * 8 + i % 2 * 4, spare_record(s, i), b, pieces)) return false;
    }
    spare_the_rest(root); return true;
}
// The names of a wrap's films, out of its line in the list. They are there when their list of models is.
static std::string films_of(const std::string& line) { const size_t a = line.find("glass = \""); if (a == std::string::npos) return ""; const size_t b = a + 9; return line.substr(b, line.find('|', b) - b); }
static bool films_there(const fs::path& root, const std::string& line) { const std::string n = films_of(line); std::error_code e; return n.empty() || (n.size() == 17 &&  fs::exists(root / L"mods" / L"stream" / L"addon" / (n + "_e.ztyp"), e)); }  // 16 long: from 0.20.0, when the windshield stayed clear
// Window pieces with nothing on them yet, some sets for each car that has a wrap: a decal you put over the glass while you play goes
// into one of those (vice-wraps.cpp), each once, like the spare pictures. The pieces of a car are always the same ones.
constexpr int GLASS_CARS = 4;
// The game has room for about 4100 more models. With fewer than 600 left it can go down, so what the old stick-on decals leave is shared out.
static int glass_sets(const fs::path& root, size_t cars) { std::error_code e; int others = 0; for (auto& f : fs::directory_iterator(root / L"mods" / L"stream" / L"addon", e)) if (const wstring n = low(f.path().filename().wstring()); f.path().extension() == L".zdr" && n.rfind(L"vwg_", 0) != 0) ++others; return std::clamp((3300 - others) / (int)(std::max<size_t>(cars, 1) * 120), 2, 8); }  // 48 for each set of the biggest cars, and what the cracks take
static std::string set_name(uint64_t car, int i) { char b[40]; snprintf(b, sizeof b, "vwg_s%08x_%d", (uint32_t)(car ^ car >> 32), i); return b; }
static std::vector<std::pair<std::string, uint64_t>> glass_cars(const std::vector<std::string>& lines) { std::vector<std::pair<std::string, uint64_t>> v; for (auto& l : lines) { const size_t a = l.find(", car = \""), b = l.find("model = \"0x"); if (a == std::string::npos || b == std::string::npos || v.size() >= GLASS_CARS) continue; const std::string c = l.substr(a + 9, l.find('"', a + 9) - a - 9); if (std::none_of(v.begin(), v.end(), [&](auto& q) { return q.first == c; })) v.push_back({c, std::strtoull(l.c_str() + b + 9, nullptr, 16)}); } return v; }
static bool set_there(const fs::path& root, uint64_t car, int sets) { std::error_code e; const auto at = root / L"mods" / L"stream" / L"addon"; return fs::exists(at / (set_name(car, sets - 1) + "_e.ztyp"), e) && !fs::exists(at / (set_name(car, sets) + "_e.ztyp"), e); }
static bool mark_pane(const fs::path& root, const std::string& nm, uint64_t car, int i, size_t k) {  // so that the plugin finds it in memory
    const fs::path f = root / L"mods" / L"textures" / (nm + "_" + std::to_string(k) + ".dgtex"); std::vector<uint8_t> b; if (!slurp(f, b) || b.size() < 1024) return false; const uint64_t mark = 0x3247455241505356ull ^ 0xA5C396E15A3C691Eull, v[4] = {mark, (uint64_t)(uint32_t)(car ^ car >> 32) << 32 | (uint64_t)i << 16 | k, ~mark, b.size() - 512}; memcpy(&b[512], v, 32); memcpy(&b[b.size() - 32], v, 32); return write_all(f, b);
}
// For cracks in the decals on a windshield: more blank sheets of only that, CRACKS for each piece, numbered from 100 on. A shot takes
// one for each piece that it cracks (vice-wraps.cpp). "glass_<car>.txt" says where the pieces are.
constexpr int CRACKS = 10;
static fs::path glass_file(const fs::path& root, uint64_t car) { char b[40]; snprintf(b, sizeof b, "glass_%08x.txt", (uint32_t)(car ^ car >> 32)); return root / L"scripts" / L"vice_wraps" / b; }
static bool cracks_there(const fs::path& root, uint64_t car) { std::error_code e; const auto f = glass_file(root, car); return fs::exists(f, e) && (!fs::file_size(f, e) || fs::exists(root / L"mods" / L"stream" / L"addon" / (set_name(car, 100 + CRACKS - 1) + "_e.ztyp"), e)); }
static std::string make_cracks(const fs::path& root, uint64_t car, const c3::Car& c) {
    const auto films = c3::make_films(c, {}, true); std::string t; std::vector<FilmIn> in; for (size_t k = 0; k < films.size(); ++k) { auto& q = films[k]; in.push_back({&q.P[0].x, &q.N[0].x, q.U.data(), q.px.data()}); in.back().empty = q.kind != c3::P_WIND; if (q.kind != c3::P_WIND) continue; t += "S " + std::to_string(k); char b[60]; for (auto& p : q.P) { snprintf(b, sizeof b, " %.4f %.4f %.4f", p.x + q.c.x, p.y + q.c.y, p.z + q.c.z); t += b; } t += "\n"; }
    if (!t.empty()) for (int i = 0; i < CRACKS; ++i) { const std::string nm = set_name(car, 100 + i); if (const std::string why = make_film(root, nm, in, 1); !why.empty()) return why; for (size_t k = 0; k < films.size(); ++k) if (!in[k].empty && !mark_pane(root, nm, car, 100 + i, k)) return "I couldn't write into mods\\textures"; }
    return write_all(glass_file(root, car), {t.begin(), t.end()}) ? "" : "I couldn't write into scripts\\vice_wraps";  // last: then all of it is there
}
static std::string make_sets(const fs::path& root, uint64_t car, const c3::Car& c, int sets) {
    const auto films = c3::make_films(c, {}, true); if (films.empty()) return ""; std::vector<FilmIn> in; for (auto& q : films) in.push_back({&q.P[0].x, &q.N[0].x, q.U.data(), q.px.data()});
    for (int i = 0; i < sets; ++i) { const std::string nm = set_name(car, i); if (const std::string why = make_film(root, nm, in); !why.empty()) return why;
        for (size_t k = 0; k < films.size(); ++k) if (!mark_pane(root, nm, car, i, k)) return "I couldn't write into mods\\textures"; }
    return "";
}
static bool wraps_are_old(const fs::path& root) {
    const auto made = made_wraps(root); const auto files = wrap_files(); if (made.size() != files.size()) return true; std::error_code e; if (!files.empty() && !spares_there(root) && !game_running()) return true; if (!game_running()) { std::vector<std::string> l; for (auto& m : made) l.push_back(m.line); const auto cars = glass_cars(l); const int sets = glass_sets(root, cars.size()); for (auto& c : cars) if (!set_there(root, c.second, sets) || !cracks_there(root, c.second)) return true;
        for (auto& f : fs::directory_iterator(root / L"mods" / L"stream" / L"addon", e)) { const std::string n = narrow(f.path().stem().wstring()); if (n.rfind("vwg_", 0) != 0 || n.rfind("vwg_s", 0) == 0 || f.path().extension() != L".ztyp") continue; if (std::none_of(l.begin(), l.end(), [&](auto& q) { const auto k = films_of(q); return !k.empty() && n.rfind(k, 0) == 0; })) return true; } }  // left over from playing
    for (auto& f : files) { const std::string id = id_of(f), st = stamp_of(f); bool ok = false; for (auto& m : made) ok = ok || (m.id == id && m.stamp == st && films_there(root, m.line) && fs::exists(menu_picture(root, id), e) && fs::exists(picture_file(root, id, 'c'), e) && fs::exists(picture_file(root, id, 'm'), e) && fs::exists(edit_file(root, id), e)); if (!ok) return true; } return false;
}
static bool make_wraps(const fs::path& root, Report& r) {  // on a thread of its own
    if (!wraps_are_old(root)) return true; std::error_code e; fs::create_directories(root / L"mods" / L"textures", e); fs::create_directories(wrap_list_file(root).parent_path(), e);
    const auto made = made_wraps(root); std::vector<std::string> lines, ids; std::shared_ptr<c3::Car> last; std::string last_name; bool good = true; CoInitializeEx(nullptr, COINIT_MULTITHREADED); if (!wrap_files().empty() && !spares_there(root) && !game_running() && !make_spares(root)) { r.problem = "I couldn't write into mods\\textures"; good = false; }
    for (auto& f : wrap_files()) {
        const std::string id = id_of(f), st = stamp_of(f); const Made* m = nullptr; for (auto& q : made) if (q.id == id && q.stamp == st) m = &q; const fs::path c = picture_file(root, id, 'c'), k = picture_file(root, id, 'm'); ids.push_back(id);
        if (m && films_there(root, m->line) && fs::exists(c, e) && fs::exists(k, e) && fs::exists(menu_picture(root, id), e) && fs::exists(edit_file(root, id), e)) { lines.push_back(m->line); continue; }
        const auto fail = [&](const std::string& why) { good = false; if (r.problem.empty()) r.problem = "The wrap \"" + narrow(f.stem().wstring()) + "\": " + why; };
        std::vector<uint8_t> b; wraps::Wrap w; if (!slurp(f, b) || !wraps::load(b, w, image_of) || !car_number(w.car)) { fail("it couldn't be read"); continue; }
        if (!last || last_name != w.car) { last = std::make_shared<c3::Car>(); if (!load_car(w.car, last->m) && !fetch_car(root, w.car, last->m, r)) { last = nullptr; fail(r.problem.empty() ? "its car couldn't be read" : r.problem); continue; } last->prepare(); last_name = w.car; }
        std::vector<c3::Decal> keep; const auto put = c3::place(*last, w.d, keep, false); const auto baked = c3::bake(*last, put, c3::GAME_SIZE); paintfile::Bytes cb, mb; std::vector<uint32_t> cp, mp; paintfile::make(baked, cb, cp, mb, mp); char tint[12]; { const Rgb c = w.paint ? PAINTS[w.paint].c : w.body; snprintf(tint, sizeof tint, "%08X", paintfile::nearest_paint(c.r, c.g, c.b)); }
        const uint64_t n = std::strtoull(id.c_str(), nullptr, 16), key = 0xFFFFF5A100000001ull + n * 8; if (!paintfile::write(c, key, paintfile::COLOR_RECORD, cb, cp) || !paintfile::write(k, key + 4, paintfile::MASK_RECORD, mb, mp)) { fail("I couldn't write into mods\\textures"); continue; }
        if (std::vector<std::string> pictures; !write_edit(root, id, st, w, *last, pictures)) { fail("I couldn't write into scripts\\vice_wraps"); continue; }
        std::string glass; if (const auto films = c3::make_films(*last, put); !films.empty()) {  // decals on the windows
            uint32_t h = 2166136261u; for (auto& q : films) { for (uint8_t p : q.px) h = (h ^ p) * 16777619u; for (size_t p = 0; p < 12; ++p) h = (h ^ ((const uint8_t*)&q.c)[p]) * 16777619u; } char nm[40]; snprintf(nm, sizeof nm, "vwg_%s_b%04x", id.c_str(), (h ^ h >> 16) & 0xFFFF); std::vector<FilmIn> in; for (auto& q : films) in.push_back({&q.P[0].x, &q.N[0].x, q.U.data(), q.px.data(), !q.any}); static_assert(sizeof(c3::F3) == 12);
            if (std::error_code e2; !game_running() || !fs::exists(root / L"mods" / L"stream" / L"addon" / (std::string(nm) + "_e.ztyp"), e2)) if (const std::string why = make_film(root, nm, in); !why.empty()) { fail(why); continue; } glass = std::string(", glass = \"") + nm + "|"; for (auto& q : films) { char l2[60]; snprintf(l2, sizeof l2, "%c %.4f %.4f %.4f;", (q.any ? "LRBWT" : "lrbwt")[q.kind], q.c.x, q.c.y, q.c.z); glass += l2; } glass += "\""; }
        make_menu_picture(menu_picture(root, id), *last, put, w.paint ? PAINTS[w.paint].c : w.body); if (const auto own = menu_picture(root, "car_" + w.car); !fs::exists(own, e)) make_menu_picture(own, *last, {}, {176, 184, 196});
        std::string title; for (char q : narrow(w.name)) { if (q == '"' || q == '\\') title += '\\'; title += q; } char l[200]; snprintf(l, sizeof l, "model = \"0x%016llX\", color = \"%016llX\", mask = \"%016llX\"", (unsigned long long)car_number(w.car), (unsigned long long)key, (unsigned long long)key + 4); const std::string tints = std::string(", tint = \"") + tint + "\"";
        lines.push_back("    { id = \"" + id + "\", stamp = \"" + st + "\", car = \"" + w.car + "\", " + l + tints + ", name = \"" + title + "\", decals = " + std::to_string(std::count_if(w.d.begin(), w.d.end(), [](auto& q) { return !q.hidden && !q.guide; })) + glass + " },");
    }
    std::string t = "-- Made by Vice Wraps.exe: the wraps in \"My Decals\\Wraps\", for the game. It is made again when they change.\nreturn {\n"; for (auto& l : lines) t += l + "\n"; t += "}\n"; if (!write_all(wrap_list_file(root), {t.begin(), t.end()})) { if (r.problem.empty()) r.problem = "I couldn't write into scripts\\lib"; good = false; }
    fs::remove(root / L"scripts" / L"lib" / L"car_wrap_list.luau", e);  // until 0.14: VISE started the menu again whenever it changed
    { std::vector<std::string> stay; for (auto& l : lines) if (const auto n = films_of(l); !n.empty()) stay.push_back(n);
        const auto cars = glass_cars(lines); const int sets = glass_sets(root, cars.size()); const bool playing = game_running(); for (auto& c : cars) { if (!playing && (!set_there(root, c.second, sets) || !cracks_there(root, c.second))) { if (!last || last_name != c.first) { last = std::make_shared<c3::Car>(); if (!load_car(c.first, last->m)) { last = nullptr; continue; } last->prepare(); last_name = c.first; } std::string why = make_sets(root, c.second, *last, sets); if (why.empty()) why = make_cracks(root, c.second, *last); if (!why.empty() && r.problem.empty()) r.problem = why; } for (int i = 0; i < sets; ++i) stay.push_back(set_name(c.second, i)); for (int i = 0; i < CRACKS; ++i) stay.push_back(set_name(c.second, 100 + i)); }
        drop_films(root, stay, playing, game_since); }
    std::vector<fs::path> gone; for (auto& f : fs::directory_iterator(root / L"mods" / L"textures", e)) { const std::string n = narrow(f.path().filename().wstring()); if (n.rfind("vwrap_", 0) == 0 && n.size() > 13 && std::find(ids.begin(), ids.end(), n.substr(6, 7)) == ids.end()) gone.push_back(f.path()); } for (auto& f : fs::directory_iterator(root / L"scripts" / L"vice_wraps", e)) { const std::string n = narrow(f.path().filename().wstring()); if (n.rfind("wrap_", 0) == 0 && n.rfind("wrap_car_", 0) != 0 && n.size() > 11 && std::find(ids.begin(), ids.end(), n.substr(5, 7)) == ids.end()) gone.push_back(f.path()); } { std::string all; if (std::vector<uint8_t> b; slurp(root / L"scripts" / L"vice_wraps" / L"decals.txt", b)) all.assign(b.begin(), b.end()); for (auto& id : ids) { std::vector<uint8_t> b; if (slurp(edit_file(root, id), b)) all.append(b.begin(), b.end()); } for (auto& f : fs::directory_iterator(root / L"scripts" / L"vice_wraps", e)) { const std::string n = narrow(f.path().filename().wstring()); if (n.rfind("wd_", 0) == 0 && all.find(n.substr(0, n.find('.')) + ".png") == std::string::npos) gone.push_back(f.path()); if (n.rfind("edit_", 0) == 0 && n.size() == 16 && std::find(ids.begin(), ids.end(), n.substr(5, 7)) == ids.end()) gone.push_back(f.path()); } }
    for (auto& f : gone) fs::remove(f, e);
    CoUninitialize(); return good;
}
// The game's menu runs this program without a window (vice-wraps.cpp). "--paint": do what scripts\vice_wraps\paint.txt says.
// "--decals": list the decals in My Decals. "--car 0x...": get a car ready for a new wrap. 0: done, 1: see paint_problem.txt.
static std::vector<fs::path> decal_files() { std::vector<fs::path> v; std::error_code e; for (auto& f : fs::directory_iterator(folder, e)) { const wstring x = low(f.path().extension().wstring()); if (x == L".png" || x == L".jpg" || x == L".jpeg" || x == L".bmp") v.push_back(f.path()); } std::sort(v.begin(), v.end()); return v; }
static std::string car_with(uint64_t number) { for (auto& n : car_names()) if (car_number(n) == number) return n; return ""; }
// "--drop": a wrap goes to the Recycle Bin. "--lift": the picture of a wrap without the decals that are being moved.
static int drop_wrap(const fs::path& at, const std::function<int(const std::string&)>& bad) {
    std::ifstream f(at / L"drop.txt", std::ios::binary); std::string id; f >> id; fs::path to; for (auto& q : wrap_files()) if (id_of(q) == id) to = q; if (to.empty()) return bad("That wrap isn't in My Decals anymore"); std::error_code e; to_bin({to}); if (fs::exists(to, e)) return bad("That wrap couldn't be moved to the Recycle Bin");
    Report r; return make_wraps(home_, r) ? 0 : bad(r.problem.empty() ? "The list couldn't be written" : r.problem);
}
static int lift_wrap(const fs::path& at, const std::function<int(const std::string&)>& bad) {
    std::ifstream f(at / L"lift.txt", std::ios::binary); std::string id, stamp; f >> id >> stamp; fs::path to; for (auto& q : wrap_files()) if (id_of(q) == id) to = q; std::vector<uint8_t> b; wraps::Wrap w; if (to.empty() || stamp_of(to) != stamp || !slurp(to, b) || !wraps::load(b, w, image_of)) return bad("That wrap couldn't be read");
    for (int i; f >> i;) if (i >= 0 && i < (int)w.d.size()) w.d[i].hidden = true; c3::Car c; Report r; if (!load_car(w.car, c.m) && !fetch_car(home_, w.car, c.m, r)) return bad("Its car couldn't be read"); c.prepare();
    std::vector<c3::Decal> keep; const auto put = c3::place(c, w.d, keep, false); const auto baked = c3::bake(c, put, c3::GAME_SIZE); paintfile::Bytes cb, mb; std::vector<uint32_t> cp, mp; paintfile::make(baked, cb, cp, mb, mp); const uint64_t key = 0xFFFFF5A100000001ull + 0x0FFFFFFFull * 8;
    return paintfile::write(at / L"lift_c.dgtex", key, paintfile::COLOR_RECORD, cb, cp) && paintfile::write(at / L"lift_m.dgtex", key + 4, paintfile::MASK_RECORD, mb, mp) ? 0 : bad("I couldn't write into scripts\\vice_wraps");
}
static int for_the_game() {
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); const fs::path at = home_ / L"scripts" / L"vice_wraps"; std::error_code e; fs::create_directories(at, e); fs::remove(at / L"paint_problem.txt", e); const wstring line_ = GetCommandLineW();
    const auto bad = [&](const std::string& t) { write_all(at / L"paint_problem.txt", {t.begin(), t.end()}); return 1; }; std::vector<std::string> pictures;
    if (line_.find(L" --drop") != wstring::npos) return drop_wrap(at, bad); if (line_.find(L" --lift") != wstring::npos) return lift_wrap(at, bad);
    if (line_.find(L" --decals") != wstring::npos) {
        std::string o; for (auto& f : decal_files()) { std::vector<uint8_t> b; std::shared_ptr<const c3::Image> im; if (!slurp(f, b) || !(im = image_of(b))) continue; const std::string pic = small_picture(home_, *im, nullptr, pictures); if (pic.empty()) return bad("scripts\\vice_wraps can't be written to"); char q[90]; snprintf(q, sizeof q, "P %s %.5f %s ", id_of(f).c_str(), im->shape(), pic.c_str()); std::string t = narrow(f.stem().wstring()); for (char& c : t) if ((unsigned char)c < 32) c = ' '; if (t.size() > 80) t.resize(80); o += q + t + "\n"; }
        return write_all(at / L"decals.txt", {o.begin(), o.end()}) ? 0 : bad("scripts\\vice_wraps can't be written to");
    }
    if (const size_t p = line_.find(L" --car "); p != wstring::npos) {
        const std::string n = car_with(wcstoull(line_.c_str() + p + 7, nullptr, 16)); if (n.empty()) return bad("Decal Designer can't open this one"); c3::Car c; Report r; if (!load_car(n, c.m) && !fetch_car(home_, n, c.m, r)) return bad(r.problem.empty() ? "This car couldn't be read" : r.problem); c.prepare(); wraps::Wrap w; w.car = n;
        return write_edit(home_, "new", "-", w, c, pictures) ? 0 : bad("scripts\\vice_wraps can't be written to");
    }
    if (const size_t p = line_.find(L" --tint "); p != wstring::npos) {  // the pictures of a car for the tint menu
        const uint64_t number = wcstoull(line_.c_str() + p + 8, nullptr, 16); const std::string n = car_with(number); if (n.empty()) return bad("There is no picture of this one"); c3::Car c; Report r; if (!load_car(n, c.m) && !fetch_car(home_, n, c.m, r)) return bad(r.problem.empty() ? "This car couldn't be read" : r.problem); c.prepare();
        std::string map, o; const auto pics = tintpic::make(c, map); if (pics.empty()) return bad("There is no picture of this one"); char head[40]; snprintf(head, sizeof head, "tc1_%016llX_", (unsigned long long)number);
        for (auto& [k, q] : pics) { if (!png(at / (head + k + ".png"), q.px, q.w, q.h)) return bad("scripts\\vice_wraps can't be written to"); if (k[0] != 's') o += (o.empty() ? "" : " ") + k; } for (char& q : map) if (q == '\n') q = '/'; o += "\n" + map + "\n";
        head[20] = 0; return write_all(at / (std::string(head) + ".txt"), {o.begin(), o.end()}) ? 0 : bad("scripts\\vice_wraps can't be written to");  // last: then all of them are there
    }
    std::ifstream f(at / L"paint.txt", std::ios::binary); std::string id, stamp; if (!(f >> id >> stamp)) return bad("Nothing to paint"); fs::path to; wraps::Wrap w; const bool fresh_one = id == "new";
    if (fresh_one) { w.car = car_with(std::strtoull(stamp.c_str(), nullptr, 16)); if (w.car.empty()) return bad("Decal Designer can't open this one"); w.paint = 3; for (int i = 1; i < 1000; ++i) { w.name = L"Wrap " + std::to_wstring(i); if (to = wrap_file(w); !fs::exists(to, e)) break; } fs::create_directories(wraps_folder(), e); }
    else { for (auto& q : wrap_files()) if (id_of(q) == id) to = q; if (to.empty()) return bad("That wrap isn't in My Decals anymore"); if (stamp_of(to) != stamp) return bad("This wrap was changed in Decal Designer. Open it here again"); std::vector<uint8_t> b; if (!slurp(to, b) || !wraps::load(b, w, image_of)) return bad("That wrap couldn't be read"); }
    const std::vector<c3::Decal> was = w.d; std::vector<char> gone(was.size()); std::vector<c3::Decal> added; std::string op, what, order; const auto files = decal_files();
    while (f >> op >> what) {  // M: moved, A: added, R: removed, O: the order from the back to the front, all of them
        if (op == "O") { order = what; continue; }
        c3::Decal n, *d = nullptr; if (op == "A") { std::vector<uint8_t> b; for (auto& q : files) if (id_of(q) == what && slurp(q, b)) { n.img = image_of(b); n.title = q.stem().wstring(); } if (!n.img) return bad("A decal isn't in My Decals anymore"); d = &n; } else { const int i = atoi(what.c_str()); if (i < 0 || i >= (int)was.size()) return bad("That decal isn't on the wrap anymore"); if (op == "R") { gone[i] = 1; continue; } if (op == "M") d = &w.d[i]; }
        int side, twin; float x, y, ww, h, turn, solid; if (!d || !(f >> side >> x >> y >> ww >> h >> turn >> solid >> twin) || side < 0 || side >= c3::SIDES || !(std::fabs(x) < 30) || !(std::fabs(y) < 30) || !(ww > .005f && ww < 40) || !(h > .005f && h < 40) || !(std::fabs(turn) < 1e4f) || !(solid >= 0 && solid <= 100)) return bad("Those places don't make sense");
        d->side = side; d->x = x; d->y = y; d->w = ww; d->h = h; d->turn = std::remainder(turn, 360.f); d->solid = solid; d->glass = twin >= 10; twin %= 10; if (twin >= 0 && twin <= c3::COVER) d->twin = twin; if (op == "A") added.push_back(n);
    }
    std::vector<c3::Decal> all = w.d, now; all.insert(all.end(), added.begin(), added.end()); std::vector<int> line; for (int i = 0; i < (int)all.size(); ++i) if (i >= (int)w.d.size() || !gone[i]) line.push_back(i);
    if (!order.empty()) {  // those that aren't in it (hidden ones, pictures to look at) stay where they are among the others
        std::vector<int> to; std::vector<char> in(all.size()); int next_new = (int)w.d.size(); std::istringstream q(order); for (std::string t; std::getline(q, t, ',');) { const int i = t == "n" ? next_new++ : t.empty() || t.size() > 5 || t.find_first_not_of("0123456789") != std::string::npos ? -1 : atoi(t.c_str()); if (i < 0 || i >= (int)all.size() || in[i] || (t != "n" && i >= (int)w.d.size()) || std::find(line.begin(), line.end(), i) == line.end()) return bad("That order doesn't make sense"); in[i] = 1; to.push_back(i); }
        size_t k = 0; for (int& i : line) if (in[i]) i = to[k++];
    }
    for (int i : line) now.push_back(all[i]); w.d = std::move(now); if (w.d.size() > MOST_DECALS) return bad("200 decals is the most one car can have"); if (fresh_one && w.d.empty()) return bad("Add a decal first");
    const fs::path old = fs::path(to).concat(L".old"); if (!fresh_one) fs::copy_file(to, old, fs::copy_options::overwrite_existing, e); if (!write_all(to, wraps::save(w))) return bad("I couldn't save into My Decals\\Wraps"); if (!fs::exists(spare_file(home_, 0), e)) make_spares(home_); else spare_the_rest(home_);
    Report r; if (!make_wraps(home_, r)) { if (fresh_one) fs::remove(to, e); else fs::rename(old, to, e); return bad(r.problem.empty() ? "It couldn't be painted" : r.problem); } fs::remove(old, e); return 0;
}
static void look_at_wrap() {  // was it changed in the game meanwhile?
    const fs::path f = wrap_file(wrap); std::error_code e; if (!car || wrap_seen.empty() || !fs::exists(f, e) || stamp_of(f) == wrap_seen) return; wrap_seen = stamp_of(f);
    if (cdirty) { say(L"You moved decals of this wrap in the game. Send to Game replaces that with what you see here.", TEXT); return; } std::vector<uint8_t> b; wraps::Wrap w; if (!slurp(f, b) || !wraps::load(b, w, image_of) || w.car != wrap.car) return; fresh_wrap(std::move(w)); again3d(); say(L"Here it is the way you left it in the game.", GREEN);
}
static void send_wrap() { if (pen.on) pen_end(true); if (typing) stop_typing(); if (!car || !save_wrap()) return; if (!linked) { say(L"Saved in My Decals\\Wraps.", GREEN); return; } update_stickers(L"\"" + wrap.name + L"\" is saved."); }
static bool any_color(Rgb& c) {
    static COLORREF own[16]; CHOOSECOLORW q{}; q.lStructSize = sizeof q; q.hwndOwner = win; q.rgbResult = RGB(c.r, c.g, c.b); q.lpCustColors = own; q.Flags = CC_FULLOPEN | CC_RGBINIT; if (!ChooseColorW(&q)) return false; c = {GetRValue(q.rgbResult), GetGValue(q.rgbResult), GetBValue(q.rgbResult)};
    return true;
}
static void ink_all(Rgb c) { last_ink = c; c_edit([&] { all_picked([&](auto& d) { d.inked = true; d.ink = {c.r / 255.f, c.g / 255.f, c.b / 255.f}; }); }); }
static void car_line_up(int how) {  // to the edges of the box around them
    if (picked() < 2) return; const c3::Decal b = hand(); c_edit([&] { for (auto& d : wrap.d) { c3::Decal q; if (!d.on.v || d.locked || !seen_from(d, b.side, q)) continue; float x, y; reach_of(q, x, y); switch (how) { case 0: q.x = b.x - b.w / 2 + x; break; case 1: q.x = b.x; break; case 2: q.x = b.x + b.w / 2 - x; break; case 3: q.y = b.y + b.h / 2 - y; break; case 4: q.y = b.y; break; case 5: q.y = b.y - b.h / 2 + y; } const int s = d.side; if (s != b.side) { const int t = q.twin; q = c3::other(q); q.twin = t; } q.on.v = true; d = q; } });
}
static void spread(bool tall) {  // the same gap between them; the outer two stay
    const int side = wrap.d[cs].side; std::vector<std::pair<int, c3::Decal>> v; for (int i = 0; i < (int)wrap.d.size(); ++i) { c3::Decal q; if (wrap.d[i].on.v && seen_from(wrap.d[i], side, q)) v.push_back({i, q}); } if (v.size() < 3) return; const auto at = [&](const c3::Decal& d) { return tall ? d.y : d.x; }; const auto half = [&](const c3::Decal& d) { float x, y; reach_of(d, x, y); return tall ? y : x; };
    std::sort(v.begin(), v.end(), [&](auto& a, auto& b) { return at(a.second) < at(b.second); }); float used = 0; for (auto& q : v) used += 2 * half(q.second); const float from = at(v[0].second) - half(v[0].second), to = at(v.back().second) + half(v.back().second), gap = (to - from - used) / (v.size() - 1);
    c_edit([&] { float x = from; for (auto& [i, d] : v) { const float h = half(d); (tall ? d.y : d.x) = x + h; x += 2 * h + gap; const bool turn_back = wrap.d[i].side != side; if (turn_back) { const int t = d.twin; d = c3::other(d); d.twin = t; } d.on.v = true; wrap.d[i] = d; } });
}
static void paste_kept(bool shift) { if (kept.empty() || !car) return; if (wrap.d.size() + kept.size() > MOST_DECALS) { say(L"200 decals is the most one car can have.", RED); return; } c_edit([&] { pick(-1); std::vector<std::pair<int, int>> g; int top = 0; for (auto& d : wrap.d) top = max(top, d.group); for (auto d : kept) { if (shift) { d.x += .06f; d.y -= .06f; } if (d.group) { int n = 0; for (auto& q : g) if (q.first == d.group) n = q.second; if (!n) g.push_back({d.group, n = ++top}); d.group = n; } d.on.v = true; wrap.d.push_back(d); cs = (int)wrap.d.size() - 1; } }); }
static void keep_picked() { kept.clear(); sync(); for (auto& d : wrap.d) if (d.on.v) kept.push_back(d); }
static void car_picture() {  // what is seen, twice as large, as a PNG
    if (!car) return; std::vector<uint8_t> o; int w, h; ready_put(); std::vector<c3::Decal> k2; const auto show = c3::place(*car, wrap.d, k2, false); if (flat_view) { const auto b = c3::bake(*car, show); w = h = c3::SIZE; o.resize((size_t)w * h * 4); for (size_t i = 0; i < (size_t)w * h; ++i) { for (int c = 0; c < 3; ++c) o[i * 4 + c] = (uint8_t)std::lround(b.color[i * 3 + c] * 255); o[i * 4 + 3] = (uint8_t)std::lround(b.solid[i] * 255); } }
    else { const RECT r = canvas(); w = min(3840, (int)(r.right - r.left) * 2); h = (int)((r.bottom - r.top) * (double)w / (r.right - r.left)); c3::Frame f; f.look(car->m, c3::lens(cam, w * 2, h * 2), w * 2, h * 2); std::vector<uint32_t> px((size_t)w * h); c3::draw(f, *car, show, look_now(), px.data(), w, 2); o.resize(px.size() * 4); for (size_t i = 0; i < px.size(); ++i) { o[i * 4] = (uint8_t)(px[i] >> 16); o[i * 4 + 1] = (uint8_t)(px[i] >> 8); o[i * 4 + 2] = (uint8_t)px[i]; o[i * 4 + 3] = 255; } }
    std::error_code e; const fs::path in = folder / L"Pictures"; fs::create_directories(in, e); const wstring n = car_title(wrap.car) + L" - " + clean(wrap.name); fs::path f = in / (n + L".png"); for (int i = 2; fs::exists(f, e); ++i) f = in / (n + L" " + std::to_wstring(i) + L".png"); if (png(f, o, w, h)) say(L"Saved a picture in My Decals\\Pictures.", GREEN); else say(L"I couldn't save the picture.", RED);
}
static bool car_press(int id) {
    if (pen.on && !(id >= C_SIDE && id < C_SIDE + 5) && id != C_POINTS && id != B_FIT) { const bool back = id == B_UNDO || id == C_DEL; pen_end(!back); if (back) return true; }
    if (id < C_DECAL) {
        if (id >= B_LINE_UP && id <= B_LINE_UP_LAST) { car_line_up(id - B_LINE_UP); return true; } if (id == B_MAGNET) { magnet = !magnet; return true; }
        if (id >= L_FONT && id < L_ROW) { if (auto* t = cchosen(); t && t->shape == layers::WORDS && id - L_FONT < (int)layers::fonts().size()) c_edit([&] { t->font = last_font = layers::fonts()[id - L_FONT].name; draw_shape(*t, true); }); return true; }
        if (id >= L_SHAPE && id < T_OPEN) { fly = 0; add_shape(id - L_SHAPE); return true; } if (id == B_FONTS_UP || id == B_FONTS_DOWN) { font_from += id == B_FONTS_UP ? -font_rows : font_rows; return true; }
        switch (id) { case B_UNDO: c_undo(false); return true; case B_REDO: c_undo(true); return true; case B_FIT: if (car) cam_go(cam_home()); return true; case B_SEND: send_wrap(); return true; case B_LAYERS: panel_on = !panel_on; look3d(); return true; }
        if (id >= P_PAINT && id < P_EDGE) { paint = id - P_PAINT; if (!paint) any_color(body); cdirty = !wrap.d.empty(); minis_old = true; again3d(); return true; } return (id >= B_LAYERS && id < P_PAINT) || (id >= P_COLOR && id < T_OPEN);
    }
    sync(); c3::Decal* d = cchosen();
    if (id >= C_INK) {
        if (id >= C_INK && id < C_INK_OWN) ink_all(COLORS[id - C_INK]); else if (id == C_INK_OWN) { Rgb c = last_ink; if (any_color(c)) ink_all(c); } else if (id == C_PIPETTE) { piping = !piping; if (piping) { fly = 0; say(L"Click a color on the car."); } } else if (id == C_INK_OFF) c_edit([&] { all_picked([](auto& q) { if (q.shape < 0) q.inked = false; }); });
        else if (id == C_COLOR) fly = fly == 5 ? 0 : 5; else if (id == C_CUT) { const bool to = d && !d->cut; c_edit([&] { all_picked([&](auto& q) { q.cut = to; }); }); if (to) say(L"It cuts a hole into every decal under it. Only the car's own paint shows there."); }
        else if (id == C_GROUP) { bool any = false; int top = 0; for (auto& q : wrap.d) { any = any || (q.on.v && q.group); top = max(top, q.group); } if (!any && picked() < 2) return true; c_edit([&] { all_picked([&](auto& q) { q.group = any ? 0 : top + 1; }); }); say(any ? L"They're on their own again." : L"They stay together now. Ctrl+Alt click picks just one."); }
        else if (id == C_SPREAD_X || id == C_SPREAD_Y) { if (d) spread(id == C_SPREAD_Y); } else if (id == C_SHAPE) fly = fly == 1 ? 0 : 1; else if (id == C_WORDS) { fly = 0; add_shape(layers::WORDS); } else if (id == C_FONT) { layers::load_fonts(); fly = fly == 2 ? 0 : 2; }
        else if (id == C_FLAT) { flat_view = !flat_view; flat3_old = true; say(flat_view ? L"The paint job laid flat, the way the game gets it." : L"", DIM); } else if (id == C_BRING) { bring = !bring; searching = typing = true; caret = search.size(); }
        else if (id == C_PEN || id == C_LINE) { if (car) pen_start(id == C_LINE); } else if (id == C_POINTS) { if (pen.on) pen_end(true); else pen_edit(); }
        else if (id == C_GUIDE) { const bool to = d && !d->guide; c_edit([&] { all_picked([&](auto& q) { q.guide = to; if (to && q.solid > 95) q.solid = 50; if (!to && q.solid == 50) q.solid = 100; }); }); if (to) say(L"It's only to look at now: something to work from. The game doesn't get it. Lock it to keep it out of the way."); }
        else if (id == C_SWAP) { swapping = !swapping; if (swapping) say(L"Click a decal below to put it in its place."); }
        else if (id == C_KEEP) { if (d) { wraps::Wrap w; sync(); for (auto& q : wrap.d) if (q.on.v) w.d.push_back(q); const wstring n = clean(d->shape == layers::WORDS ? d->text : d->title); std::error_code e; fs::create_directories(sets_folder(), e); fs::path f = sets_folder() / ((n.empty() ? L"Set" : n) + L".vws"); for (int i = 2; fs::exists(f, e); ++i) f = sets_folder() / ((n.empty() ? L"Set" : n) + L" " + std::to_wstring(i) + L".vws"); w.name = f.stem().wstring(); if (write_all(f, wraps::save(w))) { list_wraps(); say(L"Kept as \"" + w.name + L"\". Find it under the folder at the top left.", GREEN); } else say(L"I couldn't save it.", RED); } }
        else if (id == C_COVER) { if (d) { const bool on = d->twin != c3::COVER; c_edit([&] { if (on) cover_with(*d); else { d->twin = 0; d->y = 0; d->x = 0; const float k = .9f / max(d->w, d->h); d->w *= k; d->h *= k; } }); say(on ? L"It covers the whole car now, under the other decals. Size and Turn change the pattern, and dragging the car's paint slides it." : L"One decal again, on the top."); } }
        else if (id == C_GLASS) { if (d) { c_edit([&] { d->glass = !d->glass; }); say(d->glass ? L"It goes over the windows too. In the game that can take a restart to show." : L"Only on the paint again."); } }
        else if (id == C_KEYS) fly = fly == 6 ? 0 : 6; else if (id == C_SHOT) car_picture();
        else if (id >= C_NUM && d) { numbering = id - C_NUM; num_text.clear(); caret = 0; typing = true; searching = texting = false; }
        InvalidateRect(win, nullptr, FALSE); return true;
    }
    if (id == C_DECAL || id == C_CAR) to_car_side(id == C_CAR); else if (id == C_PICK) { fly = fly == 3 ? 0 : 3; search.clear(); searching = typing = fly == 3; caret = 0; }
    else if (id >= C_SIDE && id < C_SIDE + 5) cam_side(id - C_SIDE);
    else if (id == C_NEW) { if (!car || may_leave_wrap()) { if (!car) { fly = 3; } else { wraps::Wrap w; w.car = wrap.car; w.name = L"My Wrap"; w.paint = paint; w.body = body; for (int i = 2; std::any_of(saved.begin(), saved.end(), [&](auto& s) { return s.car == w.car && low(s.name) == low(w.name); }); ++i) w.name = L"My Wrap " + std::to_wstring(i); fresh_wrap(w); say(L"A new, empty wrap."); } } }
    else if (id == C_OPEN) { list_wraps(); fly = fly == 4 ? 0 : 4; }
    else if (id >= C_WRAP_X && id - C_WRAP_X < (int)saved.size()) { const Saved s = saved[id - C_WRAP_X]; if (ask((s.set ? L"Remove the set \"" : L"Remove the wrap \"") + s.name + L"\"? It goes to the Recycle Bin.")) { to_bin({s.file}); list_wraps(); if (linked && !s.set) update_stickers(L"Removed."); } }
    else if (id >= C_WRAP && id < C_WRAP_X) { if (id - C_WRAP < (int)saved.size() && saved[id - C_WRAP].set) { if (!car) say(L"Pick a car first.", TEXT); else { fly = 0; std::vector<uint8_t> b; wraps::Wrap w; if (slurp(saved[id - C_WRAP].file, b) && wraps::load(b, w, image_of)) { const auto was = kept; kept = w.d; paste_kept(false); kept = was; if (auto* q = cchosen(); q && !faces_us(q->side)) cam_side(q->side); say(L"It's where it was when you kept it. Drag it where you want it."); } else say(L"That set couldn't be opened.", RED); } } else if (id - C_WRAP < (int)saved.size() && may_leave_wrap()) { fly = 0; const Saved s = saved[id - C_WRAP]; open_wrap(s); } }
    else if (id >= C_LIST && id < C_WRAP) { auto& all = cars_found(); if (id - C_LIST < (int)all.size()) { const std::string n = all[id - C_LIST]; if (car && n == wrap.car) { fly = 0; typing = searching = false; } else { if (bring && car) { bringing = wrap.d; bring_long = car->m.hi.y - car->m.lo.y; bring_mid = (car->m.hi.z + car->m.lo.z) / 2; } if (may_leave_wrap()) { fly = 0; typing = searching = bring = false; get_car(n); } else bringing.clear(); } } }
    else if (id >= C_LOCK && id < C_LIST) { const int i = id - C_LOCK; if (i < (int)wrap.d.size()) c_edit([&] { wrap.d[i].locked = !wrap.d[i].locked; }); }
    else if (id >= C_EYE && id < C_LOCK) { const int i = id - C_EYE; if (i < (int)wrap.d.size()) c_edit([&] { wrap.d[i].hidden = !wrap.d[i].hidden; }); }
    else if (id >= C_ROW && id < C_EYE) { pick(id - C_ROW, GetKeyState(VK_CONTROL) < 0 || shift_down()); if (const auto* q = cchosen(); q && !covers(*q) && !faces_us(q->side)) { if (q->twin && q->side < 2 && faces_us(1 - q->side)) {} else cam_side(q->side); } }
    else if (d) switch (id) {
        case C_FLIPX: c_edit([&] { all_picked([](auto& q) { q.flip_x = !q.flip_x; }); }); break; case C_FLIPY: c_edit([&] { all_picked([](auto& q) { q.flip_y = !q.flip_y; }); }); break;case C_TWIN: c_edit([&] { const int t = (d->twin + 1) % 3; all_picked([&](auto& q) { q.twin = t; }); }); say(d->twin == 0 ? L"Only on this side." : d->twin == 1 ? L"It's on the other side too, and reads right there." : L"The one on the other side is mirrored now."); break;
        case C_ALL: c_edit([&] { const bool t = !d->all; all_picked([&](auto& q) { q.all = t; }); }); break; case C_QUARTER: c_edit([&] { set_value(1, hand().turn + 90); }); break; case C_CENTER: c_edit([&] { const c3::Decal b = hand(); c3::Decal n = b; n.x = d->side < 2 ? c3::dot(cam_home().at, c3::SIDE[d->side].right) : 0; if (picked() > 1) take_hand(b, n, std::vector<c3::Decal>(wrap.d)); else d->x = n.x; }); break;
        case C_COPY: { auto was = kept; keep_picked(); paste_kept(true); kept = was; break; }
        case C_DEL: c_edit([&] { std::erase_if(wrap.d, [](auto& q) { return q.on.v; }); cs = -1; }); break;
        case C_UP: if (cs + 1 < (int)wrap.d.size()) c_edit([&] { std::swap(wrap.d[cs], wrap.d[cs + 1]); ++cs; }); break; case C_DOWN: if (cs > 0) c_edit([&] { std::swap(wrap.d[cs], wrap.d[cs - 1]); --cs; }); break;
    }
    InvalidateRect(win, nullptr, FALSE); return true;
}
static void car_slide() {  // a slider moved
    c3::Decal* d = cchosen(); if (!d) return; if (held == C_THICK) { if (cs_was.size() != wrap.d.size()) return; c3::Decal n = cs_was[cs]; auto q = path_points(n); spin_points(q, n.x, n.y, n.turn); redo_path(n, q, (float)std::exp(v_line)); n.on.v = true; pen.width = n.line; wrap.d[cs] = n; put_old = true; again3d(); return; }
    if (held == C_TURN) if (const double t = std::round(v_turn / 45) * 45; std::fabs(v_turn - t) < 3) v_turn = t;
    if (cs_was.size() == wrap.d.size() && held != C_SOLID) wrap.d = cs_was; set_value(held == C_SIZE ? 0 : held == C_TURN ? 1 : 2, held == C_SIZE ? std::exp(v_size) : held == C_TURN ? v_turn : v_solid); again3d();
}
static bool copy_new = false; static std::vector<c3::Decal> copy_undo;  // a copy was dragged off: what it was before that
static void car_down(int x, int y, bool twice) {  // on the car itself
    if (!car || !on_canvas(x, y)) return; cam_moves = false; KillTimer(win, 5); SetCapture(win); if (flat_view) return; if (pen.on) { pen_down(x, y, twice); InvalidateRect(win, nullptr, FALSE); return; }
    if (piping) { piping = false; const Spot s = under(x, y); if (s.hit && s.painted && cchosen()) { ready_put(); const Rgb q = paint ? PAINTS[paint].c : body; float c[4] = {}; c3::put(cput, s.P, s.N, s.away, s.fine, c); const auto mix = [&](int i, int base_) { return std::clamp((int)std::lround((c[i] + base_ / 255.f * (1 - c[3])) * 255), 0, 255); }; ink_all({mix(0, q.r), mix(1, q.g), mix(2, q.b)}); } return; }
    const bool more = GetKeyState(VK_CONTROL) < 0;
    if (!more && (cgrip = cgrip_under(x, y)) >= 0) { c_snap(); if (!c_grab(x, y)) cgrip = -1; else { again3d(); return; } }
    bool copy = false; const int i = decal_under(x, y, copy); if (i >= 0) { if (more && GetKeyState(VK_MENU) < 0) { pick(-1); cs = i; } else if (more || shift_down()) { pick(i, true); again3d(); return; } else if (!wrap.d[i].on.v) pick(i); else cs = i; c_snap(); take_side(i, copy); if (GetKeyState(VK_MENU) < 0 && !more && wrap.d.size() + picked() <= MOST_DECALS) { std::vector<c3::Decal> n; for (auto& q : wrap.d) if (q.on.v) { n.push_back(q); q.on.v = false; } const int at = (int)wrap.d.size(); for (auto& q : n) { q.on.v = true; wrap.d.push_back(q); } cs = (int)wrap.d.size() - 1; (void)at; put_old = true; const auto undo = cs_was; cs_was = wrap.d; cgrip = 9; copy_undo = undo; if (!c_grab(x, y)) cgrip = -1; again3d(); return; } copy_undo.clear(); cgrip = 9; if (!c_grab(x, y)) cgrip = -1; again3d(); return; }
    if (shift_down()) { boxing = true; box0 = {x, y}; return; }
    (void)twice; spinning = true; spun = false; spin0 = {x, y}; cam0 = cam;
}
static void car_mouse(int x, int y) {
    if (pen.on && !spinning && !sliding) { pen_move(x, y); return; }
    if (carry >= 0) { if (!on_canvas(x, y) || (cgrip < 0 && !under(x, y).painted)) { InvalidateRect(win, nullptr, FALSE); return; }
        c3::Decal d; const int t = carry; carry = -1; if (!put_on(t, d)) return; const Spot s = under(x, y); int side = side_seen(); float most = c3::dot(s.N, c3::SIDE[side].out) + .15f; for (int i = 0; i < c3::SIDES; ++i) if (const float g = c3::dot(s.N, c3::SIDE[i].out); g > most) { most = g; side = i; }
        d.side = side; d.x = c3::dot(s.P, c3::SIDE[side].right); d.y = c3::dot(s.P, c3::SIDE[side].up); upright(d); c_snap(); copy_undo = cs_was; copy_new = true; pick(-1); wrap.d.push_back(d); cs = (int)wrap.d.size() - 1; sync(); cs_was = wrap.d; put_old = true; cgrip = 9; cgx = cgy = 0; cgrip_was = d; again3d(); return; }
    if (boxing) { InvalidateRect(win, nullptr, FALSE); return; }
    if (cgrip >= 0) { c_move(x, y); return; }
    if (spinning) { if (std::abs(x - spin0.x) + std::abs(y - spin0.y) > S(3)) spun = true; if (spun) { cam = cam0; cam.turn -= (float)((x - spin0.x) / dpi * .35); cam.tilt = std::clamp(cam.tilt + (float)((y - spin0.y) / dpi * .3), -12.f, 89.f); look3d(); } return; }
    if (sliding) { cam = cam0; c3::Lens l; if (lens_of(l)) cam.at = cam0.at - (l.r * (float)(x - spin0.x) - l.u * (float)(y - spin0.y)) * (cam.far_ / l.k); look3d(); }
}
static void car_up() {
    if (pen.on && pen.held >= 0) { pen.held = -1; InvalidateRect(win, nullptr, FALSE); if (!spinning && !sliding) return; }
    if (carry >= 0) { const int t = carry; carry = -1; if (!on_canvas(mouse.x, mouse.y)) add_to_middle(t); }
    if (boxing) { boxing = false; const float x0 = (float)min(box0.x, mouse.x), x1 = (float)max(box0.x, mouse.x), y0 = (float)min(box0.y, mouse.y), y1 = (float)max(box0.y, mouse.y); c3::Lens l; ready_put(); if (lens_of(l)) for (auto& p : cput) { G::PointF q; if (p.copy || p.d->locked || !faces_us(p.d->side) || !see(l, point_of(p, p.x, p.y, false), q)) continue; if (q.X >= x0 && q.X <= x1 && q.Y >= y0 && q.Y <= y1 && !wrap.d[p.from].on.v) pick(p.from, true); } }
    if (spinning && !spun && !pen.on) pick(-1); if (cgrip >= 0) { cgrip = -1; if (copy_new || !copy_undo.empty()) { cs_was = copy_undo; copy_undo.clear(); copy_new = false; } c_commit(); } line_x.on = line_y.on = false; spinning = sliding = false; moved_at = 0; minis_old = minis_old || false; again3d();
}
static void car_wheel(int x, int y, double turns) {
    if (fly == 3 && fly_r.Contains((float)x, (float)y)) { list_from -= (int)std::lround(turns * 2); InvalidateRect(win, nullptr, FALSE); return; } if (fly == 4) { wraps_from -= (int)std::lround(turns); InvalidateRect(win, nullptr, FALSE); return; }
    if (panel() && rows_r.Contains((float)x, (float)y)) { row_c -= (int)std::lround(turns); InvalidateRect(win, nullptr, FALSE); return; } if (!car || !on_canvas(x, y) || cgrip >= 0) return;
    // comes closer to what is under the mouse
    cam_moves = false; KillTimer(win, 5); const float was = cam.far_; cam.far_ = std::clamp(cam.far_ * (float)std::pow(.86, turns), car_far() * .12f, car_far() * 2.2f); const float k = 1 - cam.far_ / was; const Spot s = under(x, y); if (s.hit && turns > 0) cam.at = cam.at + (s.P - cam.at) * k; else if (turns < 0) { const auto h = cam_home().at; cam.at = cam.at + (h - cam.at) * std::min(1.f, -k * .8f); } look3d();
}
static bool car_key(WPARAM k, bool ctrl) {  // true: it was meant for the car
    if (pen.on) { if (k == VK_RETURN) { pen_end(true); return true; } if (k == VK_ESCAPE) { pen_end(false); return true; } if (k == VK_BACK || k == VK_DELETE) { if (pen.edit < 0) { if (!pen.p.empty()) pen.p.pop_back(); pen.now = (int)pen.p.size() - 1; } else if (pen.now >= 0 && pen.now < (int)pen.p.size() && pen.p.size() > (pen.line ? 2u : 3u)) { pen.p.erase(pen.p.begin() + pen.now); pen.now = -1; pen_live(); } InvalidateRect(win, nullptr, FALSE); return true; } if (ctrl && k == 'Z') { pen_end(false); return true; } if (!(k >= '1' && k <= '5')) return true; }
    if (k == VK_ESCAPE) { if (swapping) swapping = false; if (fly) fly = 0; else if (piping) piping = false; else if (flat_view) flat_view = false; else pick(-1); InvalidateRect(win, nullptr, FALSE); return true; } if (busy()) return true;
    if (c3::Decal* d = cchosen(); d && !ctrl && !d->locked) { const float s = shift_down() ? .05f : .005f, x = k == VK_LEFT ? -s : k == VK_RIGHT ? s : 0, y = k == VK_UP ? s : k == VK_DOWN ? -s : 0; if (x || y) { c_edit([&] { const float t = d->side == c3::TOP ? -std::remainder(std::round(-(cam.turn - 90) / 90) * 90, 360.f) * 3.14159265f / 180 : 0; const c3::Decal b = hand(); c3::Decal n = b; n.x += x * std::cos(t) - y * std::sin(t); n.y += x * std::sin(t) + y * std::cos(t); if (picked() > 1) take_hand(b, n, std::vector<c3::Decal>(wrap.d)); else { d->x = n.x; d->y = n.y; } }); return true; } }
    if (cchosen() && (k == VK_DELETE || k == VK_BACK)) { car_press(C_DEL); return true; } if (ctrl && k == 'D') { car_press(C_COPY); return true; } if (ctrl && k == 'C') { if (cchosen()) { keep_picked(); say(L"Copied. Ctrl+V puts it back, on another car too."); } return true; } if (ctrl && k == 'X') { if (cchosen()) { keep_picked(); car_press(C_DEL); } return true; } if (ctrl && k == 'V') { paste_kept(false); return true; } if (ctrl && k == 'G') { car_press(C_GROUP); return true; }
    if (ctrl && k == 'A') { for (auto& d : wrap.d) d.on.v = !d.locked && !d.hidden; cs = -1; for (int i = 0; i < (int)wrap.d.size(); ++i) if (wrap.d[i].on.v) cs = i; InvalidateRect(win, nullptr, FALSE); return true; } if (k == VK_TAB && cchosen()) { car_press(shift_down() ? C_FLIPY : C_FLIPX); return true; } if (!ctrl && k == 'U') { car_press(C_FLAT); return true; } if (!ctrl && k >= '1' && k <= '5') { car_press(C_SIDE + (int)(k - '1')); return true; } if (ctrl && k == 'Z') { c_undo(shift_down()); return true; } if (ctrl && k == 'Y') { c_undo(true); return true; } if (ctrl && k == 'S') { if (car && save_wrap()) say(L"Saved.", GREEN); return true; } if (ctrl && k == '0') { if (car) cam_go(cam_home()); return true; } return true;
}
static const wchar_t* car_cursor(int x, int y) { if (!car || !on_canvas(x, y) || flat_view) return IDC_ARROW; if (piping || boxing || pen.on) return IDC_CROSS; if (cgrip >= 0) return cgrip == 9 ? IDC_SIZEALL : IDC_HAND; if (const int h = cgrip_under(x, y); h >= 0) return h == 9 ? IDC_SIZEALL : IDC_HAND; bool c; return decal_under(x, y, c) >= 0 ? IDC_SIZEALL : IDC_ARROW; }
static void draw_flat(const RECT r) {  // the paint job laid flat, with the car's panels under it
    static std::vector<uint32_t> px; static int side = 0; const int W = r.right - r.left, H = r.bottom - r.top, n = max(16, min(W, H) - S(24)); if (flat3_old || side != n) {
        std::vector<c3::Decal> k2; const auto b = c3::bake(*car, c3::place(*car, wrap.d, k2, false)); side = n; px.assign((size_t)n * n, 0); const Rgb c = paint ? PAINTS[paint].c : body; const float base_[3] = {c.r * .8f + 12, c.g * .8f + 12, c.b * .8f + 14};
        c3::each(n, [&](int y) { for (int x = 0; x < n; ++x) { const int x0 = x * 2048 / n, x1 = max(x0 + 1, (x + 1) * 2048 / n), y0 = y * 2048 / n, y1 = max(y0 + 1, (y + 1) * 2048 / n); float s[3] = {}; int k = 0; for (int j = y0; j < y1; ++j) for (int i = x0; i < x1; ++i, ++k) { const size_t at = (size_t)j * 2048 + i; const float a = b.solid[at]; for (int h = 0; h < 3; ++h) s[h] += b.has[at] & 1 ? base_[h] * (1 - a) + b.color[at * 3 + h] * 255 * a : (h == 0 ? 20.f : h == 1 ? 23.f : 33.f); } px[(size_t)y * n + x] = (uint32_t)(s[0] / k) << 16 | (uint32_t)(s[1] / k) << 8 | (uint32_t)(s[2] / k); } }); flat3_old = false;
    }
    for (int y = r.top; y < r.bottom; ++y) for (int x = r.left; x < r.right; ++x) dib_px[(size_t)y * dw + x] = 0x0E111A; const int X = r.left + (W - n) / 2, Y = r.top + (H - n) / 2; for (int y = 0; y < n; ++y) memcpy(dib_px + (size_t)(Y + y) * dw + X, &px[(size_t)y * n], (size_t)n * 4);
}
static void car_typed() { if (texting) redraw_words(); }
static void car_autosave() {
    static uint64_t last = 0; if (!car_on || !cdirty || !car || wrap.d.empty() || busy() || typing || !linked) return; wraps::Wrap w = wrap; w.paint = paint; w.body = body; const auto b = wraps::save(w); const uint64_t id = project::check(b); if (id == last) return; last = id; std::error_code e; fs::create_directories(folder / L"Editable", e); write_all(folder / L"Editable" / L"autosave.vww", b);
}
static void car_recover() { static bool once_ = false; if (once_) return; once_ = true; const fs::path f = folder / L"Editable" / L"autosave.vww"; std::error_code e; if (!fs::exists(f, e)) return; std::vector<uint8_t> b; wraps::Wrap w; if (slurp(f, b) && wraps::load(b, w, image_of) && car_number(w.car) && ask(L"You have a wrap for the " + car_title(w.car) + L" from last time that wasn't saved. Open it? No deletes it.", true)) { wrap_next = std::move(w); next_there = true; fly = 0; typing = searching = false; get_car(wrap_next.car); } else fs::remove(f, e); }
static void car_hover(int x, int y) { int n = -1; bool c; if (car && !flat_view && !fly && on_canvas(x, y) && !busy() && what_at(x, y) < 0) n = decal_under(x, y, c); if (n != chover) { chover = n; InvalidateRect(win, nullptr, FALSE); } }
static bool car_math() { return texting || numbering >= 0; }
static void pen_off() { pen.on = false; pen.held = -1; swapping = false; }
static void swap_in(int thumb) { swapping = false; auto* d = cchosen(); c3::Decal n; if (!d || !put_on(thumb, n)) return; c_edit([&] { const float k = n.img->shape(), big = std::max(d->w, d->h); d->img = n.img; d->title = n.title; d->w = k > 1 ? big : big * k; d->h = d->w / k; d->shape = -1; d->text.clear(); d->path.clear(); d->line = 0; d->inked = false; }); }
