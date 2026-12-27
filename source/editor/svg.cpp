// SVG files as pictures, with NanoSVG (zlib license, see "Font licenses.txt"). It knows shapes, colors and gradients, not text.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define NANOSVG_ALL_COLOR_KEYWORDS
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg.h"
#include "nanosvgrast.h"
bool svg_picture(const std::vector<uint8_t>& file, std::vector<uint8_t>& out, int& w, int& h) {
    if (file.size() < 10 || file.size() > 20000000) return false; const std::string head((const char*)file.data(), std::min<size_t>(file.size(), 4096)); if (head.find("<svg") == std::string::npos && head.find("<!DOCTYPE svg") == std::string::npos) return false;
    std::string text((const char*)file.data(), file.size()); text.push_back(0); NSVGimage* im = nsvgParse(text.data(), "px", 96); if (!im) return false; bool ok = false;
    float x0 = 0, y0 = 0, W = im->width, H = im->height;
    if (!(W > 0 && H > 0)) { float b[4] = {1e9f, 1e9f, -1e9f, -1e9f}; for (auto* s = im->shapes; s; s = s->next) { b[0] = std::min(b[0], s->bounds[0]); b[1] = std::min(b[1], s->bounds[1]); b[2] = std::max(b[2], s->bounds[2]); b[3] = std::max(b[3], s->bounds[3]); } x0 = b[0]; y0 = b[1]; W = b[2] - b[0]; H = b[3] - b[1]; }
    if (im->shapes && W > 0 && H > 0 && W < 1e7f && H < 1e7f && W / H < 200 && H / W < 200) {
        const float k = 1600 / std::max(W, H); w = std::max(1, (int)std::ceil(W * k)); h = std::max(1, (int)std::ceil(H * k));
        if (NSVGrasterizer* r = nsvgCreateRasterizer()) { out.assign((size_t)w * h * 4, 0); nsvgRasterize(r, im, -x0 * k, -y0 * k, k, out.data(), w, h, w * 4); nsvgDeleteRasterizer(r); for (size_t i = 3; i < out.size() && !ok; i += 4) ok = out[i] > 8; }
    }
    nsvgDelete(im); return ok;
}
