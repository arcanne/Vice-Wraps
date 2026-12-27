// Turns the pictures in "My Stickers" into car stickers for the Car Stickers mod (VISE, GTA VI 1.0.2.1).
//
// For every picture it writes one texture file (mods/textures), a set of small flat tiles for each size plus their
// list (mods/stream/addon), and scripts/lib/car_sticker_list.luau, which tells the mod what there is. Stickers whose
// picture is gone are removed. It only touches files it made (vst_*).
// The game's own files are only read: the table of contents of one texture file.
//
// Texture layout, hashes and file formats follow VISE's stream-texture and stream-prop tools (MIT).
// Pictures are read with stb_image (public domain).
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>
#include "blob.h"
#include "hard.hpp"
#include "tools.hpp"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#include "stb_image.h"
#include "checker.h"

namespace fs = std::filesystem;
using std::string;
using std::vector;
using Bytes = vector<uint8_t>;

static const char* POOL_REL = "data\\ttdb\\props\\ttdb_props_1_3.ttpf";
static const int WIDTHS[] = {8, 12, 16, 20, 24, 30, 36, 48, 60, 72};  // inches
static const float WHITE = 0.82f;                                      // white paint is not pure white

static string utf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
static Bytes slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f), {});
}
static bool spit(const fs::path& p, const void* d, size_t n) {
    std::ofstream f(p, std::ios::binary);
    f.write((const char*)d, (std::streamsize)n);
    f.flush();
    return (bool)f;
}
template <class T> static T get(const uint8_t* p) { T v; memcpy(&v, p, sizeof v); return v; }
template <class T> static void put(uint8_t* p, T v) { memcpy(p, &v, sizeof v); }

// ---- the game's name hashes ----
static string low(string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
static uint32_t joaat(const string& s) {
    uint32_t h = 0;
    for (unsigned char c : low(s)) { h += c; h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return h;
}
static uint64_t mm3(const string& text) {
    const string d = low(text);
    auto rot = [](uint64_t x, int r) { return x << r | x >> (64 - r); };
    auto mix = [](uint64_t k) { k ^= k >> 33; k *= 0xFF51AFD7ED558CCDull; k ^= k >> 33; k *= 0xC4CEB9FE1A85EC53ull; return k ^ k >> 33; };
    const uint64_t c1 = 0x87C37B91114253D5ull, c2 = 0x4CF5AD432745937Full;
    uint64_t h1 = 0, h2 = 0;
    const size_t n = d.size() / 16;
    const uint8_t* p = (const uint8_t*)d.data();
    for (size_t i = 0; i < n; ++i) {
        uint64_t k1 = get<uint64_t>(p + i * 16), k2 = get<uint64_t>(p + i * 16 + 8);
        h1 ^= rot(k1 * c1, 31) * c2; h1 = (rot(h1, 27) + h2) * 5 + 0x52DCE729;
        h2 ^= rot(k2 * c2, 33) * c1; h2 = (rot(h2, 31) + h1) * 5 + 0x38495AB5;
    }
    uint8_t t[16] = {};
    const size_t left = d.size() - n * 16;
    memcpy(t, p + n * 16, left);
    if (left > 8) h2 ^= rot(get<uint64_t>(t + 8) * c2, 33) * c1;
    if (left) h1 ^= rot(get<uint64_t>(t) * c1, 31) * c2;
    h1 ^= d.size(); h2 ^= d.size();
    h1 += h2; h2 += h1; h1 = mix(h1); h2 = mix(h2); h1 += h2;
    return h1;
}

// ---- the texture pool's table of contents ----
struct Pool { vector<uint64_t> keys, chunks; Bytes records; };
static string read_pool(const fs::path& p, Pool& o) {
    std::ifstream f(p, std::ios::binary);
    uint8_t h[16];
    if (!f.read((char*)h, 16) || memcmp(h, "RDS5", 4)) return "it isn't a texture file I know";
    const uint32_t n = get<uint32_t>(h + 4);
    if (n < 3 || n > 4000000) return "its size table looks wrong";
    o.chunks.resize(n);
    f.read((char*)o.chunks.data(), n * 8ll);
    f.seekg((24 + (n - 1) * 8ll + 255) / 256 * 256);
    if (!f.read((char*)h, 16) || memcmp(h, "ETPF", 4) || get<uint32_t>(h + 4) != 634) return "its table isn't the version I know";
    const uint32_t count = get<uint32_t>(h + 8);
    if (!count || count > 1000000) return "its table looks wrong";
    o.records.resize(count * 16ull);
    o.keys.resize(count);
    f.read((char*)o.records.data(), count * 16ll);
    f.read((char*)o.keys.data(), count * 8ll);
    if (!f) return "its table is cut short";
    for (uint32_t i = 1; i < count; ++i) if (o.keys[i] <= o.keys[i - 1]) return "its table isn't in order";
    return {};
}
struct Shape { int w, h, mips, fmt, mode; uint64_t base; };
static Shape shape(const uint8_t* r) {
    const uint32_t a = get<uint32_t>(r), b = get<uint32_t>(r + 4), c = get<uint32_t>(r + 8);
    return {(int)(a & 0x3FFF) + 1, (int)(a >> 14 & 0x3FFF) + 1, (int)(a >> 28) + (int)(b & 7), (int)(b >> 3 & 0x7F), (int)(b >> 23), (c & 0x1FFFFF) * 4096ull};
}

// ---- pictures ----
struct Image { int w = 0, h = 0; vector<float> px; };  // RGBA, 0-255
static float lanczos(float x) {
    x = std::fabs(x);
    if (x < 1e-5f) return 1;
    if (x >= 3) return 0;
    const float p = 3.14159265f * x;
    return 3 * std::sin(p) * std::sin(p / 3) / (p * p);
}
static vector<float> resize_axis(const vector<float>& in, int w, int h, int out) {  // resizes w, swaps the axes
    vector<float> o((size_t)out * h * 4);
    const float scale = (float)w / out, wide = std::max(scale, 1.f), reach = 3 * wide;
    vector<float> k;
    for (int x = 0; x < out; ++x) {
        const float mid = (x + .5f) * scale - .5f;
        const int a = (int)std::ceil(mid - reach), b = (int)std::floor(mid + reach);
        k.assign(b - a + 1, 0);
        float sum = 0;
        for (int i = a; i <= b; ++i) sum += k[i - a] = lanczos((i - mid) / wide);
        for (int y = 0; y < h; ++y) {
            float s[4] = {};
            for (int i = a; i <= b; ++i) {
                const float* p = &in[((size_t)y * w + std::clamp(i, 0, w - 1)) * 4];
                for (int c = 0; c < 4; ++c) s[c] += p[c] * k[i - a];
            }
            for (int c = 0; c < 4; ++c) o[((size_t)x * h + y) * 4 + c] = s[c] / sum;
        }
    }
    return o;
}
static Image resize(const Image& in, int w, int h) {
    Image o;
    o.w = w; o.h = h;
    o.px = resize_axis(resize_axis(in.px, in.w, in.h, w), in.h, w, h);
    for (float& v : o.px) v = std::clamp(v, 0.f, 255.f);
    return o;
}
// Colors spread into the empty parts, so small versions of the picture don't get dark edges.
static void bleed(Image& im) {
    const int n = im.w * im.h;
    vector<uint8_t> seen(n);
    std::deque<int> q;
    for (int i = 0; i < n; ++i) if (im.px[i * 4 + 3] > 8) { seen[i] = 1; q.push_back(i); }
    while (!q.empty()) {
        const int i = q.front(), x = i % im.w, y = i / im.w;
        q.pop_front();
        const int nx[] = {x + 1, x - 1, x, x}, ny[] = {y, y, y + 1, y - 1};
        for (int k = 0; k < 4; ++k) {
            if (nx[k] < 0 || ny[k] < 0 || nx[k] >= im.w || ny[k] >= im.h) continue;
            const int j = ny[k] * im.w + nx[k];
            if (seen[j]) continue;
            seen[j] = 1;
            memcpy(&im.px[j * 4], &im.px[i * 4], 12);
            q.push_back(j);
        }
    }
}

#include "blocks.inc"

// ---- one sticker ----
struct Sticker { string model, name, line; bool checker = false; };
static uint64_t fnv(const uint8_t* p, size_t n, uint64_t h = 0xCBF29CE484222325ull) { for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x100000001B3ull; return h; }
static uint16_t half_up(float x) {  // a half float, rounded up
    int e;
    const float m = std::frexp(x, &e);  // x = m * 2^e, m in [.5, 1)
    int mant = (int)std::ceil((m * 2 - 1) * 1024);
    e += 14;
    if (mant == 1024) { mant = 0; ++e; }
    return (uint16_t)(e << 10 | mant);
}

struct Tex { uint64_t key = 0; uint32_t name = 0; };
constexpr uint32_t Z_GLOSS = 16 + 664 + 43 * 4;  // number 43 of the sticker's material: how rough it is
constexpr uint32_t Z_FACING = Z_VB + 160;
constexpr float CURVE = .31f;  // car doors, from top to bottom: about 18 degrees for each meter
constexpr uint32_t F_hdDist = 112;  // up to how many meters the picture stays loaded
// The direction a surface faces, as the game keeps it: two numbers of 10 bits on an unfolded octahedron.
static uint32_t facing(float x, float y, float z) {
    const float sum = std::abs(x) + std::abs(y) + std::abs(z);
    x /= sum; y /= sum; z /= sum;
    if (z < 0) { const float a = (1 - std::abs(y)) * (x >= 0 ? 1 : -1), b = (1 - std::abs(x)) * (y >= 0 ? 1 : -1); x = a; y = b; }
    auto bits = [](float v) { return (uint32_t)std::clamp(std::lround((v * .5f + .5f) * 1023), 0l, 1023l); };
    return bits(x) | bits(y) << 10 | 0x800u << 20;
}
// A sheet that reaches from its middle this far left, right, down and up. Light falls on it as if it was bent by
// `curve` (radians for each meter up), so that sheets above each other on a curved door look like one.
static Bytes make_tile(float left, float right, float down, float up, float curve, float u0, float v0, float u1, float v1, uint64_t key, uint32_t name) {
    Bytes z(kZdr, kZdr + kZdrSize);
    const float x = std::max(left, right), y = std::max(down, up);
    // the sheet's sphere and boxes: it stands upright and faces -y
    const float ball[] = {0, 0, 0, std::sqrt(x * x + y * y), -x, 0, -y}, top[] = {x, 0, y}, box[] = {-x, 0, -y, -x, x, 0, y, x};
    memcpy(&z[16 + 32], ball, sizeof ball);
    memcpy(&z[16 + 64], top, sizeof top);
    memcpy(&z[Z_BOX], box, sizeof box);
    // corners are whole numbers between a lowest value and a step for each axis: only those two change
    const float lo[] = {-down, 0, -left}, step[] = {(float)(((double)down + up) / 0xFFFFFF), 1e-9f, (float)(((double)left + right) / 0xFFFF)};
    memcpy(&z[Z_VB + 96], lo, 12);
    memcpy(&z[Z_VB + 112], step, 12);
    const float uv[] = {u0, v1, u1, v1, u1, v0, u0, v0};
    for (int i = 0; i < 8; ++i) put<int16_t>(&z[Z_UV + i * 2], (int16_t)std::lround(uv[i] / 4 * 32767));
    const float turn[] = {-down * curve, -down * curve, up * curve, up * curve};  // the corners: two below, two above
    for (int i = 0; i < 4; ++i) put<uint32_t>(&z[Z_FACING + i * 4], facing(0, -std::cos(turn[i]), std::sin(turn[i])));
    const float cell = std::sqrt(3.f) / 32;  // half the diagonal of a 1/16 m cell
    const float reach = std::sqrt((x + 1 / 32.f) * (x + 1 / 32.f) + (y + 1 / 32.f) * (y + 1 / 32.f) + 1 / 1024.f) + cell;
    put<uint16_t>(&z[Z_IB + 12 + 2], half_up(reach));
    put<uint64_t>(&z[Z_HASH], fnv(&z[Z_IB], Z_IBLEN, fnv(&z[Z_VB], Z_VBLEN)) & ~0xFFull);
    put<uint64_t>(&z[Z_KEY], key);
    put<uint32_t>(&z[Z_NAMEHASH], name);
    put<float>(&z[Z_GLOSS], .3f);  // as glossy as car paint; at 1, as in the sign, the sun doesn't glint on it
    return z;
}
static void add_type(Bytes& t, uint32_t i, const string& model, float w, float h) {
    uint8_t* r = &t[T_REC + i * T_SIZE];
    const uint64_t id = mm3("vise-addon:" + model);
    put(r + 8, mm3(model)); put(r + 32, mm3(model));
    put(r + F_name, joaat(model)); put(r + F_assetName, joaat(model));
    put(r + F_guid, id); put(r + F_id, id);
    const float x = w / 2, y = h / 2, lo[] = {-x, 0, -y}, hi[] = {x, 0, y}, mid[] = {0, 0, 0, std::sqrt(x * x + y * y)}, lod = 250;
    memcpy(r + F_bbMin, lo, 12); memcpy(r + F_bbMax, hi, 12); memcpy(r + F_bsCentre, mid, 16); memcpy(r + F_lodDist, &lod, 4);
    memcpy(r + F_hdDist, &lod, 4);  // the sign it was copied from has 5: further away the sticker went blank
}

// a texture name whose number comes after all of the game's and belongs in this file
static Tex tex_name(const string& model, const Pool& pool) {
    for (int i = 0; i < 2000000; ++i) {
        const string tn = i ? model + "_" + std::to_string(i) : model;
        const uint64_t key = mm3(tn);
        if (key > pool.keys.back() && (key & 3) == 1) return {key, joaat(tn)};
    }
    return {};
}

// Writes a picture as a texture of the given kind (BC7), going by one of the game's with the same kind.
static string make_tex(const string& model, const Image& pic, int w, int h, int mips, int fmt, int mode, const Pool& pool, const fs::path& textures, Tex& out, std::set<string>& keep) {
    vector<Bytes> levels;
    Image level = resize(pic, w, h);
    for (int i = 0; i < mips; ++i) {
        if (i) level = resize(level, std::max(1, level.w / 2), std::max(1, level.h / 2));
        levels.push_back(encode(level));
    }
    const Bytes data = tiled(levels, w, h, mode == 0);
    const uint64_t size = data.size();
    const uint8_t* rec = nullptr;
    vector<uint32_t> pieces;
    for (size_t i = 0; i < pool.keys.size() && !rec; ++i) {
        const Shape t = shape(&pool.records[i * 16]);
        if (t.w != w || t.h != h || t.fmt != fmt || t.mips != mips || t.mode != mode || !t.base) continue;
        pieces.clear();
        uint64_t sum = 0, first = ~0ull;
        for (size_t c = 0; c + 1 < pool.chunks.size(); ++c) {
            const uint64_t a = (pool.chunks[c] >> 30 & 0x3FFFFF) * 4096, b = (pool.chunks[c + 1] >> 30 & 0x3FFFFF) * 4096;
            if (a < t.base + size && b > t.base) { if (pieces.empty()) first = a; pieces.push_back((uint32_t)(b - a)); sum += b - a; }
        }
        if (first == t.base && sum == size && pieces.size() <= 32) rec = &pool.records[i * 16];
    }
    if (!rec) return "the game's texture file has nothing of this kind to go by";
    const Tex id = tex_name(model, pool);
    out.key = id.key; out.name = id.name;
    if (!out.key) return "no free texture number was found";
    Bytes dg(512);
    memcpy(&dg[0], "DGTX", 4);
    put<uint32_t>(&dg[4], 2); put<uint32_t>(&dg[8], 2); put<uint32_t>(&dg[12], mode == 0 ? 65536 : 4096); put<uint64_t>(&dg[16], out.key);
    memcpy(&dg[24], rec, 16);
    put<uint32_t>(&dg[32], get<uint32_t>(&dg[32]) & ~0x1FFFFFu);
    put<uint32_t>(&dg[40], (uint32_t)size); put<uint32_t>(&dg[44], (uint32_t)pieces.size());
    memcpy(&dg[48], pieces.data(), pieces.size() * 4);
    put<uint16_t>(&dg[176], (uint16_t)strlen(POOL_REL));
    memcpy(&dg[178], POOL_REL, strlen(POOL_REL));
    dg.insert(dg.end(), data.begin(), data.end());
    if (!spit(textures / (model + ".dgtex"), dg.data(), dg.size())) return "I couldn't write into mods\\textures";
    keep.insert(model + ".dgtex");
    return {};
}

static string make(const fs::path& pic, const Pool& pool, const fs::path& addon, const fs::path& textures, Sticker& s, std::set<string>& keep, size_t room, size_t slots, bool both) {
    const Bytes file = slurp(pic);
    int w = 0, h = 0, n = 0;
    uint8_t* raw = file.empty() ? nullptr : stbi_load_from_memory(file.data(), (int)file.size(), &w, &h, &n, 4);
    if (!raw) return "I can't read this picture. Save it as a normal PNG and try again";
    s.checker = clear_checkerboard(raw, w, h);
    int x0 = w, y0 = h, x1 = -1, y1 = -1;  // without the empty border
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (raw[((size_t)y * w + x) * 4 + 3] > 8) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < 0) { stbi_image_free(raw); return "the picture is completely see-through"; }
    Image im;
    im.w = x1 - x0 + 1; im.h = y1 - y0 + 1;
    im.px.resize((size_t)im.w * im.h * 4);
    for (int y = 0; y < im.h; ++y) for (int x = 0; x < im.w; ++x) {
        const uint8_t* p = raw + ((size_t)(y + y0) * w + x + x0) * 4;
        const float a = p[3] / 255.f;
        for (int c = 0; c < 3; ++c) im.px[((size_t)y * im.w + x) * 4 + c] = p[c] * a;  // colors count only as much as they show
        im.px[((size_t)y * im.w + x) * 4 + 3] = p[3];
    }
    stbi_image_free(raw);
    const float aspect = (float)im.w / im.h;
    if (aspect > 20 || aspect < .05f) return "it's too long and thin";

    // The picture is cut into small square textures. The game always loads those whole, while it cuts bigger ones down
    // to their smallest version far away, and then shows the sticker blank.
    const bool side = aspect >= 1;
    const float longer = side ? aspect : 1 / aspect;
    const int along = longer >= 1.4f ? 4 : 3, across = longer >= 2.83f ? 1 : longer >= 1.4f ? 2 : 3;
    const int gx = side ? along : across, gy = side ? across : along;
    constexpr int TW = 256;
    constexpr float MORE = .03f;  // how far each goes past its edges, so that nothing shows there
    struct Part { Tex tex; float x0, x1, y0, y1; vector<uint8_t> shows; };  // shows: where it isn't see-through
    vector<Part> parts(gx * gy);
    for (int k = 0; k < gx * gy; ++k) {
        Part& p = parts[k];
        const int c = k % gx, r = k / gx;
        const float mx = MORE * im.w / gx, my = MORE * im.h / gy;
        const int x0 = c ? std::max(0, (int)((float)im.w * c / gx - mx)) : 0, x1 = c + 1 < gx ? std::min(im.w, (int)std::ceil((float)im.w * (c + 1) / gx + mx)) : im.w;
        const int y0 = r ? std::max(0, (int)((float)im.h * r / gy - my)) : 0, y1 = r + 1 < gy ? std::min(im.h, (int)std::ceil((float)im.h * (r + 1) / gy + my)) : im.h;
        p.x0 = (float)x0 / im.w; p.x1 = (float)x1 / im.w; p.y0 = (float)y0 / im.h; p.y1 = (float)y1 / im.h;
        Image part;
        part.w = x1 - x0; part.h = y1 - y0;
        part.px.reserve((size_t)part.w * part.h * 4);
        for (int y = y0; y < y1; ++y) {
            const float* row = &im.px[((size_t)y * im.w + x0) * 4];
            part.px.insert(part.px.end(), row, row + (size_t)part.w * 4);
        }
        Image tex = resize(part, TW, TW);
        bool any = false;
        for (int i = 0; i < TW * TW; ++i) {
            const float a = tex.px[i * 4 + 3] / 255;
            for (int n = 0; n < 3; ++n) tex.px[i * 4 + n] = a > .001f ? std::clamp(tex.px[i * 4 + n] / a, 0.f, 255.f) : 0;
            p.shows.push_back(tex.px[i * 4 + 3] > 8);
            any |= p.shows.back() != 0;
        }
        if (!any) continue;  // nothing to see here, so no tile will use it
        bleed(tex);
        for (int i = 0; i < TW * TW; ++i) for (int n = 0; n < 3; ++n) tex.px[i * 4 + n] *= WHITE;
        const string err = make_tex(s.model + "_p" + std::to_string(k), tex, TW, TW, 7, 99, 4, pool, textures, p.tex, keep);
        if (!err.empty()) return err;
    }

    // tiles
    char b[200];
    string sizes;
    // Car doors are straight from front to back but have folds that run along them, so the tiles are low and wide:
    // about 3 cm high, so that they can follow a fold, and up to 20 cm wide.
    float high = .032f;
    const auto grid = [&](size_t k) {
        const float wide = WIDTHS[k] * .0254f, tall = wide / aspect;
        int cols = std::clamp((int)std::lround(wide / .17f), 1, 8), rows = std::clamp((int)std::lround(tall / high), 1, (int)std::lround(.384f / high));
        cols = std::max(1, (int)std::lround((float)cols / gx)) * gx;  // so that every tile lies in one texture
        rows = std::max(1, (int)std::lround((float)rows / gy)) * gy;
        return std::pair{cols, rows};
    };
    for (; high < .5f; high *= 1.03f) {
        size_t sum = 0, most = 0;
        for (size_t k = 0; k < std::size(WIDTHS); ++k) { const auto [c, r] = grid(k); sum += (size_t)c * r; most = std::max(most, (size_t)c * r); }
        if (sum <= room && most <= T_CAP) break;
    }
    // Where a sticker crosses the edge of the bodywork, short pieces are used instead of whole tiles: as short as there is room for.
    size_t left_over = 0;
    for (size_t k = 0; k < std::size(WIDTHS); ++k) { const auto [c, r] = grid(k); left_over += (size_t)c * r * (both ? 2 : 1); }
    left_over = slots > left_over ? slots - left_over : 0;
    int cuts[std::size(WIDTHS)];
    std::fill(std::begin(cuts), std::end(cuts), 1);
    for (;;) {  // whichever size has the longest ones gets shorter ones next
        size_t best = std::size(WIDTHS), cost = 0;
        float longest = .036f;
        for (size_t k = 0; k < std::size(WIDTHS); ++k) {
            const auto [c, r] = grid(k);
            const size_t more = (size_t)c * r * (cuts[k] == 1 ? 2 : 1);
            const float piece = WIDTHS[k] * .0254f / c / cuts[k];
            if (WIDTHS[k] >= 20 && more <= left_over && piece > longest) { longest = piece; best = k; cost = more; }
        }
        if (best == std::size(WIDTHS)) break;
        ++cuts[best]; left_over -= cost;
    }
    for (size_t k = 0; k < std::size(WIDTHS); ++k) {
        const auto [cols, rows] = grid(k);
        const float wide = WIDTHS[k] * .0254f, tall = wide / aspect, cw = wide / cols, ch = tall / rows;
        // Tiles go a little under their neighbours, so that no paint shows between them: at a fold they part by a millimeter or two.
        // Not further than the textures go past their edges.
        const float ox = std::min(.001f, .028f * wide / gx), oy = std::min({.0025f, ch * .12f, gy > 1 ? .028f * tall / gy : 1.f});
        string list, shorts;
        const int cut = cuts[k];
        for (int set = 0; set < 3; ++set) {  // curved, flat, short
        if ((set == 1 && !both) || (set == 2 && cut < 2)) continue;
        const string end = set == 1 ? "f" : set == 2 ? "s" : "";
        const int n = set == 2 ? cut : 1;
        Bytes types(kZtyp, kZtyp + kZtypSize);
        uint32_t made = 0, files = 0;
        const auto finish = [&] {  // one list of models; it holds T_CAP of them
            put<uint16_t>(&types[T_COUNT], (uint16_t)made); put<uint16_t>(&types[T_COUNT + 2], (uint16_t)made);
            const string file = s.model + "_" + std::to_string(WIDTHS[k]) + end + (files ? "_" + std::to_string(files) : "") + ".ztyp";
            if (!spit(addon / file, types.data(), types.size())) return false;
            keep.insert(file);
            types.assign(kZtyp, kZtyp + kZtypSize); made = 0; ++files;
            return true;
        };
        for (int i = 0; i < rows * cols * n; ++i) {
            const int c = i / n % cols, r = i / n / cols, piece = i % n;
            const Part& p = parts[r / (rows / gy) * gx + c / (cols / gx)];
            // the overlap stops at the picture's own edge
            const float pw = cw / n;
            const bool first = c == 0 && piece == 0, last = c + 1 == cols && piece + 1 == n;
            float u0 = std::max(0.f, (c * cw + piece * pw - ox) / wide), u1 = std::min(1.f, (c * cw + (piece + 1) * pw + ox) / wide);
            float v0 = std::max(0.f, (r * ch - oy) / tall), v1 = std::min(1.f, ((r + 1) * ch + oy) / tall);
            u0 = std::clamp((u0 - p.x0) / (p.x1 - p.x0), 0.f, 1.f); u1 = std::clamp((u1 - p.x0) / (p.x1 - p.x0), 0.f, 1.f);
            v0 = std::clamp((v0 - p.y0) / (p.y1 - p.y0), 0.f, 1.f); v1 = std::clamp((v1 - p.y0) / (p.y1 - p.y0), 0.f, 1.f);
            bool any = false;
            for (int y = (int)(v0 * TW); y < std::ceil(v1 * TW) && !any; ++y) for (int x = (int)(u0 * TW); x < std::ceil(u1 * TW) && !any; ++x) any = p.shows[(size_t)y * TW + x];
            if (!any) continue;
            const string model = s.model + "_" + std::to_string(WIDTHS[k]) + "_" + std::to_string(i) + end;
            const float left = pw / 2 + (first ? 0 : ox), right = pw / 2 + (last ? 0 : ox), up = ch / 2 + (r ? oy : 0), down = ch / 2 + (r + 1 < rows ? oy : 0);
            Bytes z = make_tile(left, right, down, up, set == 1 ? 0 : CURVE, u0, v0, u1, v1, p.tex.key, p.tex.name);
            if (!spit(addon / (model + ".zdr"), z.data(), z.size())) return "I couldn't write into mods\\stream\\addon";
            keep.insert(model + ".zdr");
            if (made == T_CAP && !finish()) return "I couldn't write into mods\\stream\\addon";
            add_type(types, made++, model, pw + 2 * ox, ch + 2 * oy);
            string& to = set == 2 ? shorts : list;
            if (set != 1) to += (to.empty() ? "" : ", ") + std::to_string(i);
        }
        if (made && !finish()) return "I couldn't write into mods\\stream\\addon";
        }
        snprintf(b, sizeof b, "{ w = %d, c = %d, r = %d, %st = { ", WIDTHS[k], cols, rows, both ? "f = true, " : "");
        sizes += b + list + " }";
        if (cut > 1) sizes += ", k = " + std::to_string(cut) + ", e = { " + shorts + " }";
        sizes += " }, ";
    }
    snprintf(b, sizeof b, "%.4f", aspect);
    s.line = "    { model = \"" + s.model + "\", name = \"" + s.name + "\", aspect = " + b + ", sizes = { " + sizes + "} },\n";
    return {};
}

// ---- film for windows ----
// The same model as a tile, with a curved sheet of 81 corners in place of its 4. How meshes are kept: OpenRAGE's notes (docs/rage9-meshlets.md).
// LAYERS: how often its triangles are in it. See-through things are mixed with what is behind them, each time once more: four times is
// solid where once was half. That takes a coarser sheet, since a mesh can have 128 triangles: 14 cm for each step is enough for glass.
template <int S, int LAYERS> static Bytes make_sheet_file(const FilmIn& f, uint64_t key, uint32_t name, float lo[3], float hi[3]) {
    constexpr int N = (S + 1) * (S + 1), T = S * S * 2 * LAYERS; static_assert(T <= 128 && N <= 128); constexpr size_t SYS = Z_VB, POS = 128, NRM = POS + N * 8, TAN = NRM + N * 4, UVS = TAN + N * 4, VLEN = UVS + N * 4, IAT = (VLEN + 255) / 256 * 256, ILEN = 12 + 16 + T * 4 + (N * 2 + 3) / 4 * 4, ALL = (IAT + ILEN + 15) / 16 * 16;
    Bytes z(kZdr, kZdr + SYS); z.resize(SYS + ALL); put<uint32_t>(&z[12], (uint32_t)ALL | 1); uint8_t* g = &z[SYS]; memcpy(g, kZdr + SYS, 128);
    const auto at_ = [](int i) { return i / (S + 1) * (8 / S) * 9 + i % (S + 1) * (8 / S); }; std::vector<float> C(N * 3), F(N * 3), U(N * 2); for (int i = 0; i < N; ++i) { for (int k = 0; k < 3; ++k) { C[i * 3 + k] = f.corners[at_(i) * 3 + k]; F[i * 3 + k] = f.facing[at_(i) * 3 + k]; } for (int k = 0; k < 2; ++k) U[i * 2 + k] = f.places[at_(i) * 2 + k]; }  // of its 9 x 9 corners
    for (int k = 0; k < 3; ++k) { lo[k] = 1e9f; hi[k] = -1e9f; for (int i = 0; i < N; ++i) { lo[k] = std::min(lo[k], C[i * 3 + k]); hi[k] = std::max(hi[k], C[i * 3 + k]); } if (hi[k] - lo[k] < .002f) { lo[k] -= .001f; hi[k] += .001f; } }
    float mid[3], reach = 0; for (int k = 0; k < 3; ++k) mid[k] = (lo[k] + hi[k]) / 2; for (int i = 0; i < N; ++i) { float d = 0; for (int k = 0; k < 3; ++k) d += (C[i * 3 + k] - mid[k]) * (C[i * 3 + k] - mid[k]); reach = std::max(reach, std::sqrt(d)); }
    // corners: whole numbers from a lowest value on, in the order z, y, x; 24, 24 and 16 bits
    const float low_[] = {lo[2], lo[1], lo[0]}, step[] = {(hi[2] - lo[2]) / 0xFFFFFF, (hi[1] - lo[1]) / 0xFFFFFF, (hi[0] - lo[0]) / 0xFFFF}; memcpy(g + 96, low_, 12); memcpy(g + 112, step, 12);
    const auto whole = [](double v, double most) { return (uint64_t)std::clamp(v, 0., most); };
    for (int i = 0; i < N; ++i) {
        const float* p = &C[i * 3]; const uint64_t a = whole(std::round(((double)p[2] - low_[0]) / step[0]), 0xFFFFFF), b = whole(std::round(((double)p[1] - low_[1]) / step[1]), 0xFFFFFF), c = whole(std::round(((double)p[0] - low_[2]) / step[2]), 0xFFFF);
        put<uint64_t>(g + POS + i * 8, a << 8 | (b & 0xFF) | (b >> 8) << 32 | c << 48); put<uint32_t>(g + NRM + i * 4, facing(F[i * 3], F[i * 3 + 1], F[i * 3 + 2])); put<uint32_t>(g + TAN + i * 4, 0xFFFFFFFFu);
        for (int k = 0; k < 2; ++k) put<int16_t>(g + UVS + i * 4 + k * 2, (int16_t)std::lround(U[i * 2 + k] / 4 * 32767));
    }
    const std::pair<int, size_t> streams[] = {{0, POS}, {1, TAN}, {2, NRM}, {3, UVS}}; for (auto [k, at] : streams) put<uint32_t>(g + k * 4, (uint32_t)(at << 7) | (get<uint32_t>(g + k * 4) & 0x7F));
    constexpr size_t TABLE = 16 + 0x400; put<uint32_t>(&z[TABLE + 4 * 4], (uint32_t)NRM); put<uint32_t>(&z[TABLE + 24 * 4], (uint32_t)TAN); put<uint32_t>(&z[TABLE + 28 * 4], (uint32_t)UVS); put<uint32_t>(&z[TABLE + 0x138], (uint32_t)N << 10 | (get<uint32_t>(&z[TABLE + 0x138]) & 0x3FF));
    put<uint32_t>(&z[2456], (uint32_t)(VLEN / 4)); put<uint32_t>(&z[1960], (uint32_t)(ILEN / 4)); put<uint32_t>(&z[1976], 0x60000000u + (uint32_t)IAT); put<uint16_t>(&z[3016], 1); put<uint16_t>(&z[3018], (uint16_t)T); put<uint32_t>(&z[3020], (uint32_t)N << 8);
    uint8_t* q = g + IAT; put<uint16_t>(q, 1); put<uint16_t>(q + 2, 0x8000); put<uint32_t>(q + 4, T); put<uint32_t>(q + 8, N); put<uint16_t>(q + 12, (uint16_t)((N - 1) | (T - 1) << 7)); put<uint16_t>(q + 14, half_up(reach + .12f)); put<uint32_t>(q + 16, 0);
    const auto cell = [](float v) { return (uint32_t)std::clamp((int)std::floor(v * 16 + 2047.5f), 0, 4095); }; put<uint32_t>(q + 20, cell(mid[0]) | cell(mid[1]) << 12); put<uint32_t>(q + 24, cell(mid[2]));
    int t = 0; for (int more = 0; more < LAYERS; ++more) for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) { const uint32_t a = y * (S + 1) + x, b = a + 1, c = a + S + 1, d = c + 1; put<uint32_t>(q + 28 + 4 * t++, a | b << 7 | d << 14); put<uint32_t>(q + 28 + 4 * t++, a | d << 7 | c << 14); } for (int i = 0; i < N; ++i) put<uint16_t>(q + 28 + T * 4 + i * 2, (uint16_t)i);
    const float ball[] = {mid[0], mid[1], mid[2], reach + .02f, lo[0], lo[1], lo[2]}, box[] = {lo[0], lo[1], lo[2], std::min({lo[0], lo[1], lo[2]}), hi[0], hi[1], hi[2], std::max({hi[0], hi[1], hi[2]})}; memcpy(&z[48], ball, sizeof ball); memcpy(&z[80], hi, 12); memcpy(&z[Z_BOX], box, sizeof box);
    put<uint64_t>(&z[Z_HASH], fnv(q, ILEN, fnv(g, VLEN)) & ~0xFFull); put<uint64_t>(&z[Z_KEY], key); put<uint32_t>(&z[Z_NAMEHASH], name); put<float>(&z[Z_GLOSS], .3f); return z;
}
static fs::path find_pool(const fs::path& root) {
    std::error_code ec;
    for (const fs::path& g : {root / L"game", root, root.parent_path() / L"game"})
        if (fs::is_regular_file(g / fs::path(POOL_REL), ec)) return g / fs::path(POOL_REL);
    return {};
}

// Where the decals are. It was called "My Stickers" before 0.10.3: that one is renamed, with all that is in it. When Windows
// doesn't allow that now, the old one stays in use until the program is opened again.
static fs::path find_decals(const fs::path& root) {
    std::error_code e; const fs::path now = root / L"My Decals", old = root / L"My Stickers";
    if (!fs::is_directory(old, e)) return now;
    if (!fs::exists(now, e)) { fs::rename(old, now, e); return e ? old : now; }
    for (const wchar_t* sub : {L"Editable", L""}) {  // both are there: bring over what the new one doesn't have
        std::error_code e2; vector<fs::path> files; for (const auto& f : fs::directory_iterator(old / sub, e2)) if (f.is_regular_file(e2)) files.push_back(f.path());
        if (!files.empty()) fs::create_directories(now / sub, e2);
        for (const auto& f : files) if (!fs::exists(now / sub / f.filename(), e2)) fs::rename(f, now / sub / f.filename(), e2);
        fs::remove(sub[0] ? old / sub : old, e2);  // only goes when it is empty
    }
    return now;
}
fs::path decal_folder(const fs::path& root) { static const fs::path f = find_decals(root); return f; }

// What the pictures in the folder are, so that it shows when one was added, changed or removed.
static string signature(const fs::path& root) {
    std::error_code ec;
    vector<string> all;
    for (const auto& e : fs::directory_iterator(decal_folder(root), ec)) {
        const string x = low(utf8(e.path().extension().wstring()));
        if (x != ".png" && x != ".jpg" && x != ".jpeg" && x != ".bmp") continue;
        std::error_code e2;
        all.push_back(utf8(e.path().filename().wstring()) + "|" + std::to_string(e.file_size(e2)) + "|" + std::to_string((long long)e.last_write_time(e2).time_since_epoch().count()));
    }
    std::sort(all.begin(), all.end());
    uint64_t h = 1469598103934665603ull;
    for (const string& s : all) for (unsigned char c : s + "\n") h = (h ^ c) * 1099511628211ull;
    char b[40]; snprintf(b, sizeof b, "v6-%zu-%016llx", all.size(), (unsigned long long)h);
    return b;
}
bool stickers_are_old(const fs::path&) { return false; }  // since 0.21 decals are painted on, there are no files of their own to make

bool make_stickers(const fs::path& root, Report& r) {
    std::error_code ec;
    const fs::path pictures = decal_folder(root), addon = root / L"mods" / L"stream" / L"addon", textures = root / L"mods" / L"textures", lib = root / L"scripts" / L"lib";
    const fs::path pool_file = find_pool(root);
    if (pool_file.empty() || !fs::is_directory(root / L"scripts", ec)) {
        r.problem = "I couldn't find the game's textures from here. Put Vice Wraps.exe in your Grand Theft Auto VI folder, the one with vodka.exe.";
        return false;
    }
    for (const fs::path& d : {pictures, addon, textures, lib}) {
        fs::create_directories(d, ec);
        if (!fs::is_directory(d, ec)) { r.problem = "I couldn't make the folder " + utf8(d.wstring()); return false; }
    }
    return true;
}
// The decals that were stuck on in tiles, until 0.21. Nothing uses them anymore, but the game still counts each one.
vector<fs::path> old_tiles(const fs::path& root) {
    std::error_code ec; vector<fs::path> v; for (const wchar_t* d : {L"stream\\addon", L"textures"}) for (const auto& e : fs::directory_iterator(root / L"mods" / d, ec)) { const string n = low(utf8(e.path().filename().wstring())), x = low(utf8(e.path().extension().wstring())); if (n.rfind("vst_", 0) == 0 && (x == ".zdr" || x == ".ztyp" || x == ".dgtex")) v.push_back(e.path()); } return v;
}

// The same sheet as a hard part of a car, like its trim: it is drawn with the solid things and stands in front of the glass, so that no
// tint lies over it. Its picture has holes or it doesn't, there is nothing in between.
constexpr uint32_t Z_MODEL_MASK = 16 + 0x80, Z_RECORD = 16 + 0xAE0, Z_WHEN = Z_RECORD + 56;
static Bytes make_hard_file(const FilmIn& f, uint64_t key, uint32_t name, float lo[3], float hi[3]) {
    constexpr uint32_t PTR = 0x50000000; constexpr size_t OLD = Z_VB - 16, NAMES = (OLD + 15) / 16 * 16, VALUES = (NAMES + sizeof kHardNames + 15) / 16 * 16, LIST = VALUES + 8 + sizeof kHardValues, PICS = (LIST + 12 * 8 + 15) / 16 * 16, TITLES = PICS + 2 * 0x50, SYS = TITLES + 2 * 0x20; constexpr int S = 8, N = 81;
    const Bytes a = make_sheet_file<S, 1>(f, key, name, lo, hi); constexpr size_t POS = 128, NRM = POS + N * 8, TAN = NRM + N * 4, UVS = TAN + N * 4, UV1 = UVS + N * 4, MORE = (UV1 + N * 4 + 7) / 8 * 8, VLEN = MORE + N * 8, IAT = (VLEN + 255) / 256 * 256; constexpr size_t WAS = UVS + N * 4, WAS_AT = (WAS + 255) / 256 * 256, ILEN = 12 + 16 + 128 * 4 + (N * 2 + 3) / 4 * 4, ALL = (IAT + ILEN + 15) / 16 * 16;
    Bytes z(16 + SYS + ALL); memcpy(&z[0], &a[0], Z_VB); put<uint32_t>(&z[8], (uint32_t)SYS | (get<uint32_t>(&a[8]) & 0xF)); put<uint32_t>(&z[12], (uint32_t)ALL | 1); uint8_t* s = &z[16]; uint8_t* g = s + SYS; memcpy(g, &a[Z_VB], WAS); memcpy(g + UV1, g + UVS, N * 4); memcpy(g + IAT, &a[Z_VB + WAS_AT], ILEN);
    // the material
    const auto point = [&](size_t at, size_t to) { put<uint32_t>(s + at, to ? PTR + (uint32_t)to : 0); put<uint32_t>(s + at + 4, 0); }; const size_t R = Z_RECORD - 16; const auto old = [&](int i) { return (size_t)(get<uint32_t>(s + 0x3A8 + i * 8) - PTR); };
    memcpy(s + NAMES, kHardNames, sizeof kHardNames); point(VALUES, VALUES + 8); memcpy(s + VALUES + 8, kHardValues, sizeof kHardValues); const size_t pics[12] = {old(0), old(5), 0, old(3), old(4), PICS, PICS + 0x50}; for (int i = 0; i < 12; ++i) point(LIST + i * 8, pics[i]);
    for (int i = 0; i < 2; ++i) { memcpy(s + PICS + i * 0x50, s + old(3), 0x50); point(PICS + i * 0x50 + 48, TITLES + i * 0x20); memcpy(s + TITLES + i * 0x20, i ? kHardPicture2 : kHardPicture1, 0x20); memcpy(s + TITLES + i * 0x20, s + get<uint32_t>(s + old(3) + 48) - PTR, 8); }
    put<uint32_t>(s + R, 0x412DA645); point(R + 8, VALUES); point(R + 16, LIST); point(R + 32, NAMES); put<uint32_t>(s + R + 56, 0x01500300); put<uint32_t>(s + R + 60, 0xFF08); put<uint32_t>(&z[Z_MODEL_MASK], 0xFF08);
    // its corners: a second place on the picture, and eight bytes the game bends cars with
    constexpr size_t TABLE = 0x400; put<uint32_t>(s + TABLE + 29 * 4, (uint32_t)UV1); s[TABLE + 0xD0 + 29] = 4; s[TABLE + 0x104 + 29] = 38; put<uint32_t>(s + TABLE + 33 * 4, (uint32_t)MORE); s[TABLE + 0xD0 + 33] = 8; s[TABLE + 0x104 + 33] = 16; put<uint32_t>(s + TABLE + 0x138, (uint32_t)N << 10 | 32 << 2 | 1);
    put<uint32_t>(g + 4 * 4, (uint32_t)(UV1 << 7) | 0x28); put<uint32_t>(g + 17 * 4, (uint32_t)(MORE << 7) | 0x42); constexpr size_t V = 0x980; put<uint32_t>(s + V + 8, (uint32_t)(VLEN / 4)); put<uint32_t>(&z[1976], 0x60000000u + (uint32_t)IAT);
    put<uint64_t>(&z[Z_HASH], fnv(g + IAT, ILEN, fnv(g, VLEN)) & ~0xFFull); return z;
}
// The game draws the glass after what is stuck on things, so a film shows dull and dark behind the tint. Two more kinds of each sheet
// are drawn before it: "_e", made like a hard part of a car (make_hard_file), and "_d", a sticker among the things that have holes.
// car_wraps.luau takes the one that was picked in the menu.
struct FilmKind { const char* end; uint32_t when, mask; }; constexpr FilmKind FILM_KINDS[] = {{"", 2, 0xFF04}, {"_e", 3, 0xFF08}, {"_d", 3, 0xFF08}};
string make_film(const fs::path& root, const string& name, const vector<FilmIn>& films, int only) {
    std::error_code ec; const fs::path addon = root / L"mods" / L"stream" / L"addon", textures = root / L"mods" / L"textures", pool_file = find_pool(root); if (pool_file.empty()) return "I couldn't find the game's textures"; if (films.size() > T_CAP) return "it has too many windows";
    fs::create_directories(addon, ec); fs::create_directories(textures, ec); static Pool pool; if (pool.keys.empty()) if (const string bad = read_pool(pool_file, pool); !bad.empty()) { pool = {}; return "I can't use the game's texture file: " + bad; }
    Bytes types[3]; for (Bytes& t : types) t.assign(kZtyp, kZtyp + kZtypSize); uint32_t made = 0; std::set<string> keep;
    for (const auto& f : films) {
        const string model = name + "_" + std::to_string(&f - films.data()); if (f.empty) continue; Image im; im.w = im.h = 256; im.px.resize(256 * 256 * 4); for (size_t i = 0; i < im.px.size(); ++i) im.px[i] = f.px[i]; bleed(im); for (size_t i = 0; i < im.px.size(); ++i) if (i % 4 != 3) im.px[i] *= WHITE;
        Tex tex; if (const string e = make_tex(model, im, 256, 256, 7, 99, 4, pool, textures, tex, keep); !e.empty()) return e;
        float lo[3], hi[3];
        for (int k = 0; k < 3; ++k) { if (only >= 0 && k != only) continue; Bytes z = k == 1 ? make_hard_file(f, tex.key, tex.name, lo, hi) : make_sheet_file<8, 1>(f, tex.key, tex.name, lo, hi); const FilmKind& q = FILM_KINDS[k]; const string one = model + q.end; if (k != 1) { put<uint32_t>(&z[Z_WHEN], (get<uint32_t>(&z[Z_WHEN]) & ~0xFF00u) | q.when << 8); put<uint32_t>(&z[Z_WHEN + 4], q.mask); put<uint32_t>(&z[Z_MODEL_MASK], q.mask); put<float>(&z[Z_GLOSS], k ? .05f : .3f); } if (!spit(addon / (one + ".zdr"), z.data(), z.size())) return "I couldn't write into mods\\stream\\addon";
        add_type(types[k], made, one, 1, 1); uint8_t* r = &types[k][T_REC + made * T_SIZE]; memcpy(r + F_bbMin, lo, 12); memcpy(r + F_bbMax, hi, 12); float ball[4], d = 0; for (int k = 0; k < 3; ++k) { ball[k] = (lo[k] + hi[k]) / 2; d += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4; } ball[3] = std::sqrt(d); memcpy(r + F_bsCentre, ball, 16); } ++made;
    }
    for (int k = 0; k < 3; ++k) { if (only >= 0 && k != only) continue; Bytes& t = types[k]; put<uint16_t>(&t[T_COUNT], (uint16_t)made); put<uint16_t>(&t[T_COUNT + 2], (uint16_t)made); if (!spit(addon / (name + FILM_KINDS[k].end + ".ztyp"), t.data(), t.size())) return "I couldn't write into mods\\stream\\addon"; } return "";
}
// The game knows every model that is there when it starts, and reads it from the disk when it is needed. One that is gone by
// then takes the game down with it. So while it runs only what was made since may go.
static bool since_start(const fs::path& p, uint64_t since) { WIN32_FILE_ATTRIBUTE_DATA a; return since && GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a) && ((uint64_t)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime) > since; }
void drop_films(const fs::path& root, const vector<string>& keep, bool playing, uint64_t since) {
    std::error_code ec; vector<fs::path> gone; for (const wchar_t* d : {L"stream\\addon", L"textures"}) for (const auto& e : fs::directory_iterator(root / L"mods" / d, ec)) { const string n = low(utf8(e.path().filename().wstring())); if (n.rfind("vwg_", 0) != 0) continue; bool stays = false; for (auto& k : keep) stays = stays || n.rfind(k + "_", 0) == 0 || n == k + ".ztyp"; const string stem = n.substr(0, n.rfind('.')); if (stem.size() > 2 && (stem.rfind("_a") == stem.size() - 2 || stem.rfind("_b") == stem.size() - 2 || stem.rfind("_c") == stem.size() - 2)) stays = false;  // kinds of before 0.22.1
        if (!stays && (!playing || since_start(e.path(), since))) gone.push_back(e.path()); } for (auto& p : gone) fs::remove(p, ec);
}
