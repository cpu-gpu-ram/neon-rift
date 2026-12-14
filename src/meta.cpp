#include "meta.hpp"

#include "common.hpp"

#include <cstdint>
#include <ctime>
#include <fstream>

// ------------------------------------------------------------------ ships ---
const ShipInfo SHIPS[SH_COUNT] = {
    {"VECTOR", "All-rounder", "Balanced guns and handling. Weapon power widens the fan.", C_CYAN,
     4, {{22, 0}, {-14, -13}, {-7, 0}, {-14, 13}}, -1, {3, 3, 3, 3}},
    {"LANCE", "Piercing rail", "Narrow, heavy shots that pierce. Hits harder, fires slower.", C_YELLOW,
     6, {{28, 0}, {-4, -6}, {-14, -12}, {-8, 0}, {-14, 12}, {-4, 6}}, M_WARDEN, {5, 1, 3, 2}},
    {"NOVA", "Scattergun", "Two extra bullets at every power level, in a wide fan. Each hits softer.", C_PINK,
     6, {{18, 0}, {-2, -17}, {-14, -15}, {-8, 0}, {-14, 15}, {-2, 17}}, M_MULT10, {2, 5, 2, 3}},
    {"WRAITH", "Phase dancer", "Dashes twice as often and cuts through what it dashes into. One life fewer.", C_GREEN,
     6, {{24, 0}, {2, -6}, {-16, -15}, {-6, 0}, {-16, 15}, {2, 6}}, M_WAVE10, {3, 2, 4, 5}},
};

// ----------------------------------------------------------------- medals ---
const MedalInfo MEDALS[M_COUNT] = {
    {"FIRST CONTACT", "Clear wave 1."},
    {"WARMED UP", "Reach wave 5."},
    {"WARDEN DOWN", "Defeat the Warden."},
    {"CHAIN REACTION", "Reach a x10 multiplier."},
    {"DEEP RIFT", "Reach wave 10."},
    {"FULL POWER", "Reach weapon power 5."},
    {"OVERCHARGED", "Use overdrive 3 times in one run."},
    {"BOMB SQUAD", "Wipe out 30 enemy bullets with one bomb."},
    {"UNTOUCHABLE", "Clear wave 3 or later without a hit."},
    {"EXTERMINATOR", "Destroy 300 enemies in one run."},
    {"HIGH ROLLER", "Score 100,000 in one run."},
    {"NO MERCY", "Defeat a boss on ULTRA-NEON or harder."},
    {"DAILY DRIVER", "Play a Daily Rift to the end."},
    {"RIFT WALKER", "Reach wave 20."},
    {"BOSS RUSH", "Defeat all four bosses, over any runs."},
};

// ------------------------------------------------------------ daily rift ---
const MutInfo MUTS[MU_COUNT] = {
    {"GLASS CANNON", "Your shots hit twice as hard. Enemy bullets fly 25% faster.", C_ORANGE},
    {"SWARM", "Half again as many enemies, each worth 25% more.", C_PINK},
    {"RICOCHET", "Every shot bounces off the walls twice.", C_CYAN},
    {"ARSENAL", "Start at weapon power 3.", C_YELLOW},
    {"LAST LIFE", "One life and no extra lives. Score x2.", C_PINK},
    {"OVERFLOW", "Overdrive charges twice as fast.", C_GOLD},
    {"HYPERSPEED", "Everything moves 20% faster, you too. Score x1.5.", C_GREEN},
    {"MAGNETIC", "Shards fly to you from across the arena.", C_PURPLE},
    {"BOMBARDIER", "Start with 5 bombs.", C_ORANGE},
};

static uint64_t mix(uint64_t x) {  // splitmix64: a good spread from consecutive dates
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

int todayKey() {
    time_t now = time(nullptr);
    tm lt{};
    localtime_r(&now, &lt);
    return (lt.tm_year + 1900) * 10000 + (lt.tm_mon + 1) * 100 + lt.tm_mday;
}

DailyRules dailyRules(int date) {
    DailyRules r;
    r.date = date;
    uint64_t h = mix((uint64_t)date);
    r.mut[0] = (int)(h % MU_COUNT);
    int b = (int)((h >> 24) % (MU_COUNT - 1));
    r.mut[1] = b >= r.mut[0] ? b + 1 : b;
    return r;
}

unsigned dailySeed(int date) { return (unsigned)(mix((uint64_t)date * 31u + 7u) & 0xffffffffu); }

std::string dateLabel(int date) {
    static const char *M[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int m = (date / 100) % 100, d = date % 100;
    if (m < 1 || m > 12) return std::to_string(date);
    return std::string(M[m - 1]) + " " + std::to_string(d);
}

// ---------------------------------------------------------------- profile ---
// One "key value..." per line: medals BITS, bosses BITS, ship N, day YYYYMMDD SCORE WAVE.
void Profile::load() {
    medals = 0;
    bossesBeaten = 0;
    ship = SH_VECTOR;
    days.clear();
    std::ifstream f(path);
    std::string key;
    while (f >> key) {
        if (key == "medals") f >> medals;
        else if (key == "bosses") f >> bossesBeaten;
        else if (key == "ship") f >> ship;
        else if (key == "day") {
            Day d;
            if (f >> d.date >> d.score >> d.wave) days.push_back(d);
        } else {
            std::string rest;
            std::getline(f, rest);
        }
    }
    medals &= (1u << M_COUNT) - 1;
    if (!shipOpen(ship)) ship = SH_VECTOR;
}

void Profile::save() const {
    if (path.empty()) return;
    std::ofstream f(path);
    f << "medals " << medals << "\nbosses " << bossesBeaten << "\nship " << ship << "\n";
    size_t from = days.size() > 120 ? days.size() - 120 : 0;  // about four months of dailies
    for (size_t i = from; i < days.size(); i++) f << "day " << days[i].date << " " << days[i].score << " " << days[i].wave << "\n";
}

const Profile::Day *Profile::day(int date) const {
    for (auto &d : days)
        if (d.date == date) return &d;
    return nullptr;
}

bool Profile::recordDay(int date, long long score, int wave) {
    for (auto &d : days)
        if (d.date == date) {
            if (score <= d.score) return false;
            d.score = score;
            d.wave = wave;
            save();
            return true;
        }
    days.push_back({date, score, wave});
    save();
    return score > 0;  // the first run of the day is its best, but zero points is nothing to celebrate
}

static int prevDay(int date) {
    tm t{};
    t.tm_year = date / 10000 - 1900;
    t.tm_mon = (date / 100) % 100 - 1;
    t.tm_mday = date % 100 - 1;  // mktime rolls day 0 back into the previous month
    t.tm_hour = 12;
    mktime(&t);
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

int Profile::streak(int today) const {
    int d = day(today) ? today : prevDay(today), n = 0;
    while (day(d) && n < 3650) { n++; d = prevDay(d); }
    return n;
}

int Profile::medalCount() const {
    int n = 0;
    for (int m = 0; m < M_COUNT; m++) n += has(m);
    return n;
}
