// Game state, entities, rules and rendering of the world and HUD.
#pragma once
#include "common.hpp"
#include "gfx.hpp"
#include "meta.hpp"

// -------------------------------------------------------------- entities ---
enum EType { E_ROCK, E_SEEKER, E_WEAVER, E_GUNNER, E_SPLITTER, E_MINI, E_WELL };

struct Enemy {
    int id = 0, type = 0, size = 0, pts = 0;
    Vector2 p{0, 0}, v{0, 0};
    float r = 10, hp = 1, maxhp = 1, ang = 0, spin = 0, t = 0, spawn = 0.9f, shoot = 2, flash = 0;
    float shape[10] = {};
    Color col = C_WHITE;
    bool dead = false;
    int dashHit = 0;  // WRAITH: the dash that last cut this enemy, so one dash hits it once
};
struct Bullet { Vector2 p, v; float life, dmg, r; int pierce, bounce, homing, lastHit; bool over; };
struct EBullet { Vector2 p, v; float r, life; Color c; };
struct Particle { Vector2 p, v; float life, max, size; Color c; };
struct Shard { Vector2 p, v; float life; };
struct Pickup { Vector2 p, v; int kind; float life, t; };
struct Popup { Vector2 p; std::string s; float life, max, size; Color c; };
struct Ring { Vector2 p; float r0, r1, life, max, w; Color c; };
struct Ghost { Vector2 p; float ang, life; };

// Four bosses take turns, one every five waves: Warden, Coil, Prism, Hive. After the fourth they return as MK 2, MK 3...
enum BossKind { B_WARDEN, B_COIL, B_PRISM, B_HIVE, B_COUNT };
struct BossInfo { const char *name, *arrives, *style; Color col; };
extern const BossInfo BOSSES[B_COUNT];

struct Boss {
    bool active = false, dying = false, summoned = false;
    int kind = B_WARDEN;
    Vector2 p{VW / 2.f, -140};
    // coreHp is the boss's main health for every kind. segHp is the Warden's armour plates or the Coil's body nodes.
    float t = 0, ang = 0, coreHp = 1, coreMax = 1, segHp[6] = {}, segMax = 1, segFlash[6] = {}, flash = 0;
    int tier = 0, pattern = 0;  // tier: difficulty step, grows by one every boss wave
    float patT = 0, fireT = 0, spiralA = 0, dieT = 0, enter = 0, boomT = 0;

    // The Coil: a serpent. body[0] is the head; nodes sit on every third body segment from 2.
    static constexpr int BODY = 19;
    Vector2 body[BODY] = {};
    float heading = PI / 2, lungeT = 0, windup = 0;
    Vector2 lungeDir{0, 1};
    // The Prism: telegraphed laser beams and a vent window where it takes full damage.
    struct Beam { Vector2 a; float ang, warn, life, w; bool spin; };
    std::vector<Beam> beams;
    float vent = 0, blinkT = 0;
    Vector2 blinkTo{0, 0};
    int blinks = 0;
    // The Hive: an orbiting drone shield and lobbed mortar shells.
    struct Drone { Vector2 p, v; float hp, a, t; int mode; };  // mode 0 orbit, 1 launched
    std::vector<Drone> drones;
    struct Mortar { Vector2 from, to; float t, dur; };
    std::vector<Mortar> mortars;

    Vector2 segPos(int i) const;  // Warden plate or Coil node i
    float segRadius() const { return kind == B_COIL ? 22.f : 30.f; }
    int segsAlive() const { int n = 0; for (float h : segHp) n += h > 0; return n; }
    bool coreOpen() const;      // can the main body be damaged right now
    float health() const;       // 0..1 for the HUD bar
};

// Difficulty tiers, modelled on DOOM Eternal's five: the top one is the hard tier with a single life.
struct DiffInfo {
    const char *name, *desc;
    Color col;
    int lives;          // lives at the start of a run
    float respawnInv;   // seconds of invulnerability after a respawn
    float enemyTime;    // enemy clock speed: movement, turning and fire rate
    float bulletSpd;    // enemy bullet speed
    float budget;       // enemies per wave
    float scoreMul;     // all points are multiplied by this
    bool extraLives;    // +1 life pickups and the Extra Life upgrade exist
};
// The built-in tiers first (BUILTIN_DIFFS of them), then plugin tiers (plugins.cpp).
constexpr int BUILTIN_DIFFS = 5, DIFF_DEFAULT = 1;
extern std::vector<DiffInfo> DIFFS;
inline int numDiffs() { return (int)DIFFS.size(); }

struct Player {
    Vector2 p{VW / 2.f, VH / 2.f}, v{0, 0};
    float ang = -PI / 2, fireT = 0, dashT = 0, dashCD = 0, invuln = 2, respawn = 0;
    int lives = 3, bombs = 2, wlevel = 1, shield = 0;
    int dashN = 0;  // dashes so far this run
    bool alive = true;
};

enum Upg { U_RATE, U_DMG, U_PIERCE, U_SPEED, U_DASH, U_MAGNET, U_HOMING, U_RICOCHET, U_LIFE, U_BOMB, U_SHIELD, U_OVER, U_COUNT };
struct UpgInfo { const char *name, *desc; int maxLv; Color col; };
static const UpgInfo UPG[U_COUNT] = {
    {"Overclock", "Fire 18% faster", 5, C_YELLOW},
    {"Hot rounds", "+50% bullet damage", 5, C_ORANGE},
    {"Railcore", "Shots pierce one more enemy", 3, C_CYAN},
    {"Thrusters", "Move 12% faster", 3, C_GREEN},
    {"Phase coil", "Dash recharges 30% sooner", 3, C_BLUE},
    {"Magnet", "Pull shards from further away", 3, C_PURPLE},
    {"Seeker rounds", "Shots curve toward enemies", 3, C_PINK},
    {"Ricochet", "Shots bounce off the walls", 2, C_CYAN},
    {"Spare hull", "+1 life", 9, C_GREEN},
    {"Bomb bay", "+2 bombs now", 3, C_ORANGE},
    {"Aegis", "Start every wave with a shield", 1, C_CYAN},
    {"Overdrive+", "Overdrive charges 50% faster", 2, C_GOLD},
};

struct Stats { float fireMul = 1, dmg = 1, speedMul = 1, dashCD = 1.1f, magnet = 110, overGain = 1; int pierce = 0, homing = 0, bounce = 0, waveShield = 0; };

struct Input { Vector2 move{0, 0}, aim{1, 0}; bool fire = false, dash = false, bomb = false, over = false; };

enum State { S_TITLE, S_PLAY, S_UPGRADE, S_OVER };

// ------------------------------------------------------------------ game ---
struct Game {
    State state = S_TITLE;
    bool paused = false, god = false, touchUI = false;
    float overScreenT = 0;  // time on the game-over screen, so a stray tap can't skip it
    float t = 0, playTime = 0;
    int diff = DIFF_DEFAULT;      // difficulty of the run in progress
    int startWave0 = 1;           // wave the run started on (--wave skips ahead: such runs stay off the world board)
    int wantDiff = DIFF_DEFAULT;
    int godHits = 0;              // test only: hits god mode absorbed  // difficulty the next run starts with (from Settings)
    const DiffInfo &D() const { return daily ? dailyDiff : DIFFS[diff]; }
    long long pts(long long p) const { return (long long)llroundf((float)p * D().scoreMul); }
    long long score = 0;
    int mult = 1, combo = 0, maxMult = 1, kills = 0, wave = 0, budget = 0, nextId = 1;
    long long shotsFired = 0, shotsHit = 0;
    float comboT = 0, spawnT = 0, betweenT = 0, bossPending = 0, banner = 0, freezeT = 0, timeScale = 1;
    float shake = 0, aberr = 0, flash = 0, over = 0, overT = 0, gameOverT = -1, overHint = 0;
    bool waveActive = false, upgradeNext = false;
    std::string bannerText, bannerSub;
    Player pl;
    Stats st;
    int upgLv[U_COUNT] = {};
    int cards[3] = {0, 1, 2}, cardSel = 0;
    float upgT = 0;
    int rank = -1;
    Boss boss;
    Grid grid;
    std::vector<Enemy> enemies, spawnQ;
    std::vector<Bullet> bullets;
    std::vector<EBullet> ebullets;
    std::vector<Particle> parts;
    std::vector<Shard> shards;
    std::vector<Pickup> pickups;
    std::vector<Popup> popups;
    std::vector<Ring> rings;
    std::vector<Ghost> ghosts;
    struct HiScore { long long score = 0; int wave = 0, diff = DIFF_DEFAULT, ship = 0; };
    std::vector<HiScore> scores;  // top 5, best first; each remembers its difficulty and ship
    std::string scorePath;
    Vector2 mouse{VW / 2.f, VH / 2.f};
    float titleT = 0;
    float spaceA = 1;           // space backdrop strength: fades out while a boss is on screen
    void drawSpace();

    // ---------------------------------------------------------- ships, medals, daily rift (meta.hpp)
    Profile prof;               // saved between runs: medals, the chosen ship, daily bests
    int ship = SH_VECTOR;       // ship of the run in progress
    int forceShip = -1;         // test: fly this ship even if it is locked
    float shotDmg = 1;          // ship and daily-rule damage factor on top of st.dmg
    bool daily = false;         // this run is the Daily Rift
    bool dailyBest = false;     // the run that just ended beat today's best
    DailyRules rules;
    DiffInfo dailyDiff{};       // the normal difficulty with the day's rules applied
    int overUses = 0, hitsThisWave = 0;
    std::vector<int> medalQ;    // medals waiting for their toast
    float medalT = 0;
    std::vector<int> runMedals; // medals earned this run, for the game-over screen
    void medal(int m);
    void drawMedalToast();

    // ---------------------------------------------------------- scores
    void loadScores();
    int submitScore(long long s, int w, int d, int sh);
    long long best() const;

    // ---------------------------------------------------------- effects
    void addP(Vector2 p, Vector2 v, Color c, float life, float size);
    void explode(Vector2 p, Color c, int n, float spd, float life);
    void ring(Vector2 p, float r0, float r1, float life, Color c, float w);
    void popup(Vector2 p, const std::string &s, Color c, float size = 22, float life = 0.9f);
    void bigBanner(const std::string &s, const std::string &sub, float dur = 2.2f);

    // ---------------------------------------------------------- lifecycle
    void clearWorld();
    void newGame(int startWave = 1, bool dailyRun = false);
    void startWave();
    Vector2 farPoint(float minD);
    Enemy makeEnemy(int type, Vector2 p, float spawnDelay, int size = 3);
    int activeEnemies() const;
    void spawnGroup();
    void director(float dt);

    // ---------------------------------------------------------- upgrades
    void openUpgrade();
    void applyUpgrade(int u);

    // ---------------------------------------------------------- boss
    void startBoss();
    void fireE(Vector2 p, Vector2 v, float r, Color c);
    void updateBoss(float dt);
    // returns true if the bullet was consumed
    bool bulletVsBoss(Bullet &bu);
    void bombBoss();
    void killBoss();
    void bossWarden(float dt);
    void bossCoil(float dt);
    void bossPrism(float dt);
    void bossHive(float dt);
    void drawWarden();
    void drawCoil();
    void drawPrism();
    void drawHive();
    int bossKills = 0;

    // ---------------------------------------------------------- combat
    void hitPlayer();
    void respawnPlayer();
    void dropPickup(Vector2 p, float bonus);
    void killEnemy(Enemy &e);
    void damageEnemy(Enemy &e, float dmg, Vector2 dir);
    void useBomb();
    void firePlayer(Vector2 aim);
    void collectPickup(Pickup &k);

    // ---------------------------------------------------------- update
    void updateFx(float dt);
    void updatePlayer(float dt, const Input &in);
    void updateEnemies(float dt);
    void updateBullets(float dt);
    void collide();
    void updateLoot(float dt);
    void update(float dt, const Input &in);

    // ---------------------------------------------------------- draw
    void drawEnemy(const Enemy &e);
    void drawBoss();
    void drawWorld();
    void drawShipIcon(Vector2 c, Color col);
    void drawHUD();
    void drawCrosshair();
    void dim(float a);
    Rectangle cardRect(int i);
    void drawUpgrade();
};
