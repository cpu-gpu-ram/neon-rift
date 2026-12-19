#include "settings.hpp"
#include "common.hpp"

#include <algorithm>
#include <ctime>
#include <fstream>
#include <sstream>

#include "audio.hpp"

// ------------------------------------------------------------------ settings
void Settings::load() {
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        if (k == "pilot") { pilot = line.substr(eq + 1); continue; }
        int v = atoi(line.c_str() + eq + 1);
        auto in = [&](int lo, int hi) { return std::max(lo, std::min(hi, v)); };
        if (k == "master") master = in(0, 10);
        else if (k == "music") music = in(0, 10);
        else if (k == "sfx") sfx = in(0, 10);
        else if (k == "shake") shake = in(0, 4);
        else if (k == "bloom") bloom = in(0, 2);
        else if (k == "flashes") flashes = v != 0;
        else if (k == "palette") palette = in(0, PAL_COUNT - 1);
        else if (k == "fps") showFps = v != 0;
        else if (k == "fullscreen") fullscreen = v != 0;
        else if (k == "touch_size") touchSize = in(0, 2);
        else if (k == "left_handed") leftHanded = v != 0;
        else if (k == "difficulty") difficulty = in(0, 15);  // plugin tiers can follow the five built-in ones
        else if (k == "online") online = v != 0;
    }
}

void Settings::save() const {
    if (path.empty()) return;
    std::ofstream f(path);
    f << "master=" << master << "\nmusic=" << music << "\nsfx=" << sfx << "\nshake=" << shake << "\nbloom=" << bloom
      << "\nflashes=" << flashes << "\npalette=" << palette << "\nfps=" << showFps << "\nfullscreen=" << fullscreen << "\ntouch_size=" << touchSize
      << "\nleft_handed=" << leftHanded << "\ndifficulty=" << difficulty << "\nonline=" << online << "\npilot=" << pilot << "\n";
}

void Settings::reset() {
    std::string p = path, name = pilot;
    *this = Settings();
    path = p;
    pilot = name;  // a reset keeps the pilot name
}

void Settings::applyAudio(bool muted) const {
    if (!gAudio) return;
    SetMasterVolume(muted ? 0.f : master / 10.f);
    gMusicVol = music / 10.f * 0.8f;
    gSfxVol = sfx / 10.f;
}

// ------------------------------------------------------------------- history
// One run per line: when score wave kills seconds maxMult accuracy bosses quit
void History::load() {
    runs.clear();
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        RunRecord r;
        int q = 0;
        if (ss >> r.when >> r.score >> r.wave >> r.kills >> r.seconds >> r.maxMult >> r.accuracy >> r.bosses >> q) {
            r.quit = q != 0;
            int d;
            if (ss >> d) r.diff = std::max(0, std::min(4, d));
            if (ss >> d) r.mode = d == 1 ? 1 : 0;
            if (ss >> d) r.ship = std::max(0, std::min(3, d));
            runs.push_back(r);
        }
    }
}

void History::add(const RunRecord &r) {
    runs.push_back(r);
    const size_t keep = 500;
    if (path.empty()) return;
    if (runs.size() > keep) {  // trim and rewrite; otherwise just append
        runs.erase(runs.begin(), runs.begin() + (runs.size() - keep));
        std::ofstream f(path);
        for (auto &x : runs)
            f << x.when << " " << x.score << " " << x.wave << " " << x.kills << " " << x.seconds << " " << x.maxMult << " "
              << x.accuracy << " " << x.bosses << " " << x.quit << " " << x.diff << " " << x.mode << " " << x.ship << "\n";
        return;
    }
    std::ofstream f(path, std::ios::app);
    f << r.when << " " << r.score << " " << r.wave << " " << r.kills << " " << r.seconds << " " << r.maxMult << " " << r.accuracy
      << " " << r.bosses << " " << r.quit << " " << r.diff << " " << r.mode << " " << r.ship << "\n";
}

// ----------------------------------------------------------------- benchmark
// One result per line: when avgFps lowFps avgMs worstMs width height bloom capped
void BenchLog::load() {
    runs.clear();
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        BenchRecord r;
        int c = 0;
        if (ss >> r.when >> r.avgFps >> r.lowFps >> r.avgMs >> r.worstMs >> r.width >> r.height >> r.bloom >> c) {
            r.capped = c != 0;
            runs.push_back(r);
        }
    }
}

void BenchLog::add(const BenchRecord &r) {
    runs.push_back(r);
    if (path.empty()) return;
    std::ofstream f(path, std::ios::app);
    f << r.when << " " << r.avgFps << " " << r.lowFps << " " << r.avgMs << " " << r.worstMs << " " << r.width << " " << r.height
      << " " << r.bloom << " " << r.capped << "\n";
}

// --------------------------------------------------------------------- misc
std::string shortDate(long long when) {
    time_t t = (time_t)when;
    struct tm lt {};
    localTimeOf(&t, &lt);
    char buf[32];
    strftime(buf, sizeof buf, "%b %d %H:%M", &lt);
    return buf;
}

std::string clockTime(int s) {
    char buf[32];
    if (s >= 3600) snprintf(buf, sizeof buf, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
    else snprintf(buf, sizeof buf, "%d:%02d", s / 60, s % 60);
    return buf;
}
