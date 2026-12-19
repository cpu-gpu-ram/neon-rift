// Player settings, run history and benchmark results. All are small text files in dataDir().
#pragma once
#include <string>
#include <vector>

struct Settings {
    int master = 10, music = 6, sfx = 8;  // volumes, 0..10
    int shake = 4;                        // screen shake, 0..4 (0%..100%)
    int bloom = 2;                        // 0 off, 1 low, 2 high
    bool flashes = true;                  // screen flashes and colour split on big hits, boss death strobe
    int palette = 0;                      // Palette in common.hpp: normal, red-green, blue-yellow
    bool showFps = false;
    bool fullscreen = true;               // desktop only
    int touchSize = 1;                    // 0 small, 1 medium, 2 large
    bool leftHanded = false;              // touch: move stick on the right, aim on the left
    int difficulty = 1;                   // 0..4, see DIFFS in game.hpp
    bool online = true;                   // send finished runs to the world board and show it (1.5.0)
    std::string pilot;                    // name on the world board; a random one is made on first start

    std::string path;
    void load();
    void save() const;
    void reset();
    void applyAudio(bool muted) const;  // pushes the volumes to the audio system
    float shakeMul() const { return shake / 4.f; }
    float touchScale() const { return touchSize == 0 ? 0.85f : touchSize == 2 ? 1.15f : 1.f; }
};

struct RunRecord {
    long long when = 0;  // unix time the run ended
    long long score = 0;
    int wave = 0, kills = 0, seconds = 0, maxMult = 1, accuracy = 0, bosses = 0;
    bool quit = false;  // left from the pause menu rather than losing every life
    int diff = 1;       // difficulty tier (older history files have no column: normal)
    int mode = 0;       // 0 a normal run, 1 a Daily Rift (added in 1.3.0)
    int ship = 0;       // ShipId (added in 1.3.0)
};

struct History {
    std::string path;
    std::vector<RunRecord> runs;  // oldest first
    void load();
    void add(const RunRecord &r);
};

struct BenchRecord {
    long long when = 0;
    float avgFps = 0, lowFps = 0, avgMs = 0, worstMs = 0;
    int width = 0, height = 0, bloom = 2;
    bool capped = false;  // frame rate was held to the display's refresh rate (Android)
};

struct BenchLog {
    std::string path;
    std::vector<BenchRecord> runs;  // oldest first
    void load();
    void add(const BenchRecord &r);
};

// "Dec 13 18:45" in local time.
std::string shortDate(long long when);
// "4:07" or "1:02:33".
std::string clockTime(int seconds);
