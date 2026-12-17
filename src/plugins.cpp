// Plugin loader. See plugins.hpp and docs/MODDING.md.
#include "plugins.hpp"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "game.hpp"
#include "meta.hpp"

static std::vector<PluginInfo> gPlugins;
static std::vector<std::string> gDirs;
static std::string gOffFile;
static std::deque<std::string> gStrings;  // plugin text that the tables point at; a deque never moves its items

std::vector<PluginInfo> &plugins() { return gPlugins; }
const std::vector<std::string> &pluginDirs() { return gDirs; }

static const char *keep(const std::string &s) {
    gStrings.push_back(s);
    return gStrings.back().c_str();
}

static std::string trim(const std::string &s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static std::string upper(std::string s) {
    for (auto &c : s) c = (char)toupper((unsigned char)c);
    return s;
}
static std::string lower(std::string s) {
    for (auto &c : s) c = (char)tolower((unsigned char)c);
    return s;
}
static bool isDir(const std::string &p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
static std::vector<std::string> listDir(const std::string &dir) {
    std::vector<std::string> out;
    if (DIR *d = opendir(dir.c_str())) {
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            out.push_back(n);
        }
        closedir(d);
    }
    std::sort(out.begin(), out.end());
    return out;
}

// ------------------------------------------------------------------ the text format
// Lines are "key = value". "[section]" starts a new thing. '#' starts a comment.
struct Section {
    std::string kind, file;
    int line = 0;
    std::vector<std::pair<std::string, std::string>> kv;
    std::map<std::string, int> lineOf;
};

static std::vector<Section> parseFile(const std::string &path, const std::string &shown, std::vector<std::string> &errors) {
    std::vector<Section> out;
    std::ifstream f(path);
    if (!f) { errors.push_back(shown + ": can't be read"); return out; }
    std::string raw;
    int ln = 0;
    Section *cur = nullptr;
    Section loose;  // keys before the first [section] belong to [plugin] in plugin.txt
    loose.kind = "";
    loose.file = shown;
    while (std::getline(f, raw)) {
        ln++;
        size_t hash = raw.find('#');
        std::string line = trim(hash == std::string::npos ? raw : raw.substr(0, hash));
        if (line.empty()) continue;
        if (line.front() == '[') {
            if (line.back() != ']') { errors.push_back(shown + " line " + std::to_string(ln) + ": a section needs a closing ]"); continue; }
            Section s;
            s.kind = lower(trim(line.substr(1, line.size() - 2)));
            s.file = shown;
            s.line = ln;
            out.push_back(s);
            cur = &out.back();
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) { errors.push_back(shown + " line " + std::to_string(ln) + ": expected key = value"); continue; }
        std::string k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
        Section &s = cur ? *cur : loose;
        s.kv.push_back({k, v});
        s.lineOf[k] = ln;
    }
    if (!loose.kv.empty()) { loose.kind = "plugin"; loose.line = 1; out.insert(out.begin(), loose); }
    return out;
}

// Reads typed values from one section and remembers which keys were used, so unknown keys can be reported.
struct Reader {
    const Section &s;
    PluginInfo &pi;
    std::set<std::string> used;
    bool bad = false;
    std::string why;
    Reader(const Section &sec, PluginInfo &info) : s(sec), pi(info) {}

    std::string where() const { return s.file + " [" + s.kind + "] line " + std::to_string(s.line); }
    bool has(const std::string &k) const {
        for (auto &p : s.kv) if (p.first == k) return true;
        return false;
    }
    std::string str(const std::string &k, const std::string &def = "") {
        used.insert(k);
        std::string v = def;
        for (auto &p : s.kv) if (p.first == k) v = p.second;  // the last one wins
        return v;
    }
    float num(const std::string &k, float def, float lo, float hi) {
        if (!has(k)) { used.insert(k); return def; }
        std::string v = str(k);
        char *end = nullptr;
        float f = strtof(v.c_str(), &end);
        if (end == v.c_str() || !std::isfinite(f)) {
            pi.warnings.push_back(where() + ": " + k + " = \"" + v + "\" is not a number, using " + fmt(def));
            return def;
        }
        if (f < lo || f > hi) {
            float c = std::max(lo, std::min(hi, f));
            pi.warnings.push_back(where() + ": " + k + " = " + v + " is outside " + fmt(lo) + " to " + fmt(hi) + ", using " + fmt(c));
            return c;
        }
        return f;
    }
    // one word from a list; returns def (and warns) when it isn't one of them
    int pick(const std::string &k, const std::vector<std::string> &names, int def) {
        if (!has(k)) { used.insert(k); return def; }
        std::string v = upper(str(k));
        for (size_t i = 0; i < names.size(); i++) if (names[i] == v) return (int)i;
        std::string all;
        for (auto &n : names) all += (all.empty() ? "" : ", ") + n;
        pi.warnings.push_back(where() + ": " + k + " = " + v + " is not one of " + all + ", using " + names[def]);
        return def;
    }
    void fail(const std::string &msg) { if (!bad) { bad = true; why = msg; } }
    void unknownKeys() {
        for (auto &p : s.kv)
            if (!used.count(p.first)) pi.warnings.push_back(where() + ": unknown key \"" + p.first + "\" was ignored");
    }
    static std::string fmt(float f) {
        char b[32];
        snprintf(b, sizeof b, "%g", f);
        return b;
    }
};

static const std::vector<std::string> BASE_NAMES = {"VECTOR", "LANCE", "NOVA", "WRAITH"};

// "x,y; x,y; ..." -> points. Returns an error message, or "" when fine.
static std::string parseShape(const std::string &v, ShipInfo &si) {
    std::vector<Vector2> pts;
    std::stringstream ss(v);
    std::string part;
    while (std::getline(ss, part, ';')) {
        part = trim(part);
        if (part.empty()) continue;
        float x, y;
        if (sscanf(part.c_str(), "%f , %f", &x, &y) != 2) return "shape point \"" + part + "\" is not x,y";
        if (fabsf(x) > 32 || fabsf(y) > 32) return "shape point \"" + part + "\" is outside -32 to 32";
        pts.push_back({x, y});
    }
    if (pts.size() < 3 || pts.size() > 6) return "shape needs 3 to 6 points, it has " + std::to_string(pts.size());
    float maxX = -99;
    for (auto &p : pts) maxX = std::max(maxX, p.x);
    if (maxX < 10) return "the shape's nose (the point furthest along +x) should reach at least x = 10";
    si.n = (int)pts.size();
    for (int i = 0; i < si.n; i++) si.shape[i] = pts[i];
    return "";
}

// ------------------------------------------------------------------ [ship]
static void addShip(const Section &s, PluginInfo &pi) {
    Reader r(s, pi);
    std::string name = upper(r.str("name"));
    if (name.empty()) r.fail("needs a name");
    else if (name.size() > 12) r.fail("name \"" + name + "\" is longer than 12 letters");
    for (auto &sh : SHIPS) if (upper(sh.name) == name) r.fail("a ship called " + name + " already exists");
    if (numShips() >= 32) r.fail("the game already has 32 ships");
    int base = r.pick("base", BASE_NAMES, 0);
    ShipInfo si = SHIPS[base];
    si.base = base;
    if (r.has("shape")) {
        std::string bad = parseShape(r.str("shape"), si);
        if (!bad.empty()) r.fail(bad);
    }
    si.col = {(unsigned char)r.num("color_r", si.col.r, 0, 255), (unsigned char)r.num("color_g", si.col.g, 0, 255),
              (unsigned char)r.num("color_b", si.col.b, 0, 255), 255};
    si.fireMul = r.num("fire_delay", 1, 0.5f, 2);
    si.dmgMul = r.num("damage", 1, 0.5f, 2);
    si.speedMul = r.num("speed", 1, 0.8f, 1.25f);
    si.dashMul = r.num("dash_cooldown", 1, 0.4f, 2);
    si.lifeAdd = (int)lroundf(r.num("lives", 0, -2, 2));
    static const char *barKeys[4] = {"bar_power", "bar_spread", "bar_speed", "bar_dash"};
    for (int k = 0; k < 4; k++) si.bars[k] = (int)lroundf(r.num(barKeys[k], (float)si.bars[k], 1, 5));
    si.unlockMedal = -1;
    if (r.has("unlock")) {
        std::string u = upper(r.str("unlock"));
        if (u != "NONE" && !u.empty()) {
            int m = -1;
            for (int i = 0; i < M_COUNT; i++) if (upper(MEDALS[i].name) == u) m = i;
            if (m < 0) pi.warnings.push_back(r.where() + ": unlock = " + u + " is not a medal name, so the ship is open from the start");
            si.unlockMedal = m;
        }
    }
    std::string role = r.str("role", "Plugin ship");
    std::string desc = r.str("description", "A plugin ship from " + (pi.name.empty() ? pi.id : pi.name) + ".");
    if (role.size() > 18) { pi.warnings.push_back(r.where() + ": role is cut to 18 characters"); role = role.substr(0, 18); }
    if (desc.size() > 110) { pi.warnings.push_back(r.where() + ": description is cut to 110 characters"); desc = desc.substr(0, 110); }
    r.unknownKeys();
    if (r.bad) { pi.errors.push_back(r.where() + ": ship skipped, " + r.why); return; }
    si.name = keep(name);
    si.role = keep(role);
    si.desc = keep(desc);
    SHIPS.push_back(si);
    pi.ships++;
}

// ------------------------------------------------------------------ [difficulty]
static void addDifficulty(const Section &s, PluginInfo &pi) {
    Reader r(s, pi);
    std::string name = upper(r.str("name"));
    if (name.empty()) r.fail("needs a name");
    else if (name.size() > 22) r.fail("name \"" + name + "\" is longer than 22 letters");
    for (auto &d : DIFFS) if (upper(d.name) == name) r.fail("a difficulty called " + name + " already exists");
    if (numDiffs() >= 16) r.fail("the game already has 16 difficulty tiers");
    DiffInfo d = DIFFS[DIFF_DEFAULT];
    std::string desc = r.str("description", "A plugin difficulty tier.");
    if (desc.size() > 80) { pi.warnings.push_back(r.where() + ": description is cut to 80 characters"); desc = desc.substr(0, 80); }
    d.col = {(unsigned char)r.num("color_r", 200, 0, 255), (unsigned char)r.num("color_g", 200, 0, 255), (unsigned char)r.num("color_b", 200, 0, 255), 255};
    d.lives = (int)lroundf(r.num("lives", (float)d.lives, 1, 9));
    d.respawnInv = r.num("respawn_shield", d.respawnInv, 0.5f, 6);
    d.enemyTime = r.num("enemy_speed", d.enemyTime, 0.5f, 1.6f);
    d.bulletSpd = r.num("enemy_bullet_speed", d.bulletSpd, 0.5f, 1.6f);
    d.budget = r.num("enemy_count", d.budget, 0.4f, 2.5f);
    d.scoreMul = r.num("score", d.scoreMul, 0.1f, 5);
    d.extraLives = r.num("extra_lives", d.extraLives ? 1.f : 0.f, 0, 1) > 0.5f;
    r.unknownKeys();
    if (r.bad) { pi.errors.push_back(r.where() + ": difficulty skipped, " + r.why); return; }
    d.name = keep(name);
    d.desc = keep(desc);
    DIFFS.push_back(d);
    pi.diffs++;
}

// ------------------------------------------------------------------ loading
static std::set<std::string> readOff(const std::string &file) {
    std::set<std::string> off;
    std::ifstream f(file);
    std::string l;
    while (std::getline(f, l)) if (!trim(l).empty()) off.insert(trim(l));
    return off;
}

static void loadOne(PluginInfo &pi) {
    std::vector<std::string> errs;
    std::vector<Section> all;
    if (FILE *f = fopen((pi.dir + "plugin.txt").c_str(), "r")) fclose(f);
    else { pi.errors.push_back("plugin.txt is missing, so the folder was skipped"); return; }
    // plugin.txt first, then any other .txt files in the folder in alphabetical order
    std::vector<std::string> files = {"plugin.txt"};
    for (auto &n : listDir(pi.dir))
        if (n != "plugin.txt" && n.size() > 4 && lower(n.substr(n.size() - 4)) == ".txt" && lower(n) != "readme.txt") files.push_back(n);
    for (auto &fn : files) {
        auto secs = parseFile(pi.dir + fn, fn, pi.errors);
        all.insert(all.end(), secs.begin(), secs.end());
    }
    bool header = false;
    for (auto &s : all) {
        if (s.kind != "plugin") continue;
        if (s.file != "plugin.txt") { pi.warnings.push_back(s.file + ": [plugin] belongs in plugin.txt, ignored"); continue; }
        Reader r(s, pi);
        pi.name = r.str("name", pi.id).substr(0, 32);
        pi.author = r.str("author", "unknown").substr(0, 32);
        pi.version = r.str("version", "1.0").substr(0, 12);
        pi.description = r.str("description").substr(0, 200);
        pi.game = r.str("game_version");
        r.unknownKeys();
        header = true;
    }
    if (!header) pi.name = pi.id;
    pi.loaded = true;
    if (!pi.enabled) return;
    for (auto &s : all) {
        if (s.kind == "plugin") continue;
        else if (s.kind == "ship") addShip(s, pi);
        else if (s.kind == "difficulty") addDifficulty(s, pi);
        else pi.errors.push_back(s.file + " line " + std::to_string(s.line) + ": unknown section [" + s.kind + "], use [ship] or [difficulty]");
    }
}

void loadPlugins(const std::vector<std::string> &dirs, const std::string &offFile) {
    gDirs = dirs;
    gOffFile = offFile;
    auto off = offFile.empty() ? std::set<std::string>() : readOff(offFile);
    std::set<std::string> seenIds;
    for (auto &d : dirs) {
        if (!isDir(d)) continue;
        for (auto &n : listDir(d)) {
            std::string path = d + n + "/";
            if (!isDir(path) || seenIds.count(n)) continue;
            seenIds.insert(n);
            PluginInfo pi;
            pi.id = n;
            pi.dir = path;
            pi.enabled = !off.count(n);
            loadOne(pi);
            gPlugins.push_back(pi);
        }
    }
}

void setPluginEnabled(const std::string &id, bool on) {
    for (auto &p : gPlugins) if (p.id == id) p.enabled = on;
    if (gOffFile.empty()) return;
    std::ofstream f(gOffFile);
    for (auto &p : gPlugins) if (!p.enabled) f << p.id << "\n";
}

int printPluginReport() {
    int errors = 0;
    printf("plugin folders:");
    for (auto &d : gDirs) printf(" %s%s", d.c_str(), isDir(d) ? "" : " (missing)");
    printf("\n");
    if (gPlugins.empty()) printf("no plugins found\n");
    for (auto &p : gPlugins) {
        printf("%s %s (%s) v%s by %s: %d ships, %d difficulty tiers\n", p.enabled ? "[on] " : "[off]", p.name.c_str(), p.id.c_str(),
               p.version.c_str(), p.author.c_str(), p.ships, p.diffs);
        for (auto &e : p.errors) printf("   ERROR %s\n", e.c_str());
        for (auto &w : p.warnings) printf("   warning %s\n", w.c_str());
        errors += (int)p.errors.size();
    }
    printf("totals: %d ships, %d difficulty tiers\n", numShips(), numDiffs());
    return errors;
}
