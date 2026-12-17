// What carries over between runs: the ships in the hangar, medals, and the Daily Rift.
#pragma once
#include "raylib.h"
#include <string>
#include <vector>

// ------------------------------------------------------------------ ships ---
enum ShipId { SH_VECTOR, SH_LANCE, SH_NOVA, SH_WRAITH, SH_COUNT };
struct ShipInfo {
    const char *name, *role, *desc;
    Color col;
    int n;              // outline points
    Vector2 shape[6];   // nose along +x, like SHIP in gfx.hpp
    int unlockMedal;    // -1: open from the start
    int bars[4];        // hangar bars, 1..5: power, spread, speed, dash
    // Plugin ships (plugins.cpp) fly like one of the four built-in ships, then scale it.
    int base = -1;      // which built-in ship's guns and dash it uses; -1: itself (built-in ships)
    float fireMul = 1, dmgMul = 1, speedMul = 1, dashMul = 1;  // fire delay, bullet damage, speed, dash cooldown
    int lifeAdd = 0;    // lives added to (or taken from) the difficulty's lives
};
// The built-in ships first (SH_COUNT of them), then plugin ships.
extern std::vector<ShipInfo> SHIPS;
inline int numShips() { return (int)SHIPS.size(); }
inline int shipKind(int s) { return s >= 0 && s < numShips() && SHIPS[s].base >= 0 ? SHIPS[s].base : s; }

// ----------------------------------------------------------------- medals ---
enum MedalId {
    M_FIRST_WAVE, M_WAVE5, M_WARDEN, M_MULT10, M_WAVE10, M_POWER5, M_OVER3, M_BOMB30,
    M_CLEAN, M_KILLS300, M_SCORE100K, M_HARD_BOSS, M_DAILY, M_WAVE20, M_ALL_BOSSES, M_COUNT
};
struct MedalInfo { const char *name, *desc; };
extern const MedalInfo MEDALS[M_COUNT];

// ------------------------------------------------------------ daily rift ---
// Every date has two rules ("mutators"), the same for everyone. The run uses the normal difficulty.
enum MutId { MU_GLASS, MU_SWARM, MU_RICOCHET, MU_ARSENAL, MU_FRAGILE, MU_OVERFLOW, MU_HYPER, MU_MAGNET, MU_BOMBS, MU_COUNT };
struct MutInfo { const char *name, *desc; Color col; };
extern const MutInfo MUTS[MU_COUNT];

struct DailyRules {
    int date = 0;  // yyyymmdd
    int mut[2] = {0, 1};
    bool has(int m) const { return mut[0] == m || mut[1] == m; }
};
int todayKey();                   // the local date as yyyymmdd
DailyRules dailyRules(int date);
unsigned dailySeed(int date);     // seeds the run, so the first waves match for everyone that day
std::string dateLabel(int date);  // "Dec 14"

// ---------------------------------------------------------------- profile ---
struct Profile {
    std::string path;
    unsigned medals = 0;        // one bit per MedalId
    unsigned bossesBeaten = 0;  // one bit per BossKind ever defeated
    int ship = SH_VECTOR;
    struct Day { int date = 0; long long score = 0; int wave = 0; };
    std::vector<Day> days;      // Daily Rift bests, oldest first
    void load();
    void save() const;
    bool has(int m) const { return (medals >> m) & 1u; }
    bool shipOpen(int s) const { return s >= 0 && s < numShips() && (SHIPS[s].unlockMedal < 0 || has(SHIPS[s].unlockMedal)); }
    const Day *day(int date) const;
    bool recordDay(int date, long long score, int wave);  // true when it beats that day's best
    int medalCount() const;
    int streak(int today) const;  // days in a row with a Daily Rift, up to today or yesterday
};
