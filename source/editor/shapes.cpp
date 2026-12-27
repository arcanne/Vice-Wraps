// Measures the bodywork of the cars in your own GTA VI, so that Car Stickers (Vice Wraps) can follow
// it. It only READS the game's files. It writes one small file for each car into scripts\\lib.
//
//   1. finds the game folder (levels.rpf + game_scarlett_master.exe)
//   2. gets OpenRAGE 0.9.0 from its official GitHub page and checks its SHA-256
//   3. has OpenRAGE copy the cars' models to a temporary folder, a few at a time
//   4. turns each into maps of how far out its paint is (maps.hpp), and deletes the copy
#define NOMINMAX
#include <windows.h>
#include "maps.hpp"
#include "tools.hpp"
#include "car3d.hpp"
#include "car_paths.inc"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <map>
#include <vector>

namespace fs = std::filesystem;
using std::string;
using std::wstring;

static const wchar_t* TAG = L"v0.9.0";
static const wchar_t* ZIP_NAME = L"openrage-v0.9.0-windows-x86_64.zip";
static const wchar_t* BASE = L"https://github.com/Two-Play/openrage/releases/download/";

struct Car { const char* name; uint64_t id; };  // id: the game's own number for the model
static const Car CARS[] = {
#include "cars.inc"
};

static FILE* g_log = nullptr;

static string utf8(const wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
static wstring wide(const string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
static void note(const string& s) {  // log only
    if (g_log) { fprintf(g_log, "%s\n", s.c_str()); fflush(g_log); }
}
static void say(const string& s) { note(s); }

// One argument, quoted the way Windows programs read it.
static wstring quote(const wstring& a) {
    wstring o = L"\"";
    size_t slashes = 0;
    for (wchar_t c : a) {
        if (c == L'\\') { ++slashes; continue; }
        if (c == L'"') o.append(slashes * 2 + 1, L'\\');
        else o.append(slashes, L'\\');
        slashes = 0;
        o += c;
    }
    o.append(slashes * 2, L'\\');
    return o + L"\"";
}

// Runs a program and collects everything it prints. Returns its exit code, or -1.
static int run(const fs::path& exe, const std::vector<wstring>& args, string& out) {
    wstring cmd = quote(exe.wstring());
    for (auto& a : args) cmd += L" " + quote(a);
    note("> " + utf8(cmd));
    out.clear();
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nul;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi);
    DWORD err = GetLastError();
    CloseHandle(wr);
    CloseHandle(nul);
    if (!ok) {
        CloseHandle(rd);
        note("could not start, error " + std::to_string(err));
        return -1;
    }
    char buf[4096];
    DWORD got;
    while (ReadFile(rd, buf, sizeof buf, &got, nullptr) && got) {
        out.append(buf, got);
    }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    note(out.substr(0, 1500));
    note("= " + std::to_string(code));
    return (int)code;
}

// ---- SHA-256 ----
static string sha256(const fs::path& p) {
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    auto rot = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    auto block = [&](const uint8_t* b) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = b[i*4] << 24 | b[i*4+1] << 16 | b[i*4+2] << 8 | b[i*4+3];
        for (int i = 16; i < 64; ++i)
            w[i] = w[i-16] + (rot(w[i-15],7) ^ rot(w[i-15],18) ^ w[i-15] >> 3) + w[i-7] + (rot(w[i-2],17) ^ rot(w[i-2],19) ^ w[i-2] >> 10);
        uint32_t s[8];
        memcpy(s, h, 32);
        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = s[7] + (rot(s[4],6) ^ rot(s[4],11) ^ rot(s[4],25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
            uint32_t t2 = (rot(s[0],2) ^ rot(s[0],13) ^ rot(s[0],22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s[7]=s[6]; s[6]=s[5]; s[5]=s[4]; s[4]=s[3]+t1; s[3]=s[2]; s[2]=s[1]; s[1]=s[0]; s[0]=t1+t2;
        }
        for (int i = 0; i < 8; ++i) h[i] += s[i];
    };
    std::vector<char> buf(1 << 20);
    uint64_t total = 0;
    std::vector<uint8_t> rest;
    while (f) {
        f.read(buf.data(), (std::streamsize)buf.size());
        size_t n = (size_t)f.gcount();
        total += n;
        size_t i = 0;
        for (; i + 64 <= n; i += 64) block((const uint8_t*)buf.data() + i);
        if (i < n) rest.assign(buf.data() + i, buf.data() + n);  // only the last read is not a whole number of blocks
    }
    rest.push_back(0x80);
    while (rest.size() % 64 != 56) rest.push_back(0);
    for (int i = 7; i >= 0; --i) rest.push_back((uint8_t)(total * 8 >> (i * 8)));
    for (size_t i = 0; i < rest.size(); i += 64) block(rest.data() + i);
    char hex[65];
    for (int i = 0; i < 8; ++i) snprintf(hex + i * 8, 9, "%08x", h[i]);
    return hex;
}

static void spit(const fs::path& p, const string& s) {
    std::ofstream f(p, std::ios::binary);
    f.write(s.data(), (std::streamsize)s.size());
}

// ---- the game folder ----
static bool is_game(const fs::path& p) {
    std::error_code ec;
    return fs::is_regular_file(p / L"levels.rpf", ec) && fs::is_regular_file(p / L"game_scarlett_master.exe", ec);
}
static bool look_below(const fs::path& p, int depth, fs::path& found) {
    if (is_game(p)) { found = p; return true; }
    if (depth == 0) return false;
    std::error_code ec;
    for (fs::directory_iterator it(p, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (it->is_directory(e2) && !it->is_symlink(e2) && look_below(it->path(), depth - 1, found)) return true;
    }
    return false;
}
static fs::path find_game(const fs::path& here) {
    fs::path found;
    if (look_below(here, 3, found)) return found;
    for (fs::path p = here.parent_path(); !p.empty(); p = p.parent_path()) {
        if (is_game(p)) return p;
        if (p == p.parent_path()) break;
    }
    return {};
}

static string lower(string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}

// Is this car's file there, whole and of the newest kind? Older ones don't know where the body ends.
static bool is_fresh(const fs::path& lib, uint64_t number, bool bed) {
    char id[24];
    snprintf(id, sizeof id, "0x%016llX", (unsigned long long)number);
    const fs::path p = lib / wide(string("car_shape_") + id + ".luau");
    std::error_code e;
    const auto size = fs::file_size(p, e);
    if (e || size < 200 || size > 250000) return false;  // VISE doesn't load larger ones
    std::ifstream f(p, std::ios::binary);
    string text((size_t)size, 0);
    f.read(text.data(), (std::streamsize)size);
    return f && text.find("edge = true") != string::npos && (!bed || text.find("with its bed") != string::npos);
}
static fs::path slim_file(const string& name);
static bool scanned(const string& name) { std::error_code e; return fs::file_size(car_file(name), e) > 1000 && !e && fs::file_size(slim_file(name), e) > 80 && !e; }  // the whole car in 3D is kept
void count_shapes(const fs::path& root, int& ready, int& all) {
    ready = all = 0;
    for (const Car& c : CARS) { ++all; ready += is_fresh(root / L"scripts" / L"lib", c.id, false) && scanned(c.name); }
}

// Where this program keeps things of its own, outside of the game's folder.
fs::path own_folder() {
    wchar_t t[MAX_PATH + 1]; const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", t, MAX_PATH);
    return (n && n < MAX_PATH ? fs::path(t) : fs::temp_directory_path()) / L"Vice Wraps";
}
static fs::path slim_file(const string& name) { return own_folder() / L"Cars" / L"Scans" / (wide(name) + L".vws"); }
static bool keep(const fs::path& to, const std::vector<uint8_t>& b) { std::error_code e; fs::create_directories(to.parent_path(), e); const fs::path half = to.wstring() + L".tmp"; { std::ofstream f(half, std::ios::binary); f.write((const char*)b.data(), (std::streamsize)b.size()); } if (fs::file_size(half, e) != b.size() || e) { fs::remove(half, e); return false; } fs::rename(half, to, e); return !e; }
static void keep_car(const car3d::Mesh& m) { std::error_code e; if (const auto s = fs::space(own_folder(), e); !e && s.available < (1ull << 30)) throw std::runtime_error("less than 1 GB is free on this drive"); if (!keep(car_file(m.name), car3d::pack(m)) || !keep(slim_file(m.name), car3d::slim(m))) throw std::runtime_error("couldn't keep its 3D shape"); }
// The slim copies of all cars in a few files that are small enough to send.
static void pack_scans(const fs::path& here, const fs::path& tmp, const fs::path& tar, Report& r) {
    std::error_code e; std::vector<fs::path> v; for (const Car& c : CARS) if (fs::file_size(slim_file(c.name), e) > 80 && !e) v.push_back(slim_file(c.name)); if (v.empty()) return; r.progress(1, "Packing the scans"); string out;
    for (int n = 1; n < 20; ++n) fs::remove(here / (L"Car Scans " + std::to_wstring(n) + L".zip"), e);
    size_t at = 0; for (int n = 1; at < v.size() && n < 20; ++n) { const wstring name = L"Car Scans " + std::to_wstring(n); const fs::path dir = tmp / name; fs::create_directories(dir, e); uintmax_t size = 0; for (; at < v.size() && (size == 0 || size + fs::file_size(v[at], e) < 30u << 20); ++at) { size += fs::file_size(v[at], e); fs::copy_file(v[at], dir / v[at].filename(), fs::copy_options::overwrite_existing, e); }
        const fs::path zip = tmp / (name + L".zip"); if (run(tar, {L"-a", L"-c", L"-f", zip.wstring(), L"-C", tmp.wstring(), name}, out) != 0) { note("couldn't pack " + utf8(name)); continue; } fs::copy_file(zip, here / (name + L".zip"), fs::copy_options::overwrite_existing, e); if (!e) { ++r.scans; note("packed " + utf8(name)); } fs::remove_all(dir, e); fs::remove(zip, e); }
}
// Finds OpenRAGE, or gets it. 0 when it is there.
static int get_rage(const fs::path& here, const fs::path& tmp, fs::path& rage, Report& r) {
    std::error_code ec; string out; wchar_t sysdir[MAX_PATH]; GetSystemDirectoryW(sysdir, MAX_PATH);
    const fs::path curl = fs::path(sysdir) / L"curl.exe", tar = fs::path(sysdir) / L"tar.exe"; (void)curl; (void)tar; (void)here; (void)tmp; (void)r;
    if (const fs::path own = own_folder() / (wstring(L"OpenRAGE ") + TAG) / L"openrage.exe"; fs::is_regular_file(own, ec)) { rage = own; return 0; }
    r.progress(-1, "Getting OpenRAGE, which reads the game's files");
    fs::path zip = here / ZIP_NAME;
    if (!fs::is_regular_file(zip, ec)) {
        zip = tmp / ZIP_NAME;
        wstring base = wstring(BASE) + TAG + L"/";
        int a = run(curl, {L"-fsSL", L"--retry", L"2", L"-o", zip.wstring(), base + ZIP_NAME}, out);
        if (a != 0 || !fs::is_regular_file(zip, ec)) {
            r.problem = "Downloading OpenRAGE didn't work. Check your internet connection and try again, or get " + utf8(ZIP_NAME) + " from github.com/Two-Play/openrage yourself and put it next to Vice Wraps.exe.";
            return 1;
        }
    }
    string sum = sha256(zip);
    note("sha256 " + sum);
    fs::path sums = tmp / L"SHA256SUMS.txt";
    if (run(curl, {L"-fsSL", L"--retry", L"2", L"-o", sums.wstring(), wstring(BASE) + TAG + L"/SHA256SUMS.txt"}, out) != 0) {
        r.problem = "I couldn't check the OpenRAGE download. Check your internet connection and try again.";
        return 1;
    }
    {
        // the line that names our zip must hold our hash
        std::ifstream f(sums);
        string line, zn = utf8(ZIP_NAME);
        bool good = false;
        while (std::getline(f, line))
            if (line.find(zn) != string::npos && lower(line).find(sum) != string::npos) good = true;
        if (!good) {
            r.problem = "The OpenRAGE download doesn't match its official checksum, so I didn't open it. Try again.";
            return 1;
        }
    }
    if (run(tar, {L"-xf", zip.wstring(), L"-C", tmp.wstring()}, out) != 0) { r.problem = "I couldn't unpack OpenRAGE."; return 1; }
    for (fs::recursive_directory_iterator it(tmp, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename() == L"openrage.exe") { rage = it->path(); break; }
    if (rage.empty()) { r.problem = "openrage.exe isn't in its zip."; return 1; }
    say("     Got it, and the checksum matches.");
    // kept, so that it is only downloaded once
    const fs::path to = own_folder() / (wstring(L"OpenRAGE ") + TAG); fs::create_directories(own_folder(), ec);
    fs::copy(rage.parent_path(), to, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    if (!ec && fs::is_regular_file(to / L"openrage.exe", ec)) rage = to / L"openrage.exe";

    return 0;
}

// The name of each car model and its place in the game.
static std::map<string, string> models(const fs::path& rage, const wstring& g) {
    string out; run(rage, {L"--game", g, L"find", L"_hi.#ft"}, out);
    std::map<string, string> where;  // the name of a model -> its path in the game
    for (size_t at = 0; at < out.size();) {
        size_t end = out.find('\n', at);
        if (end == string::npos) end = out.size();
        string line = out.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && strchr("\r \t", line.back())) line.pop_back();
        while (!line.empty() && strchr(" \t", line.front())) line.erase(line.begin());
        const string l = lower(line);
        if (l.find("/vehicles/") == string::npos || l.find(".rpf/") == string::npos || l.size() < 8 || l.compare(l.size() - 7, 7, "_hi.#ft") != 0) continue;
        const size_t slash = l.rfind('/');
        where.emplace(l.substr(slash + 1, l.size() - 7 - slash - 1), line);
    }
    return where;
}

static int work(const fs::path& here, const fs::path& tmp, const fs::path& lib, bool everything, Report& r) {
    const auto stopped = [&] { return r.stop && *r.stop; };
    std::error_code ec;
    wchar_t sysdir[MAX_PATH];
    GetSystemDirectoryW(sysdir, MAX_PATH);
    fs::path tar = fs::path(sysdir) / L"tar.exe";
    string out;

    r.progress(-1, "Finding your game");
    fs::path game = find_game(here);
    if (game.empty()) { r.problem = "I couldn't find the game from here. Put Vice Wraps.exe in your Grand Theft Auto VI folder."; return 1; }
    say("     " + utf8(game.wstring()));

    fs::path rage;
    if (const int e = get_rage(here, tmp, rage, r)) return e;
    if (stopped()) return 4;
    r.progress(-1, "Looking for the cars");
    wstring g = game.wstring();
    while (g.size() > 3 && (g.back() == L'\\' || g.back() == L'/')) g.pop_back();
    std::map<string, string> where = models(rage, g);
    struct Job { const Car* car; std::vector<string> names; };  // its body, and the bed of a pickup
    std::vector<Job> jobs;
    for (const Car& c : CARS) {
        if (!where.count(c.name)) { note(string("not in the game: ") + c.name); continue; }
        Job j{&c, {c.name}};
        for (const char* bed : {"_pickup", "_flatbed"}) if (where.count(string(c.name) + bed)) { j.names.push_back(string(c.name) + bed); break; }
        jobs.push_back(j);
    }
    say("     Found " + std::to_string(jobs.size()) + " cars.");
    if (jobs.empty()) { r.problem = "I couldn't find any cars in the game's files."; return 2; }
    say("");
    if (!everything) {
        // leave out the ones that are there already and small enough for VISE to load
        std::vector<Job> rest;
        for (auto& j : jobs) {
            const bool fresh = is_fresh(lib, j.car->id, j.names.size() > 1) && scanned(j.car->name);
            if (!fresh) rest.push_back(j);
        }
        say("     " + std::to_string(jobs.size() - rest.size()) + " are done already, " + std::to_string(rest.size()) + " to go.");
        jobs = rest;
        if (jobs.empty()) return 0;
    }
    const DWORD begun = GetTickCount();
    fs::path fix = tmp / L"Cars_To_Fix";
    fs::create_directories(fix, ec);
    std::vector<string> failed, thin_ones, no_bed;
    int made = 0;
    const size_t BATCH = 6;
    r.all = (int)jobs.size();
    for (size_t first = 0; first < jobs.size(); first += BATCH) {
        if (stopped()) return 4;
        const size_t last = std::min(jobs.size(), first + BATCH);
        fs::path some = tmp / L"some";
        fs::remove_all(some, ec);
        fs::create_directories(some, ec);
        auto fetch = [&](const std::vector<string>& names) {
            std::vector<wstring> args{L"--game", g, L"extract"};
            for (auto& n : names) args.push_back(wide(where[n]));
            args.push_back(L"-o");
            args.push_back(some.wstring());
            string said;
            run(rage, args, said);
        };
        auto file_of = [&](const string& n) -> fs::path {
            std::error_code e1, e2;
            for (fs::recursive_directory_iterator it(some, e1), stop; !e1 && it != stop; it.increment(e1))
                if (it->is_regular_file(e2) && lower(utf8(it->path().stem().wstring())) == n + "_hi" && it->file_size(e2) > 0) return it->path();
            return {};
        };
        std::vector<string> names;
        for (size_t i = first; i < last; ++i) for (auto& n : jobs[i].names) names.push_back(n);
        fetch(names);
        for (size_t i = first; i < last; ++i) {
            const Job& j = jobs[i];
            try {
                CarModel car;
                bool beds = false;
                for (size_t k = 0; k < j.names.size(); ++k) {
                    fs::path p = file_of(j.names[k]);
                    if (p.empty()) { fetch({j.names[k]}); p = file_of(j.names[k]); }
                    if (p.empty()) { if (k) { note("no bed: " + j.names[k]); continue; } throw std::runtime_error("couldn't copy its model"); }
                    std::ifstream f(p, std::ios::binary);
                    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
                    CarModel m;
                    try {
                        Reader r(bytes);
                        m = r.read();
                        if (r.after_meshes >= 16) note(j.names[k] + ": " + std::to_string(r.after_meshes) + " bytes after its meshes");
                    } catch (const std::exception& e) {
                        std::error_code e3;
                        fs::copy_file(p, fix / wide(j.names[k] + "_hi.ft"), fs::copy_options::overwrite_existing, e3);
                        if (k == 0) throw;
                        note("its bed was left out, " + j.names[k] + ": " + e.what());
                        no_bed.push_back(j.car->name);
                        continue;
                    }
                    V3 at;
                    if (k == 0) car = std::move(m);
                    else if (bed_place(car, at)) { const auto kinds = car.shaders.size(); for (auto& q : m.tris) q.shader += (int)kinds; car.shaders.insert(car.shaders.end(), m.shaders.begin(), m.shaders.end()); add_part(car, m, at); beds = true; }
                    else note("nowhere to put the bed: " + j.names[k]);
                }
                keep_car(car3d::from_model(car, j.car->name));
                const Maps maps = make_maps(car);
                // the middle of the side should be bodywork nearly everywhere
                int all = 0, there = 0;
                for (int b = maps.side.nv * 35 / 100; b < maps.side.nv * 60 / 100; ++b) for (int a = maps.side.nu * 40 / 100; a < maps.side.nu * 60 / 100; ++a) { ++all; there += !std::isnan(maps.side(a, b)); }
                const int part = all ? there * 100 / all : 0;
                char id[24];
                snprintf(id, sizeof id, "0x%016llX", (unsigned long long)j.car->id);
                const string text = write_shape(maps, string(j.car->name) + (beds ? " with its bed" : ""));
                const fs::path to = lib / wide(string("car_shape_") + id + ".luau"), half = lib / wide(string("car_shape_") + id + ".tmp");
                spit(half, text);
                std::error_code e2;
                if (fs::file_size(half, e2) != text.size() || e2) { fs::remove(half, e2); throw std::runtime_error("couldn't write its file"); }
                fs::rename(half, to, e2);
                if (e2) { fs::remove(half, e2); throw std::runtime_error("couldn't replace its file"); }
                ++made;
                note(string("made ") + j.car->name + " " + id + ", " + std::to_string(car.tris.size()) + " faces, " + std::to_string(text.size()) + " bytes, side " + std::to_string(part) + "%");
                if (part < 80) thin_ones.push_back(j.car->name);
            } catch (const std::exception& e) {
                note(string("FAILED ") + j.car->name + ": " + e.what());
                failed.push_back(j.car->name);
            }
        }
        const double gone = (GetTickCount() - begun) / 1000., left = gone / last * (jobs.size() - last);
        r.made = made;
        const int minutes = (int)(left / 60 + 0.99);
        r.progress((double)last / jobs.size(), "Scanning cars: " + std::to_string(last) + " of " + std::to_string(jobs.size()) + (minutes > 0 ? ", about " + std::to_string(minutes) + " min left" : ""));
    }
    auto list = [&](const char* what, const std::vector<string>& v) { if (v.empty()) return; string s = what; for (auto& n : v) s += " " + n; say(s); };
    say("");
    say("     Made " + std::to_string(made) + " of " + std::to_string(jobs.size()) + " car shapes.");
    pack_scans(here, tmp, tar, r);
    list("     Didn't work (these keep the rough fit):", failed);
    list("     Made without their bed:", no_bed);
    list("     Worth a look (open or unusual sides):", thin_ones);
    if (!fs::is_empty(fix, ec)) {
        // models that couldn't be read, to send along with the log
        const fs::path zip = tmp / L"Cars_To_Fix.zip", to = here / L"Cars_To_Fix.zip";
        for (int tries = 0; tries < 20; ++tries) {
            fs::remove(zip, ec);
            if (run(tar, {L"-a", L"-c", L"-f", zip.wstring(), L"-C", tmp.wstring(), L"Cars_To_Fix"}, out) != 0) break;
            std::error_code e2;
            if (fs::file_size(zip, e2) <= 28u * 1024 * 1024 || e2) { fs::copy_file(zip, to, fs::copy_options::overwrite_existing, e2); if (!e2) say("     Their models are in Cars_To_Fix.zip."); break; }
            fs::path biggest; uintmax_t most = 0;
            for (auto& f : fs::directory_iterator(fix, e2)) if (f.file_size() > most) { most = f.file_size(); biggest = f.path(); }
            fs::remove(biggest, e2);
        }
    }
    return made == 0 ? 2 : failed.empty() ? 0 : 3;
}

bool make_shapes(const fs::path& root, bool everything, Report& r) {
    std::error_code ec;
    const fs::path lib = root / L"scripts" / L"lib";
    wchar_t t[MAX_PATH + 1];
    GetTempPathW(MAX_PATH, t);
    const fs::path tmp = fs::path(t) / (L"vice-wraps-" + std::to_wstring(GetCurrentProcessId()));
    fs::create_directories(tmp, ec);
    if (ec) { r.problem = "I couldn't make a working folder."; return false; }
    g_log = _wfopen((root / L"Car Shapes log.txt").c_str(), L"wb");
    int code = 2;
    try { code = work(root, tmp, lib, everything, r); } catch (const std::exception& e) { note(string("it stopped: ") + e.what()); }
    if (g_log) { fclose(g_log); g_log = nullptr; }
    fs::remove_all(tmp, ec);
    if (code != 0 && code != 3 && code != 4 && r.problem.empty()) r.problem = "It didn't finish. \"Car Shapes log.txt\" says why.";
    return code == 0 || code == 3;
}

// ---- one car in 3D ----
std::vector<std::string> car_names() { std::vector<string> v; for (const Car& c : CARS) v.push_back(c.name); return v; }
uint64_t car_number(const std::string& name) { for (const Car& c : CARS) if (name == c.name) return c.id; return 0; }
fs::path car_file(const std::string& name) { return own_folder() / L"Cars" / (wide(name) + L".vwc"); }
static string last_problem_of(const fs::path& root) { return utf8((root / L"Car Shapes log.txt").wstring()); }
bool fetch_car(const fs::path& root, const std::string& name, car3d::Mesh& o, Report& r) {
    std::error_code ec; wchar_t t[MAX_PATH + 1]; GetTempPathW(MAX_PATH, t); (void)last_problem_of;
    const fs::path tmp = fs::path(t) / (L"vice-wraps-car-" + std::to_wstring(GetCurrentProcessId())); fs::create_directories(tmp, ec);
    const auto job = [&]() -> bool {
        r.progress(-1, "Finding your game"); fs::path game = find_game(root); if (game.empty()) { r.problem = "I couldn't find the game from here. Put Vice Wraps.exe in your Grand Theft Auto VI folder."; return false; }
        fs::path rage; if (get_rage(root, tmp, rage, r)) return false;
        wstring g = game.wstring(); while (g.size() > 3 && (g.back() == L'\\' || g.back() == L'/')) g.pop_back();
        // the list of all models is kept too; it is made again when it no longer fits
        const fs::path list = own_folder() / L"Cars" / L"models.txt"; fs::create_directories(list.parent_path(), ec); std::map<string, string> where; bool old = true;
        { std::ifstream f(list, std::ios::binary); string l; if (std::getline(f, l) && l == utf8(g)) while (std::getline(f, l)) if (const size_t c = l.find('|'); c != string::npos) where[l.substr(0, c)] = l.substr(c + 1); }
        if (where.empty()) for (auto& c : CAR_PATHS) where[c.name] = string(CAR_FOLDERS[c.folder]) + "/" + c.file;  // known, so nothing has to be searched
        for (int round = 0; round < 2; ++round) {
            if (where.empty() || round) { if (!old) break; old = false; r.progress(-1, "Looking for the car in your game"); where = models(rage, g); std::ofstream f(list, std::ios::binary); f << utf8(g) << "\n"; for (auto& [a, b] : where) f << a << "|" << b << "\n"; }
            if (!where.count(name)) continue;
            r.progress(-1, "Getting the car out of your game"); std::vector<string> names{name}; for (const char* bed : {"_pickup", "_flatbed"}) if (where.count(name + bed)) { names.push_back(name + bed); break; }
            const fs::path some = tmp / L"some"; fs::remove_all(some, ec); fs::create_directories(some, ec);
            std::vector<wstring> args{L"--game", g, L"extract"}; for (auto& n : names) args.push_back(wide(where[n])); args.push_back(L"-o"); args.push_back(some.wstring()); string said; run(rage, args, said);
            CarModel car; bool have = false; std::error_code e1, e2;
            for (size_t k = 0; k < names.size(); ++k) for (fs::recursive_directory_iterator it(some, e1), stop; !e1 && it != stop; it.increment(e1)) if (it->is_regular_file(e2) && lower(utf8(it->path().stem().wstring())) == names[k] + "_hi" && it->file_size(e2) > 0) {
                std::ifstream f(it->path(), std::ios::binary); const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
                try { CarModel m = Reader(bytes).read(); V3 at; if (!k) { car = std::move(m); have = true; } else if (have && bed_place(car, at)) { const auto kinds = car.shaders.size(); for (auto& q : m.tris) q.shader += (int)kinds; car.shaders.insert(car.shaders.end(), m.shaders.begin(), m.shaders.end()); add_part(car, m, at); } }
                catch (const std::exception& e) { if (!k) { r.problem = string("I couldn't read that car: ") + e.what(); return false; } }
                break;
            }
            if (!have) continue;
            o = car3d::from_model(car, name); size_t painted = 0; for (uint8_t k : o.kind) painted += k == car3d::PAINT;
            const auto b = car3d::pack(o); const fs::path to = car_file(name), half = to.wstring() + L".tmp"; { std::ofstream f(half, std::ios::binary); f.write((const char*)b.data(), (std::streamsize)b.size()); }
            if (fs::file_size(half, ec) == b.size()) fs::rename(half, to, ec);
            (void)painted; return true;
        }
        r.problem = "I couldn't find that car in the game's files."; return false;
    };
    bool ok = false; try { ok = job(); } catch (const std::exception& e) { r.problem = e.what(); }
    fs::remove_all(tmp, ec); return ok;
}
bool load_car(const std::string& name, car3d::Mesh& o) {
    std::ifstream f(car_file(name), std::ios::binary); if (!f) return false; const std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {}); return car3d::unpack(b, o);
}
