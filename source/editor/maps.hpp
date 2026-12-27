// Turns a car model into three maps of how far out its paint is: seen from the side, the top and the back.
#pragma once
#include "model.hpp"
#include <cstdio>
#include <limits>
#include <utility>

constexpr double NONE = std::numeric_limits<double>::quiet_NaN();
struct Grid {
    double u0, du, v0, dv; int nu, nv; std::vector<double> h;
    Grid(double a, double b, double s, double c, double e, double t) : u0(a), du(s), v0(c), dv(t), nu((int)std::floor((b - a) / s + 1e-6) + 1), nv((int)std::floor((e - c) / t + 1e-6) + 1), h((size_t)nu * nv, NONE) {}
    double& operator()(int i, int j) { return h[(size_t)j * nu + i]; }
    double operator()(int i, int j) const { return h[(size_t)j * nu + i]; }
};

inline bool has(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }
// What isn't bodywork: things that stick out of it, hang on it or move by themselves, and everything inside.
inline bool not_body(const std::string& n) {
    for (const char* t : {"handle", "mirror", "wiper", "wheel", "sus_", "shock", "caliper", "hub_", "brakedisc", "camber", "driveshaft", "drive_shaft", "axle", "damper",
             "steer", "seat", "interior", "engine", "strut", "aerial", "antenna", "exhaust", "sunvisor", "pedal", "dials", "shifter", "plate", "archliner", "radiator", "fuel_tank", "towbar", "misc_", "roofrack", "siren"})
        if (has(n, t)) return true;
    return false;
}
inline std::vector<char> body_bones(const std::vector<Bone>& bones) {
    std::vector<char> ok(bones.size(), 1);
    for (size_t i = 0; i < bones.size(); ++i)
        for (int b = (int)i, k = 0; b >= 0 && b < (int)bones.size() && k < 64; b = bones[b].parent, ++k) if (not_body(bones[b].name)) { ok[i] = 0; break; }
    return ok;
}

// Which part that opens each bone belongs to: '1' the front doors, '2' and '3' the ones behind, '4' the hood, '5' the trunk.
inline std::vector<char> opening_bones(const std::vector<Bone>& bones) {
    std::vector<char> out(bones.size(), '0');
    for (size_t i = 0; i < bones.size(); ++i)
        for (int b = (int)i, k = 0; b >= 0 && b < (int)bones.size() && k < 64; b = bones[b].parent, ++k) {
            const std::string& n = bones[b].name;
            if (n == "door_dside_f" || n == "door_pside_f" ) { out[i] = '1'; break; }
            if (n == "bonnet" || n == "hood") { out[i] = '4'; break; }
            if (n == "boot" || n == "tailgate" || n == "trunk") { out[i] = '5'; break; }
            if (n == "door_dside_m" || n == "door_pside_m") { out[i] = '2'; break; }
            if (n == "door_dside_r" || n == "door_pside_r") { out[i] = '3'; break; }
        }
    return out;
}
// The outermost surface, looking along an axis (sign: which way is out). The model is made of flat faces, but its
// light directions belong to a smooth surface: the height follows that surface.
inline Grid cast(const std::vector<Tri>& tris, int axis, int sign, int ua, int va, bool flip, Grid g, const std::vector<char>& opens, std::vector<char>& part, std::vector<double>& deep) {
    part.assign(g.h.size(), 0);
    std::vector<double> top(g.h.size(), -1e9);
    for (const Tri& t : tris) {
        double u[3], v[3], z[3];
        for (int i = 0; i < 3; ++i) { u[i] = at(t.p[i], ua) * (flip ? -1 : 1); v[i] = at(t.p[i], va); z[i] = at(t.p[i], axis) * sign; }
        const int i0 = std::max(0, (int)std::ceil((std::min({u[0], u[1], u[2]}) - g.u0) / g.du - 1e-7)), i1 = std::min(g.nu - 1, (int)std::floor((std::max({u[0], u[1], u[2]}) - g.u0) / g.du + 1e-7));
        const int j0 = std::max(0, (int)std::ceil((std::min({v[0], v[1], v[2]}) - g.v0) / g.dv - 1e-7)), j1 = std::min(g.nv - 1, (int)std::floor((std::max({v[0], v[1], v[2]}) - g.v0) / g.dv + 1e-7));
        if (i0 > i1 || j0 > j1) continue;
        const double den = (v[1] - v[2]) * (u[0] - u[2]) + (u[2] - u[1]) * (v[0] - v[2]);
        if (std::fabs(den) < 1e-12) continue;
        V3 flat = cross(t.p[1] - t.p[0], t.p[2] - t.p[0]); flat = flat * (1 / len(flat));
        double face = at(flat, axis) * sign;
        const V3 mean = t.n[0] + t.n[1] + t.n[2];
        const bool outward = at(mean, axis) * sign > 0;  // the inside of a panel isn't paint
        if (dot(flat, mean) < 0) { flat = flat * -1; face = -face; }
        for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) {
            const double x = g.u0 + i * g.du, y = g.v0 + j * g.dv;
            const double a = ((v[1] - v[2]) * (x - u[2]) + (u[2] - u[1]) * (y - v[2])) / den, b = ((v[2] - v[0]) * (x - u[2]) + (u[0] - u[2]) * (y - v[2])) / den, c = 1 - a - b;
            if (a < -1e-6 || b < -1e-6 || c < -1e-6) continue;
            const double h = a * z[0] + b * z[1] + c * z[2];
            double& best = top[(size_t)j * g.nu + i];
            if (h <= best) continue;
            best = h;
            part[(size_t)j * g.nu + i] = t.bone >= 0 && t.bone < (int)opens.size() ? opens[t.bone] : '0';
            if (!outward || face < 0.30) { g(i, j) = NONE; continue; }  // too steep to be seen from here
            const V3 q = t.p[0] * a + t.p[1] * b + t.p[2] * c;
            const double w[3] = {a, b, c}; double lift = 0;
            for (int k = 0; k < 3; ++k) lift += w[k] * dot(t.p[k] - q, t.n[k]) * dot(t.n[k], flat);
            g(i, j) = h + std::clamp(lift * 0.5, -0.004, 0.004) / std::max(face, 0.5);
        }
    }
    deep = std::move(top);
    return g;
}

// Panel gaps, and small things on the paint that aren't a part of their own (badges, bolts, washer nozzles), are
// taken out: along u and along v a strip is pulled over them.
// away: places to leave out in any case (where a door handle was).
inline void clean(Grid& g, double wide, double deep, const std::vector<char>& away, bool half = false) {
    // half: the map starts at the middle of the car, and the other half is its mirror image
    auto side = [&](int i) { return half && i < 0 ? -i : i; };
    std::vector<char> odd = away;
    auto run = [&](bool along_u) {
        const int n = along_u ? g.nu : g.nv, m = along_u ? g.nv : g.nu, k = std::max(1, (int)std::lround(wide / 2 / (along_u ? g.du : g.dv)));
        std::vector<double> a(n), hi(n), lo(n), cl(n), op(n);
        for (int j = 0; j < m; ++j) {
            for (int i = 0; i < n; ++i) a[i] = along_u ? g(i, j) : g(j, i);
            auto window = [&](const std::vector<double>& s, std::vector<double>& o, bool top) {
                for (int i = 0; i < n; ++i) {
                    double best = NONE;
                    for (int w = along_u && half ? i - k : std::max(0, i - k); w <= std::min(n - 1, i + k); ++w) if (const int q = along_u ? side(w) : w; q < n && !std::isnan(s[q]) && (std::isnan(best) || (top ? s[q] > best : s[q] < best))) best = s[q];
                    o[i] = best;
                }
            };
            window(a, hi, true); window(hi, cl, false); window(a, lo, false); window(lo, op, true);
            for (int i = 0; i < n; ++i) if (!std::isnan(a[i]) && (cl[i] - a[i] > deep || a[i] - op[i] > deep)) odd[along_u ? (size_t)j * g.nu + i : (size_t)i * g.nu + j] = 1;
        }
    };
    run(true); run(false);
    std::vector<char> more = odd;
    for (int j = 0; j < g.nv; ++j) for (int i = 0; i < g.nu; ++i) if (odd[(size_t)j * g.nu + i])
        for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) if (i + a >= 0 && i + a < g.nu && j + b >= 0 && j + b < g.nv) more[(size_t)(j + b) * g.nu + i + a] = 1;
    // also small holes, from parts that were left out
    const int far_u = (int)std::lround(0.30 / g.du), far_v = (int)std::lround(0.05 / g.dv);
  for (int pass = 0; pass < 3; ++pass) {
    const Grid was = g;
    auto good = [&](int i, int j) { i = side(i); return i >= 0 && i < g.nu && j >= 0 && j < g.nv && !more[(size_t)j * g.nu + i] && !std::isnan(was(i, j)); };
    for (int j = 0; j < g.nv; ++j) for (int i = 0; i < g.nu; ++i) {
        if (good(i, j)) continue;
        double sum = 0, weight = 0;
        auto between = [&](int di, int dj, int reach, double step) {
            int a = 1, b = 1;
            while (a <= reach && !good(i - a * di, j - a * dj)) ++a;
            while (b <= reach && !good(i + b * di, j + b * dj)) ++b;
            if (a > reach || b > reach) return;
            const double p = was(side(i - a * di), j - a * dj), q = was(side(i + b * di), j + b * dj), l = (a + b) * step, w = 1 / (l * l * l * l);
            if (std::fabs(p - q) > 0.03) return;
            sum += w * (p * b + q * a) / (a + b); weight += w;
        };
        between(1, 0, far_u, g.du); between(0, 1, far_v, g.dv);
        g(i, j) = weight > 0 ? sum / weight : NONE;
    }
    for (size_t i = 0; i < more.size(); ++i) if (more[i] && !std::isnan(g.h[i])) more[i] = 0;  // the next pass can build on it
  }
}
// Seen through the wheel arches and under the car: the frame. Those are pieces far inside, apart from the rest.
inline void drop_inside(Grid& g, double most) {
    std::vector<int> stack; std::vector<char> seen(g.h.size(), 0);
    for (size_t s = 0; s < g.h.size(); ++s) {
        if (seen[s] || std::isnan(g.h[s])) continue;
        std::vector<int> piece; std::vector<double> h; stack.assign(1, (int)s); seen[s] = 1;
        while (!stack.empty()) {
            const int c = stack.back(); stack.pop_back(); piece.push_back(c); h.push_back(g.h[c]);
            const int i = c % g.nu, j = c / g.nu;
            for (auto [a, b] : {std::pair{i - 1, j}, {i + 1, j}, {i, j - 1}, {i, j + 1}}) {
                if (a < 0 || a >= g.nu || b < 0 || b >= g.nv) continue;
                const int q = b * g.nu + a;
                if (!seen[q] && std::fabs(g.h[q] - g.h[c]) < 0.02) { seen[q] = 1; stack.push_back(q); }
            }
        }
        std::nth_element(h.begin(), h.begin() + h.size() / 2, h.end());
        const double area = piece.size() * g.du * g.dv;
        if (area < 0.004 || h[h.size() / 2] < most) for (int c : piece) g.h[c] = NONE;
    }
}
// Where bones are on the car.
inline V3 bone_place(const std::vector<Bone>& bones, int b) {
    V3 p{0, 0, 0};
    for (int k = 0; b >= 0 && b < (int)bones.size() && k < 64; b = bones[b].parent, ++k) {
        const double *q = bones[b].q; const V3 v{q[0], q[1], q[2]}; const V3 t = cross(v, p) * 2;
        p = p + t * q[3] + cross(v, t) + bones[b].t;
    }
    return p;
}
// Where the bodywork really ends, for cutting stickers off there. deep: how far out anything is (-1e9: nothing).
// What is far behind its surroundings is not bodywork: the lining of a wheel arch, the frame, the ground of a gap.
// Gaps between panels and narrow slots count as bodywork, since a sticker goes over them. wheels: places on the grid.
inline std::vector<char> solid_places(const Grid& g, const std::vector<double>& deep, const std::vector<std::pair<double, double>>& wheels, double least) {
    std::vector<char> ok(deep.size(), 0), seen(deep.size(), 0);
    std::vector<int> stack;
    for (size_t s = 0; s < deep.size(); ++s) {
        if (seen[s] || deep[s] < -1e8) continue;
        std::vector<int> piece; std::vector<double> h; double mu = 0, mv = 0; stack.assign(1, (int)s); seen[s] = 1;
        while (!stack.empty()) {
            const int c = stack.back(); stack.pop_back(); piece.push_back(c); h.push_back(deep[c]);
            const int i = c % g.nu, j = c / g.nu; mu += g.u0 + i * g.du; mv += g.v0 + j * g.dv;
            for (auto [a, b] : {std::pair{i - 1, j}, {i + 1, j}, {i, j - 1}, {i, j + 1}}) {
                if (a < 0 || a >= g.nu || b < 0 || b >= g.nv) continue;
                const int q = b * g.nu + a;
                if (!seen[q] && deep[q] > -1e8 && std::fabs(deep[q] - deep[c]) < 0.02) { seen[q] = 1; stack.push_back(q); }
            }
        }
        const double area = piece.size() * g.du * g.dv; mu /= piece.size(); mv /= piece.size();
        std::nth_element(h.begin(), h.begin() + h.size() / 2, h.end());
        bool in = area < 0.004 || h[h.size() / 2] < least;
        for (auto& w : wheels) in |= area < 0.4 && std::hypot(mu - w.first, mv - w.second) < 0.42;
        if (!in) for (int c : piece) ok[c] = 1;
    }
    // Around a wheel: what lies further in than the bodywork around the arch is lining, frame or suspension.
    for (auto& w : wheels) {
        std::vector<double> around;
        for (size_t c = 0; c < deep.size(); ++c) if (ok[c]) {
            const double a = g.u0 + (double)(c % g.nu) * g.du - w.first, b = g.v0 + (double)(c / g.nu) * g.dv - w.second, r = std::hypot(a, b);
            if (r > 0.42 && r < 0.56 && b > -0.05 && b < 0.45) around.push_back(deep[c]);
        }
        if (around.size() < 200) continue;
        std::nth_element(around.begin(), around.begin() + around.size() * 6 / 10, around.end());
        const double body = around[around.size() * 6 / 10];
        for (size_t c = 0; c < deep.size(); ++c) if (ok[c]) {
            const double a = g.u0 + (double)(c % g.nu) * g.du - w.first, b = g.v0 + (double)(c / g.nu) * g.dv - w.second;
            if (std::hypot(a, b) < 0.5 && b < 0.42 && deep[c] < body - 0.07) ok[c] = 0;
        }
    }
    auto close = [&](bool along_u, double wide) {
        const int n = along_u ? g.nu : g.nv, m = along_u ? g.nv : g.nu, k = (int)std::lround(wide / (along_u ? g.du : g.dv));
        for (int j = 0; j < m; ++j) {
            int last = -1;
            for (int i = 0; i < n; ++i) {
                auto at_ = [&](int x) -> char& { return ok[along_u ? (size_t)j * g.nu + x : (size_t)x * g.nu + j]; };
                if (!at_(i)) continue;
                if (last >= 0 && i - last > 1 && i - last <= k) for (int x = last + 1; x < i; ++x) at_(x) = 1;
                last = i;
            }
        }
    };
    close(true, 0.02); close(false, 0.06); close(true, 0.02);
    return ok;
}
struct Maps { Grid side, top, back; std::vector<char> side_part, top_part, back_part; };
inline Maps make_maps(const CarModel& car) {
    const auto ok = body_bones(car.bones);
    std::vector<Tri> body;
    struct Box { double y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9; bool any = false; };
    std::vector<Box> handles(car.bones.size());
    double x1 = 0, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
    for (const Tri& t : car.tris) {
        if (t.bone >= 0 && t.bone < (int)ok.size() && !ok[t.bone]) {
            if (has(car.bones[t.bone].name, "handle")) { Box& b = handles[t.bone]; b.any = true; for (auto& p : t.p) { b.y0 = std::min(b.y0, p.y); b.y1 = std::max(b.y1, p.y); b.z0 = std::min(b.z0, p.z); b.z1 = std::max(b.z1, p.z); } }
            continue;
        }
        body.push_back(t);
        for (auto& p : t.p) { x1 = std::max(x1, std::fabs(p.x)); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
    }
    if (body.empty()) throw std::runtime_error("no bodywork");
    const double s = 0.005, e = 1e-5;
    auto snap = [](double v, double t, bool up) { return (up ? std::ceil(v / t) : std::floor(v / t)) * t; };
    // both halves of a car are the same: the better seen half of the two
    auto fold = [](Grid a, const Grid& b) { for (size_t i = 0; i < a.h.size(); ++i) a.h[i] = std::isnan(a.h[i]) ? b.h[i] : std::isnan(b.h[i]) ? a.h[i] : std::fabs(a.h[i] - b.h[i]) < 0.002 ? (a.h[i] + b.h[i]) / 2 : std::min(a.h[i], b.h[i]); return a; };
    const Grid gs(snap(y0, .05, false) + e, snap(y1, .05, true), s, snap(z0, .01, false) + e, snap(z1, .01, true), s);
    const Grid gt(e, snap(x1, .05, true), s, snap(y0, .05, false) + e, snap(y1, .05, true), s);
    const Grid gb(e, snap(x1, .05, true), s, snap(z0, .01, false) + e, snap(z1, .01, true), s);
    const auto opens = opening_bones(car.bones);
    std::vector<char> p1, p2, p3, p4, p5, p6;
    std::vector<double> d1, d2, d3, d4, d5, d6;
    Maps m{fold(cast(body, 0, -1, 1, 2, false, gs, opens, p1, d1), cast(body, 0, 1, 1, 2, false, gs, opens, p2, d2)), fold(cast(body, 2, 1, 0, 1, false, gt, opens, p3, d3), cast(body, 2, 1, 0, 1, true, gt, opens, p4, d4)), fold(cast(body, 1, -1, 0, 2, false, gb, opens, p5, d5), cast(body, 1, -1, 0, 2, true, gb, opens, p6, d6)), {}, {}, {}};
    // both halves again; where nothing is, whatever is nearest
    auto join = [](const Grid& g, std::vector<char> a, const std::vector<char>& b) {
        std::vector<int> next, now;
        for (size_t i = 0; i < a.size(); ++i) { a[i] = std::max(a[i], b[i]); if (a[i]) now.push_back((int)i); }
        while (!now.empty()) {
            next.clear();
            for (int c : now) {
                const int i = c % g.nu, j = c / g.nu;
                for (auto [x, y] : {std::pair{i - 1, j}, {i + 1, j}, {i, j - 1}, {i, j + 1}})
                    if (x >= 0 && x < g.nu && y >= 0 && y < g.nv && !a[(size_t)y * g.nu + x]) { a[(size_t)y * g.nu + x] = a[c]; next.push_back(y * g.nu + x); }
            }
            now.swap(next);
        }
        return a;
    };
    m.side_part = join(gs, p1, p2); m.top_part = join(gt, p3, p4); m.back_part = join(gb, p5, p6);
    std::vector<std::pair<double, double>> wheels;
    for (size_t i = 0; i < car.bones.size(); ++i) {
        const std::string& n = car.bones[i].name;
        if (n == "wheel_lf" || n == "wheel_lr" || n == "wheel_lm1" || n == "wheel_lm2" || n == "wheel_lm3") { const V3 p = bone_place(car.bones, (int)i); wheels.push_back({p.y, p.z}); }
    }
    auto edge = [](const Grid& g, std::vector<char>& part, std::vector<double> a, const std::vector<double>& b, const std::vector<std::pair<double, double>>& w, double least) {
        for (size_t i = 0; i < a.size(); ++i) a[i] = std::max(a[i], b[i]);
        const auto ok = solid_places(g, a, w, least);
        for (size_t i = 0; i < part.size(); ++i) if (!ok[i]) part[i] = '9';
    };
    edge(gs, m.side_part, d1, d2, wheels, x1 * 0.5); edge(gt, m.top_part, d3, d4, {}, -1e8); edge(gb, m.back_part, d5, d6, {}, -1e8);
    drop_inside(m.side, x1 * 0.55);
    std::vector<char> none_s(m.side.h.size(), 0), none_t(m.top.h.size(), 0), none_b(m.back.h.size(), 0);
    for (const Box& b : handles) if (b.any && b.y1 - b.y0 < .5 && b.z1 - b.z0 < .3)
        for (int j = 0; j < gs.nv; ++j) for (int i = 0; i < gs.nu; ++i) {
            const double y = gs.u0 + i * gs.du, z = gs.v0 + j * gs.dv;
            if (y > b.y0 - .05 && y < b.y1 + .05 && z > b.z0 - .035 && z < b.z1 + .035) none_s[(size_t)j * gs.nu + i] = 1;
        }
    clean(m.side, .06, .004, none_s); clean(m.top, .06, .004, none_t, true);
    double rear = -1e9;
    for (double h : m.back.h) if (!std::isnan(h)) rear = std::max(rear, h);
    for (double& h : m.back.h) if (h < rear - 1.1) h = NONE;  // up front: the windshield, seen through nothing
    clean(m.back, .06, .004, none_b, true);
    return m;
}
// Every so many steps of a map.
inline Grid thin(const Grid& g, int nu, int nv) {
    Grid o = g; o.du = g.du * nu; o.dv = g.dv * nv; o.nu = (g.nu - 1) / nu + 1; o.nv = (g.nv - 1) / nv + 1; o.h.assign((size_t)o.nu * o.nv, NONE);
    for (int j = 0; j < o.nv; ++j) for (int i = 0; i < o.nu; ++i) o(i, j) = g(i * nu, j * nv);
    return o;
}

// A pickup's bed is a model of its own, hung on a bone of the car.
inline bool bed_place(const CarModel& car, V3& where) {
    for (size_t i = 0; i < car.bones.size(); ++i) if (car.bones[i].name == "mod_bed_attach") {
        where = {0, 0, 0};
        for (int b = (int)i, k = 0; b >= 0 && b < (int)car.bones.size() && k < 64; b = car.bones[b].parent, ++k) where = where + car.bones[b].t;
        return true;
    }
    return false;
}
inline void add_part(CarModel& car, const CarModel& part, V3 where) {
    const int first = (int)car.bones.size();
    for (Bone b : part.bones) { if (b.parent >= 0) b.parent += first; car.bones.push_back(b); }
    for (Tri t : part.tris) { for (auto& p : t.p) p = p + where; if (t.bone >= 0) t.bone += first; car.tris.push_back(t); }
}

// ---- the file for Car Stickers ----
inline const std::string& letters() { static const std::string a = [] { std::string o; for (char c = 35; c < 126; ++c) if (c != '\\' && c != '"') o += c; return o; }(); return a; }
inline std::string write_map(const char* name, const Grid& g) {
    int i0 = g.nu, i1 = -1, j0 = g.nv, j1 = -1; double low = 1e9, high = -1e9;
    for (int j = 0; j < g.nv; ++j) for (int i = 0; i < g.nu; ++i) if (!std::isnan(g(i, j))) { i0 = std::min(i0, i); i1 = std::max(i1, i); j0 = std::min(j0, j); j1 = std::max(j1, j); low = std::min(low, g(i, j)); high = std::max(high, g(i, j)); }
    if (i1 < i0) return {};
    const std::string& A = letters(); const int N = (int)A.size(), most = N * N - 2;  // the last one, ~~, is a hole
    const double step = std::max((high - low) / most, 1e-5);
    char b[256]; snprintf(b, sizeof b, "    %s = {\n        base = %.6f, step = %.9f, u = %.5f, du = %.5f, v = %.5f, dv = %.5f,\n        rows = {\n", name, low, step, std::round((g.u0 + i0 * g.du) * 1e3) / 1e3 + 0., g.du, std::round((g.v0 + j0 * g.dv) * 1e3) / 1e3 + 0., g.dv);
    std::string o = b;
    for (int j = j0; j <= j1; ++j) {
        o += "            \"";
        for (int i = i0; i <= i1; ++i) {
            if (std::isnan(g(i, j))) { o += "~~"; continue; }
            const int n = std::min(most, (int)std::lround((g(i, j) - low) / step)); o += A[n / N]; o += A[n % N];
        }
        o += "\",\n";
    }
    return o + "        },\n    },\n";
}
// Which part each place is on, every centimeter, a digit each (see opening_bones), 9 where there is no bodywork. A row says how often each digit comes.
inline std::string write_parts(const char* name, const Grid& g, const std::vector<char>& part) {
    if (part.empty()) return {};
    char b[200]; snprintf(b, sizeof b, "        %s = {\n            u = %.3f, v = %.3f, d = %.3f,\n            rows = {\n", name, g.u0, g.v0, g.du * 2);
    std::string o = b;
    for (int j = 0; j < g.nv; j += 2) {
        o += "                \"";
        for (int i = 0; i < g.nu;) {
            const char c = part[(size_t)j * g.nu + i]; int n = 0;
            for (; i < g.nu && part[(size_t)j * g.nu + i] == c; i += 2) ++n;
            o += c; o += ':'; o += std::to_string(n); o += ' ';
        }
        o += "\",\n";
    }
    return o + "            },\n        },\n";
}
inline std::string write_shape(const Maps& m, const std::string& title) {
    std::string o = "-- " + title + ": how far out its paint is, for Car Stickers. Made by Make Car Shapes from your own game.\n-- side: u along the car, v height. top: u from the middle to a side, v along the car. back: u like top, v height.\nreturn {\n";
    // VISE doesn't load a file of more than 256 KB: big vehicles get a coarser map
    static const int STEPS[][6] = {{8, 2, 2, 8, 4, 2}, {10, 3, 3, 10, 5, 3}, {12, 4, 4, 12, 6, 4}, {16, 5, 5, 16, 8, 5}, {20, 6, 6, 20, 10, 6}, {28, 9, 9, 28, 14, 9}, {40, 12, 12, 40, 20, 12}};
    std::string all;
    for (auto& s : STEPS) {
        all = o + write_map("side", thin(m.side, s[0], s[1])) + write_map("top", thin(m.top, s[2], s[3])) + write_map("back", thin(m.back, s[4], s[5])) + "    parts = {\n        edge = true,\n" + write_parts("side", m.side, m.side_part) + write_parts("top", m.top, m.top_part) + write_parts("back", m.back, m.back_part) + "    },\n}\n";
        if (all.size() <= 240000) break;
    }
    return all;
}
