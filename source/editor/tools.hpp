// The two things Vice Wraps does with the game's folder. Both run on a thread of their own and never open a window.
#pragma once
#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
struct Report {
    std::function<void(double part, const std::string& what)> progress = [](double, const std::string&) {};  // part: 0 to 1, below 0 when unknown
    std::atomic<bool>* stop = nullptr;
    std::string problem;            // what went wrong, for the person
    int made = 0, all = 0, scans = 0;
};
// The pictures in "My Stickers" as files for the game. Never while the game runs: it remembers how large they were.
bool make_stickers(const std::filesystem::path& root, Report& r);
std::vector<std::filesystem::path> old_tiles(const std::filesystem::path& root);  // files of the old stick-on decals
bool stickers_are_old(const std::filesystem::path& root);
// Decals on windows: curved sheets of 9 x 9 corners with a picture of 256 x 256 each. They become models name_0, name_1 and so on.
struct FilmIn { const float* corners; const float* facing; const float* places; const uint8_t* px; bool empty = false; };  // 3, 3 and 2 numbers for each corner
std::string make_film(const std::filesystem::path& root, const std::string& name, const std::vector<FilmIn>& films, int only = -1);  // only: one of the ways to draw it, 1 is the one like a hard part  // what went wrong, or nothing
void drop_films(const std::filesystem::path& root, const std::vector<std::string>& keep, bool playing = false, uint64_t since = 0);  // all but those with these names. playing: and but what was there when the game started, at since
std::filesystem::path decal_folder(const std::filesystem::path& root);  // were pictures added, changed or removed since?
// Measures the cars' bodywork. everything: also the ones that are done.
bool make_shapes(const std::filesystem::path& root, bool everything, Report& r);
void count_shapes(const std::filesystem::path& root, int& ready, int& all);
// ---- wraps: whole cars in 3D ----
namespace car3d { struct Mesh; struct Car; struct Decal; }
std::filesystem::path own_folder();                                     // in the person's own Windows folder, not the game's
std::vector<std::string> car_names(); uint64_t car_number(const std::string& name);
std::filesystem::path car_file(const std::string& name);                 // where a car is kept once it was read
bool fetch_car(const std::filesystem::path& root, const std::string& name, car3d::Mesh& o, Report& r);  // out of the game; takes a few seconds
bool load_car(const std::string& name, car3d::Mesh& o);
