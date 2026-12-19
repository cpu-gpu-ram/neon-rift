#include "game.hpp"
#include <sstream>

#include <fstream>

#include "audio.hpp"

std::vector<DiffInfo> DIFFS = {
    {"JUST HERE FOR THE GLOW", "5 lives, slower enemies, fewer of them. Score x0.5", C_GREEN, 5, 3.5f, 0.80f, 0.80f, 0.80f, 0.5f, true},
    {"BURN ME BRIGHT", "The intended game. 3 lives. Score x1", C_CYAN, 3, 2.5f, 1.00f, 1.00f, 1.00f, 1.0f, true},
    {"ULTRA-NEON", "Faster, more aggressive enemies, and more of them. Score x1.5", C_YELLOW, 3, 2.0f, 1.12f, 1.12f, 1.15f, 1.5f, true},
    {"OVERLOAD", "2 lives. Enemies hit hard and fast. Score x2", C_ORANGE, 2, 1.6f, 1.25f, 1.25f, 1.30f, 2.0f, true},
    {"ULTRA-OVERLOAD", "OVERLOAD with ONE life and no extra lives. One death ends it. Score x3", C_PINK, 1, 1.6f, 1.25f, 1.25f, 1.30f, 3.0f, false},
};

// One "score wave difficulty ship" per line. Files from before 1.4.0 have only score and wave: those
// runs were most likely on the default difficulty, so that is what they show.
void Game::loadScores() {
    scores.clear();
    std::ifstream f(scorePath);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ls(line);
        HiScore h;
        if (!(ls >> h.score >> h.wave)) continue;
        if (!(ls >> h.diff)) h.diff = DIFF_DEFAULT;
        if (!(ls >> h.ship)) h.ship = 0;
        h.diff = std::clamp(h.diff, 0, numDiffs() - 1);
        h.ship = std::clamp(h.ship, 0, numShips() - 1);
        scores.push_back(h);
    }
    std::stable_sort(scores.begin(), scores.end(), [](auto &a, auto &b) { return a.score > b.score; });
    if (scores.size() > 5) scores.resize(5);
}

int Game::submitScore(long long s, int w, int d, int sh) {
    if (s <= 0) return -1;
    scores.push_back({s, w, d, sh});
    std::stable_sort(scores.begin(), scores.end(), [](auto &a, auto &b) { return a.score > b.score; });
    int r = -1;
    for (size_t i = 0; i < scores.size(); i++)
        if (scores[i].score == s && scores[i].wave == w && scores[i].diff == d) { r = (int)i; break; }
    if (scores.size() > 5) scores.resize(5);
    if (r >= 5) r = -1;
    std::ofstream f(scorePath);
    for (auto &e : scores) f << e.score << " " << e.wave << " " << e.diff << " " << e.ship << "\n";
    return r;
}

long long Game::best() const { return scores.empty() ? 0 : std::max(scores[0].score, score); }

void Game::addP(Vector2 p, Vector2 v, Color c, float life, float size) {
    if (parts.size() > 5000) return;
    parts.push_back({p, v, life, life, size, c});
}

void Game::explode(Vector2 p, Color c, int n, float spd, float life) {
    for (int i = 0; i < n; i++) {
        float a = frand(0, 2 * PI), s = spd * powf(frand(0.05f, 1), 0.6f);
        addP(p, dirv(a) * s, i % 5 == 0 ? C_WHITE : c, life * frand(0.4f, 1), frand(1.5f, 3.5f));
    }
}

void Game::ring(Vector2 p, float r0, float r1, float life, Color c, float w) { rings.push_back({p, r0, r1, life, life, w, c}); }

void Game::popup(Vector2 p, const std::string &s, Color c, float size, float life) { popups.push_back({p, s, life, life, size, c}); }

void Game::bigBanner(const std::string &s, const std::string &sub, float dur) { bannerText = s; bannerSub = sub; banner = dur; }

void Game::clearWorld() {
    enemies.clear(); spawnQ.clear(); bullets.clear(); ebullets.clear(); shards.clear();
    pickups.clear(); popups.clear(); ghosts.clear(); boss = Boss();
}

void Game::newGame(int startWave, bool dailyRun) {
    clearWorld();
    parts.clear(); rings.clear();
    daily = dailyRun;
    startWave0 = startWave;
    diff = daily ? DIFF_DEFAULT : std::max(0, std::min(numDiffs() - 1, wantDiff));
    ship = forceShip >= 0 ? forceShip % numShips() : prof.shipOpen(prof.ship) ? prof.ship : SH_VECTOR;
    if (daily) {  // the normal difficulty, bent by the day's two rules; the same first waves for everyone
        rules = dailyRules(todayKey());
        dailyDiff = DIFFS[DIFF_DEFAULT];
        dailyDiff.name = "DAILY RIFT";
        dailyDiff.col = C_GOLD;
        if (rules.has(MU_GLASS)) dailyDiff.bulletSpd *= 1.25f;
        if (rules.has(MU_SWARM)) { dailyDiff.budget *= 1.5f; dailyDiff.scoreMul *= 1.25f; }
        if (rules.has(MU_FRAGILE)) { dailyDiff.lives = 1; dailyDiff.extraLives = false; dailyDiff.scoreMul *= 2; }
        if (rules.has(MU_HYPER)) { dailyDiff.enemyTime *= 1.2f; dailyDiff.bulletSpd *= 1.1f; dailyDiff.scoreMul *= 1.5f; }
        rng.seed(dailySeed(rules.date));
    }
    pl = Player();
    pl.lives = D().lives;
    st = Stats();
    shotDmg = 1;
    const int kind = shipKind(ship);
    switch (kind) {
        case SH_LANCE: shotDmg = 1.3f; st.fireMul = 1.5f; st.pierce = 1; break;  // tuned on bot runs: still the boss killer
        case SH_NOVA: shotDmg = 0.85f; st.speedMul = 0.96f; break;
        case SH_WRAITH: st.dashCD = 0.55f; st.speedMul = 1.06f; pl.lives = std::max(1, pl.lives - 1); break;
        default: break;
    }
    {  // a plugin ship scales its base ship (all 1 for the built-in ones)
        const ShipInfo &si = SHIPS[ship];
        shotDmg *= si.dmgMul;
        st.fireMul *= si.fireMul;
        st.speedMul *= si.speedMul;
        st.dashCD *= si.dashMul;
        pl.lives = std::max(1, pl.lives + si.lifeAdd);
    }
    if (daily) {
        if (rules.has(MU_GLASS)) shotDmg *= 2;
        if (rules.has(MU_RICOCHET)) st.bounce += 2;
        if (rules.has(MU_ARSENAL)) pl.wlevel = 3;
        if (rules.has(MU_OVERFLOW)) st.overGain *= 2;
        if (rules.has(MU_HYPER)) st.speedMul *= 1.1f;
        if (rules.has(MU_MAGNET)) st.magnet *= 4;
        if (rules.has(MU_BOMBS)) pl.bombs = 5;
    }
    overUses = 0; hitsThisWave = 0; dailyBest = false;
    runMedals.clear(); medalQ.clear(); medalT = 0;
    for (int &l : upgLv) l = 0;
    score = 0; mult = 1; combo = 0; maxMult = 1; kills = 0; shotsFired = shotsHit = 0; bossKills = 0;
    comboT = 0; freezeT = 0; timeScale = 1; shake = 0; aberr = 0; flash = 0; over = 0; overT = 0;
    gameOverT = -1; playTime = 0; rank = -1; paused = false; upgradeNext = false;
    wave = std::max(0, startWave - 1);
    waveActive = false; betweenT = 0.6f; bossPending = 0;
    state = S_PLAY;
    grid.impulse(pl.p, 900, 500);
    ring(pl.p, 10, 400, 0.8f, C_CYAN, 4);
    snd.power.play(0.8f);
}

void Game::startWave() {
    wave++;
    waveActive = true;
    hitsThisWave = 0;
    if (wave >= 5) medal(M_WAVE5);
    if (wave >= 10) medal(M_WAVE10);
    if (wave >= 20) medal(M_WAVE20);
    bool bossWave = wave % 5 == 0;
    budget = bossWave ? 0 : (int)lroundf((7 + wave * 4) * D().budget);
    spawnT = 0.8f;
    if (bossWave) {
        bossPending = 2.6f;
        int k = (wave / 5 - 1) % B_COUNT;
        bigBanner("WARNING", BOSSES[k].arrives, 2.6f);
        snd.alarm.play(0.9f);
    } else {
        bigBanner("WAVE " + std::to_string(wave), wave == 1 ? "Survive. Chain kills. Grow the multiplier." : "", 2.0f);
    }
    if (st.waveShield && pl.alive) pl.shield = 1;
}

Vector2 Game::farPoint(float minD) {
    Vector2 q = V(VW / 2.f, VH / 2.f);
    for (int i = 0; i < 30; i++) {
        q = V(frand(AL + 60, AR - 60), frand(AT + 60, AB - 60));
        if (dist(q, pl.p) >= minD) return q;
    }
    return q;
}

Enemy Game::makeEnemy(int type, Vector2 p, float spawnDelay, int size) {
    Enemy e;
    e.id = nextId++;
    e.type = type;
    e.p = p;
    e.spawn = spawnDelay;
    e.ang = frand(0, 2 * PI);
    e.shoot = frand(1.2f, 2.6f);
    for (float &s : e.shape) s = frand(0.72f, 1.1f);
    float hpScale = 1 + 0.06f * std::max(0, wave - 1);
    switch (type) {
        case E_ROCK: {
            static const float R[4] = {0, 15, 25, 40}, H[4] = {0, 1, 3, 6};
            static const int P[4] = {0, 80, 40, 25};
            e.size = size; e.r = R[size]; e.hp = H[size]; e.pts = P[size]; e.col = C_ORANGE;
            e.v = dirv(frand(0, 2 * PI)) * frand(45, 85) * (1 + (3 - size) * 0.35f);
            e.spin = frand(-1.6f, 1.6f);
            hpScale = 1;
        } break;
        case E_SEEKER: e.r = 14; e.hp = 2; e.pts = 50; e.col = C_PINK; break;
        case E_WEAVER: e.r = 16; e.hp = 4; e.pts = 80; e.col = C_GREEN; break;
        case E_GUNNER: e.r = 20; e.hp = 6; e.pts = 120; e.col = C_YELLOW; break;
        case E_SPLITTER: e.r = 22; e.hp = 5; e.pts = 100; e.col = C_PURPLE; break;
        case E_MINI: e.r = 9; e.hp = 1; e.pts = 30; e.col = C_MINI; e.v = dirv(frand(0, 2 * PI)) * 220; break;
        case E_WELL: e.r = 30; e.hp = 40 + 4.f * wave; e.pts = 500; e.col = C_BLUE; hpScale = 1; break;
    }
    e.hp = ceilf(e.hp * hpScale);
    e.maxhp = e.hp;
    return e;
}

int Game::activeEnemies() const { int n = 0; for (auto &e : enemies) n += !e.dead; return n; }

void Game::spawnGroup() {
    struct W { int type; float w; };
    std::vector<W> pool = {{E_ROCK, 3}, {E_SEEKER, 4}};
    if (wave >= 2) pool.push_back({E_WEAVER, 3});
    if (wave >= 3) pool.push_back({E_GUNNER, 2.5f});
    if (wave >= 4) pool.push_back({E_SPLITTER, 2});
    int wells = 0;
    for (auto &e : enemies) wells += e.type == E_WELL && !e.dead;
    if (wave >= 6 && wells < 1 + wave / 9) pool.push_back({E_WELL, 0.7f});
    float tot = 0;
    for (auto &w : pool) tot += w.w;
    float r = frand(0, tot);
    int type = pool[0].type;
    for (auto &w : pool) { if (r < w.w) { type = w.type; break; } r -= w.w; }
    static const int cost[7] = {3, 1, 2, 3, 3, 1, 8};
    int count = 1;
    if (type == E_SEEKER) count = std::min(8, irand(3, 4 + wave / 3));
    if (type == E_WEAVER) count = irand(2, 3);
    if (type == E_ROCK) count = irand(1, 2);
    Vector2 c = farPoint(type == E_WELL ? 380 : 300);
    for (int i = 0; i < count; i++) {
        Vector2 p = c + (count > 1 ? dirv(i * 2 * PI / count) * 46 : V(0, 0));
        p.x = clampf(p.x, AL + 40, AR - 40); p.y = clampf(p.y, AT + 40, AB - 40);
        enemies.push_back(makeEnemy(type, p, 0.95f + i * 0.06f));
    }
    budget -= cost[type] * count;
    snd.spawn.play(0.6f, frand(0.9f, 1.1f));
}

void Game::director(float dt) {
    if (gameOverT >= 0) return;
    if (!waveActive) {
        betweenT -= dt;
        if (betweenT <= 0) {
            if (upgradeNext) { upgradeNext = false; openUpgrade(); }
            else startWave();
        }
        return;
    }
    if (bossPending > 0) { bossPending -= dt; if (bossPending <= 0) startBoss(); }
    int alive = activeEnemies();
    if (budget > 0) {
        if (alive == 0) spawnT = std::min(spawnT, 0.35f);
        spawnT -= dt;
        if (spawnT <= 0 && alive < 46) {
            spawnGroup();
            spawnT = std::max(0.7f, 2.2f - 0.08f * wave) * frand(0.7f, 1.3f);
        }
    }
    if (budget <= 0 && bossPending <= 0 && !boss.active && alive == 0) {
        waveActive = false;
        long long bonus = pts(250LL * wave);
        score += bonus;
        bigBanner("WAVE " + std::to_string(wave) + " CLEAR", "+" + std::to_string(bonus), 1.8f);
        medal(M_FIRST_WAVE);
        if (wave >= 3 && hitsThisWave == 0) medal(M_CLEAN);
        betweenT = 2.0f;
        upgradeNext = (wave % 5 == 0 || wave % 5 == 2);
        snd.select.play(0.6f);
    }
}

void Game::openUpgrade() {
    std::vector<int> ok;
    for (int i = 0; i < U_COUNT; i++) {
        if (upgLv[i] >= UPG[i].maxLv) continue;
        if (i == U_LIFE && (pl.lives >= 6 || !D().extraLives)) continue;
        ok.push_back(i);
    }
    std::shuffle(ok.begin(), ok.end(), rng);
    while (ok.size() < 3) ok.push_back(U_BOMB);
    for (int i = 0; i < 3; i++) cards[i] = ok[i];
    cardSel = 1;
    upgT = 0;
    state = S_UPGRADE;
    snd.power.play(0.6f, 0.8f);
}

void Game::applyUpgrade(int u) {
    upgLv[u]++;
    switch (u) {
        case U_RATE: st.fireMul *= 0.82f; break;
        case U_DMG: st.dmg += 0.5f; break;
        case U_PIERCE: st.pierce++; break;
        case U_SPEED: st.speedMul += 0.12f; break;
        case U_DASH: st.dashCD *= 0.7f; break;
        case U_MAGNET: st.magnet += 80; break;
        case U_HOMING: st.homing++; break;
        case U_RICOCHET: st.bounce++; break;
        case U_LIFE: pl.lives = std::min(6, pl.lives + 1); break;
        case U_BOMB: pl.bombs = std::min(6, pl.bombs + 2); break;
        case U_SHIELD: st.waveShield = 1; pl.shield = 1; break;
        case U_OVER: st.overGain *= 1.5f; break;
    }
    snd.select.play(0.9f);
    ring(pl.p, 10, 300, 0.7f, UPG[u].col, 4);
    grid.impulse(pl.p, 700, 400);
    state = S_PLAY;
    startWave();
}

void Game::fireE(Vector2 p, Vector2 v, float r, Color c) {
    if (ebullets.size() < 900) ebullets.push_back({p, v * D().bulletSpd, r, 7.f, c});
}

void Game::hitPlayer() {
    if (!pl.alive || pl.invuln > 0 || pl.dashT > 0 || gameOverT >= 0) return;
    if (god) { godHits++; pl.invuln = D().respawnInv; return; }  // count it, then the same grace a respawn would give
    hitsThisWave++;
    if (pl.shield > 0) {
        pl.shield = 0;
        pl.invuln = 1.2f;
        explode(pl.p, C_CYAN, 50, 400, 0.7f);
        ring(pl.p, 20, 220, 0.5f, C_CYAN, 5);
        for (auto &b : ebullets) if (dist(b.p, pl.p) < 220) b.life = 0;
        grid.impulse(pl.p, 900, 300);
        shake = std::max(shake, 10.f);
        snd.shield.play(1);
        popup(pl.p + V(0, -30), "SHIELD BROKEN", C_CYAN, 22);
        return;
    }
    pl.lives--;
    combo = 0; mult = 1; comboT = 0;
    pl.wlevel = std::max(1, pl.wlevel - 1);
    explode(pl.p, C_CYAN, 160, 700, 1.4f);
    explode(pl.p, C_WHITE, 60, 400, 1.0f);
    for (int i = 0; i < 3; i++) ring(pl.p, 10, 300 + i * 150.f, 0.6f + i * 0.2f, C_CYAN, 5);
    grid.impulse(pl.p, 2200, 600);
    shake = 24; aberr = 0.025f; flash = 0.45f; timeScale = 0.2f;
    ebullets.clear();
    snd.hurt.play(1); snd.bigboom.play(0.8f, 1.2f);
    pl.alive = false;
    if (pl.lives <= 0) gameOverT = 2.4f;
    else pl.respawn = 1.3f;
}

void Game::respawnPlayer() {
    pl.alive = true;
    pl.p = V(VW / 2.f, VH / 2.f);
    pl.v = V(0, 0);
    pl.invuln = D().respawnInv;
    for (auto &e : enemies)
        if (!e.dead && e.type != E_WELL && dist(e.p, pl.p) < 200) { e.dead = true; explode(e.p, e.col, 20, 300, 0.6f); }
    ring(pl.p, 10, 260, 0.6f, C_CYAN, 4);
    grid.impulse(pl.p, 1200, 400);
    snd.power.play(0.7f);
}

void Game::dropPickup(Vector2 p, float bonus) {
    if (!chance(0.055f + bonus)) return;
    float r = frand(0, 100);
    int kind = r < 40 ? 0 : r < 65 ? 1 : r < 90 ? 2 : 3;
    if (kind == 3 && (pl.lives >= 6 || !D().extraLives)) kind = 0;
    pickups.push_back({p, dirv(frand(0, 2 * PI)) * 40, kind, 11, 0});
}

void Game::killEnemy(Enemy &e) {
    e.dead = true;
    kills++;
    combo++;
    comboT = 2.6f;
    mult = std::min(20, 1 + combo / 5);
    maxMult = std::max(maxMult, mult);
    if (mult >= 10) medal(M_MULT10);
    if (kills >= 300) medal(M_KILLS300);
    long long p = pts((long long)e.pts * mult);
    score += p;
    if (e.pts >= 80 || mult > 1) popup(e.p, "+" + std::to_string(p), mult >= 5 ? C_YELLOW : C_WHITE, 18 + std::min(14, mult));
    explode(e.p, e.col, 16 + (int)e.r, 250 + e.r * 5, 0.8f);
    ring(e.p, e.r * 0.5f, e.r * 3.5f, 0.35f, e.col, 3);
    grid.impulse(e.p, 300 + e.r * 18, 110 + e.r * 3);
    shake = std::max(shake, 2 + e.r * 0.12f);
    snd.explode.play(0.55f + e.r / 80, clampf(1.5f - e.r / 50, 0.6f, 1.4f) * frand(0.9f, 1.1f));
    int ns = std::min(10, 1 + e.pts / 40);
    for (int i = 0; i < ns; i++) shards.push_back({e.p, dirv(frand(0, 2 * PI)) * frand(60, 220), 8});
    float bonus = 0;
    if (e.type == E_GUNNER) bonus = 0.05f;
    if (e.type == E_WELL) bonus = 0.6f;
    dropPickup(e.p, bonus);
    if (e.type == E_ROCK && e.size > 1)
        for (int i = 0; i < 2; i++) {
            Enemy c = makeEnemy(E_ROCK, e.p, 0, e.size - 1);
            c.v = dirv(angOf(e.v) + (i ? 0.7f : -0.7f) + frand(-0.3f, 0.3f)) * len(e.v) * frand(1.2f, 1.5f);
            spawnQ.push_back(c);
        }
    if (e.type == E_SPLITTER)
        for (int i = 0; i < 3; i++) {
            Enemy c = makeEnemy(E_MINI, e.p + dirv(e.ang + i * 2 * PI / 3) * 14, 0);
            c.v = dirv(e.ang + i * 2 * PI / 3) * 260;
            spawnQ.push_back(c);
        }
    if (e.type == E_WELL) {
        explode(e.p, C_BLUE, 150, 700, 1.4f);
        for (int i = 0; i < 2; i++) ring(e.p, 20, 350 + i * 200.f, 0.7f + i * 0.2f, i ? C_WHITE : C_BLUE, 5);
        grid.impulse(e.p, 1800, 500);
        shake = 20; aberr = 0.015f; freezeT = 0.08f;
        snd.bigboom.play(0.9f);
    } else if (e.r >= 30) freezeT = std::max(freezeT, 0.035f);
}

void Game::damageEnemy(Enemy &e, float dmg, Vector2 dir) {
    e.hp -= dmg;
    e.flash = 0.06f;
    if (e.type != E_WELL && e.type != E_ROCK) e.v += dir * 50;
    for (int i = 0; i < 3; i++) addP(e.p - dir * e.r, dirv(angOf(dir) + PI + frand(-0.8f, 0.8f)) * frand(100, 300), e.col, 0.25f, 2);
    if (e.hp <= 0) killEnemy(e);
    else snd.hit.play(0.2f, frand(0.9f, 1.3f));
}

void Game::useBomb() {
    if (pl.bombs <= 0 || !pl.alive) return;
    pl.bombs--;
    if (ebullets.size() >= 30) medal(M_BOMB30);
    for (auto &b : ebullets) addP(b.p, V(frand(-60, 60), frand(-60, 60)), b.c, 0.4f, 2);
    ebullets.clear();
    for (auto &e : enemies) if (!e.dead && e.spawn <= 0) damageEnemy(e, 30, norm(e.p - pl.p));
    bombBoss();
    for (int i = 0; i < 3; i++) ring(pl.p, 10, 900 + i * 200.f, 0.6f + i * 0.15f, i == 1 ? C_WHITE : C_ORANGE, 8);
    grid.impulse(pl.p, 3000, 1100);
    shake = 26; flash = 0.4f; aberr = 0.02f;
    snd.bomb.play(1);
}

void Game::firePlayer(Vector2 aim) {
    static const std::vector<std::vector<float>> PAT = {
        {0}, {-4, 4}, {-9, 0, 9}, {-13, -4.5f, 4.5f, 13}, {-16, -8, 0, 8, 16}};
    static const std::vector<std::vector<float>> LANCE = {  // tight: every shot lands on one target
        {0}, {-1.5f, 1.5f}, {-3, 0, 3}, {-4.5f, -1.5f, 1.5f, 4.5f}, {-6, -3, 0, 3, 6}};
    static const std::vector<std::vector<float>> NOVA = {  // two more bullets than the others, fanned wide
        {-8, 0, 8}, {-14, -5, 5, 14}, {-20, -10, 0, 10, 20}, {-24, -14.5f, -5, 5, 14.5f, 24}, {-28, -19, -9.5f, 0, 9.5f, 19, 28}};
    const int kind = shipKind(ship);
    const auto &table = kind == SH_LANCE ? LANCE : kind == SH_NOVA ? NOVA : PAT;
    const auto &angs = table[clampf(pl.wlevel, 1, 5) - 1];
    float base = angOf(aim);
    bool od = overT > 0;
    float spd = kind == SH_LANCE ? 1150.f : 980.f;
    for (float a : angs) {
        Vector2 d = dirv(base + a * DEG2RAD);
        Bullet b;
        b.p = pl.p + d * 20;
        b.v = d * spd + pl.v * 0.25f;
        b.life = 1.0f;
        b.dmg = st.dmg * shotDmg;
        b.r = kind == SH_LANCE ? 6 : 5;
        b.pierce = st.pierce + (od ? 2 : 0);
        b.bounce = st.bounce;
        b.homing = st.homing;
        b.lastHit = -1;
        b.over = od;
        bullets.push_back(b);
    }
    shotsFired++;
    pl.fireT = 0.105f * st.fireMul * (od ? 0.5f : 1.f);
    pl.v -= aim * 18;
    addP(pl.p + aim * 22, aim * 300 + V(frand(-40, 40), frand(-40, 40)), od ? C_GOLD : C_WHITE, 0.08f, 2);
    snd.shoot.play(0.28f, frand(0.95f, 1.05f) * (od ? 1.2f : 1.f));
}

void Game::collectPickup(Pickup &k) {
    static const char *names[4] = {"WEAPON UP", "SHIELD", "+1 BOMB", "+1 LIFE"};
    const Color cols[4] = {C_YELLOW, C_CYAN, C_ORANGE, C_GREEN};
    std::string label = names[k.kind];
    switch (k.kind) {
        case 0:
            if (pl.wlevel >= 5) { score += pts(1000); label = "MAX POWER +" + std::to_string(pts(1000)); }
            else pl.wlevel++;
            if (pl.wlevel >= 5) medal(M_POWER5);
            break;
        case 1: pl.shield = 1; break;
        case 2: pl.bombs = std::min(6, pl.bombs + 1); break;
        case 3: pl.lives = std::min(6, pl.lives + 1); break;
    }
    popup(k.p + V(0, -20), label, cols[k.kind], 24, 1.2f);
    explode(k.p, cols[k.kind], 30, 300, 0.6f);
    ring(k.p, 10, 120, 0.4f, cols[k.kind], 3);
    snd.pickup.play(0.8f);
    k.life = 0;
}

void Game::updateFx(float dt) {
    grid.update(dt);
    for (auto &p : parts) { p.p += p.v * dt; p.v *= expf(-dt * 2.6f); p.life -= dt; }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle &p) { return p.life <= 0; }), parts.end());
    for (auto &r : rings) r.life -= dt;
    rings.erase(std::remove_if(rings.begin(), rings.end(), [](const Ring &r) { return r.life <= 0; }), rings.end());
    for (auto &p : popups) { p.life -= dt; p.p.y -= 34 * dt; }
    popups.erase(std::remove_if(popups.begin(), popups.end(), [](const Popup &p) { return p.life <= 0; }), popups.end());
    for (auto &g : ghosts) g.life -= dt;
    ghosts.erase(std::remove_if(ghosts.begin(), ghosts.end(), [](const Ghost &g) { return g.life <= 0; }), ghosts.end());
    banner = std::max(0.f, banner - dt);
    shake = std::max(0.f, shake - 40 * dt);
    aberr = std::max(0.f, aberr - 0.04f * dt);
    flash = std::max(0.f, flash - 1.6f * dt);
}

void Game::updatePlayer(float dt, const Input &in) {
    if (!pl.alive) {
        if (gameOverT < 0) {
            pl.respawn -= dt;
            if (pl.respawn <= 0) respawnPlayer();
        }
        return;
    }
    pl.invuln = std::max(0.f, pl.invuln - dt);
    pl.dashCD = std::max(0.f, pl.dashCD - dt);
    if (len2(in.aim) > 0.01f) pl.ang = angOf(in.aim);
    Vector2 mv = len(in.move) > 1 ? norm(in.move) : in.move;
    if (pl.dashT > 0) {
        pl.dashT -= dt;
        ghosts.push_back({pl.p, pl.ang, 0.25f});
        addP(pl.p, V(frand(-60, 60), frand(-60, 60)), SHIPS[ship].col, 0.3f, 2);
        if (shipKind(ship) == SH_WRAITH)  // the phase blade: hits each enemy it passes through once per dash
            for (auto &e : enemies)  // a split spawns into spawnQ, so this loop stays valid
                if (!e.dead && e.spawn <= 0 && e.type != E_WELL && e.dashHit != pl.dashN && dist(e.p, pl.p) < e.r + 20) {
                    e.dashHit = pl.dashN;
                    damageEnemy(e, 5.f * st.dmg, norm(pl.v));
                    ring(e.p, 4, 40, 0.25f, C_GREEN, 2);
                }
        // a gravity well that travels with the ship: the grid is drawn in along the whole dash path
        grid.impulse(pl.p, -700 * dt * 60, 170);
        if (pl.dashT <= 0) {  // landing: a light ripple outward
            grid.impulse(pl.p, 520, 260);
            ring(pl.p, 8, 95, 0.35f, fadeC(C_CYAN, 0.7f), 2);
        }
    } else {
        float maxS = 380 * st.speedMul;
        pl.v += mv * (2900 * st.speedMul) * dt;
        pl.v *= expf(-dt * 7.5f);
        if (len(pl.v) > maxS) pl.v = norm(pl.v) * maxS;
        if (in.dash && pl.dashCD <= 0) {
            Vector2 d = len2(mv) > 0.01f ? norm(mv) : dirv(pl.ang);
            pl.v = d * 1150;
            pl.dashT = 0.17f;
            pl.dashN++;
            pl.dashCD = st.dashCD;
            snd.dash.play(0.8f);
            grid.impulse(pl.p, -500, 160);
        }
    }
    pl.p += pl.v * dt;
    if (pl.p.x < AL + 14) { pl.p.x = AL + 14; pl.v.x = 0; }
    if (pl.p.x > AR - 14) { pl.p.x = AR - 14; pl.v.x = 0; }
    if (pl.p.y < AT + 14) { pl.p.y = AT + 14; pl.v.y = 0; }
    if (pl.p.y > AB - 14) { pl.p.y = AB - 14; pl.v.y = 0; }
    if (len2(mv) > 0.01f && irand(0, 1) == 0)
        addP(pl.p - dirv(pl.ang) * 10, mv * -220 + V(frand(-40, 40), frand(-40, 40)), chance(0.5f) ? C_ORANGE : C_YELLOW, 0.3f, 2.5f);
    pl.fireT -= dt;
    if (in.fire && pl.fireT <= 0) firePlayer(norm(in.aim));
    if (in.bomb) useBomb();
    if (in.over && over >= 1 && overT <= 0) {
        overT = 7; over = 0;
        if (++overUses >= 3) medal(M_OVER3);
        bigBanner("OVERDRIVE", "", 1.2f);
        ring(pl.p, 10, 700, 0.7f, C_GOLD, 6);
        grid.impulse(pl.p, 1500, 600);
        snd.power.play(1, 1.3f);
    }
    if (overT > 0) overT -= dt;
}

void Game::updateEnemies(float dt) {
    float spd = 1 + std::min(0.5f, 0.03f * (wave - 1));
    bool chase = pl.alive;
    for (auto &e : enemies) {
        if (e.dead) continue;
        e.flash -= dt;
        if (e.spawn > 0) {
            e.spawn -= dt;
            if (e.spawn <= 0) { grid.impulse(e.p, 250, 120); ring(e.p, e.r * 3, e.r, 0.25f, e.col, 2); }
            continue;
        }
        e.t += dt;
        Vector2 to = pl.p - e.p;
        float d = len(to);
        Vector2 tn = d > 0.001f ? to * (1 / d) : V(1, 0);
        Vector2 perp = V(-tn.y, tn.x);
        switch (e.type) {
            case E_ROCK: e.ang += e.spin * dt; break;
            case E_SEEKER:
            case E_MINI: {
                float acc = e.type == E_MINI ? 700 : 520, mx = (e.type == E_MINI ? 300 : 235) * spd;
                if (chase) e.v += tn * acc * dt;
                else e.v *= expf(-dt);
                if (len(e.v) > mx) e.v = norm(e.v) * mx;
                if (len2(e.v) > 1) e.ang = angOf(e.v);
            } break;
            case E_WEAVER: {
                Vector2 want = (chase ? tn * 150 * spd : V(0, 0)) + perp * sinf(e.t * 4 + e.id) * 170;
                // sidestep an incoming shot, then needs 1.3 s to recover (e.shoot is the dodge cooldown here)
                e.shoot -= dt;
                if (e.shoot <= 0)
                    for (auto &b : bullets) {
                        Vector2 rel = e.p - b.p;
                        if (len2(rel) < 120 * 120) {
                            Vector2 bv = norm(b.v);
                            float side = rel.x * -bv.y + rel.y * bv.x;
                            e.v += V(-bv.y, bv.x) * (side > 0 ? 380.f : -380.f);
                            e.shoot = 1.3f;
                            break;
                        }
                    }
                e.v += (want - e.v) * std::min(1.f, dt * 4);
                e.ang += dt * 3;
            } break;
            case E_GUNNER: {
                Vector2 want = tn * ((d - 320) * 1.5f) + perp * ((e.id % 2) ? 90.f : -90.f);
                if (len(want) > 160 * spd) want = norm(want) * 160 * spd;
                e.v += (want - e.v) * std::min(1.f, dt * 3);
                e.ang = angOf(tn);
                e.shoot -= dt;
                if (e.shoot <= 0) {
                    if (chase && d < 900) {
                        for (int k = -1; k <= 1; k++) fireE(e.p + tn * 22, dirv(e.ang + k * 0.16f) * 290, 6, C_YELLOW);
                        snd.eshot.play(0.5f, frand(0.9f, 1.1f));
                    }
                    e.shoot = frand(1.9f, 2.7f) * std::max(0.6f, 1 - 0.03f * wave);
                }
            } break;
            case E_SPLITTER: {
                Vector2 want = chase ? tn * 95 * spd : V(0, 0);
                e.v += (want - e.v) * std::min(1.f, dt * 2);
                e.ang += dt * 2.5f;
            } break;
            case E_WELL: {
                e.v *= expf(-dt * 1.5f);
                if (chase) e.v += tn * 14 * dt;
                e.ang += dt * 1.2f;
                if (pl.alive && d < 430 && pl.dashT <= 0) pl.v -= tn * (1150 * (1 - d / 430)) * dt;
                if (irand(0, 2) == 0) {
                    float a = frand(0, 2 * PI);
                    Vector2 sp = e.p + dirv(a) * frand(90, 160);
                    addP(sp, (dirv(a + 1.2f) * -1) * 120 + (e.p - sp) * 1.4f, chance(0.5f) ? C_BLUE : C_PURPLE, 0.7f, 2);
                }
                grid.impulse(e.p, -55 * dt * 60, 160);
            } break;
        }
        e.p += e.v * dt;
        if (e.p.x < AL + e.r) { e.p.x = AL + e.r; e.v.x = fabsf(e.v.x); }
        if (e.p.x > AR - e.r) { e.p.x = AR - e.r; e.v.x = -fabsf(e.v.x); }
        if (e.p.y < AT + e.r) { e.p.y = AT + e.r; e.v.y = fabsf(e.v.y); }
        if (e.p.y > AB - e.r) { e.p.y = AB - e.r; e.v.y = -fabsf(e.v.y); }
        if (pl.alive && d < e.r * 0.85f + 10) hitPlayer();
    }
}

void Game::updateBullets(float dt) {
    for (auto &b : bullets) {
        b.life -= dt;
        if (b.homing > 0) {
            const Enemy *best = nullptr;
            float bd = 270 * 270;
            for (auto &e : enemies)
                if (!e.dead && e.spawn <= 0 && e.id != b.lastHit) {
                    float q = dist2(e.p, b.p);
                    if (q < bd) { bd = q; best = &e; }
                }
            if (best) {
                float a = angOf(b.v), want = angOf(best->p - b.p);
                a += clampf(angDiff(a, want), -4.f * b.homing * dt, 4.f * b.homing * dt);
                b.v = dirv(a) * len(b.v);
            }
        }
        for (auto &e : enemies)
            if (e.type == E_WELL && !e.dead && e.spawn <= 0) {
                Vector2 d = e.p - b.p;
                float l = len(d);
                if (l < 280 && l > 1) b.v += d * (1500 * (1 - l / 280) / l) * dt;
            }
        b.p += b.v * dt;
        bool out = b.p.x < AL || b.p.x > AR || b.p.y < AT || b.p.y > AB;
        if (out) {
            if (b.bounce > 0) {
                b.bounce--;
                if (b.p.x < AL || b.p.x > AR) b.v.x = -b.v.x;
                if (b.p.y < AT || b.p.y > AB) b.v.y = -b.v.y;
                b.p.x = clampf(b.p.x, AL, AR); b.p.y = clampf(b.p.y, AT, AB);
                b.life = std::max(b.life, 0.6f);
                b.lastHit = -1;
            } else {
                b.life = 0;
                for (int i = 0; i < 2; i++) addP(V(clampf(b.p.x, AL, AR), clampf(b.p.y, AT, AB)), V(frand(-120, 120), frand(-120, 120)), C_CYAN, 0.2f, 1.5f);
            }
        }
    }
    for (auto &b : ebullets) {
        b.life -= dt;
        b.p += b.v * dt;
        if (b.p.x < AL - 10 || b.p.x > AR + 10 || b.p.y < AT - 10 || b.p.y > AB + 10) b.life = 0;
        if (pl.alive && dist2(b.p, pl.p) < (b.r + 7) * (b.r + 7)) { b.life = 0; hitPlayer(); }
    }
}

void Game::collide() {
    for (auto &b : bullets) {
        if (b.life <= 0) continue;
        if (bulletVsBoss(b)) {
            if (b.pierce > 0) b.pierce--;
            else { b.life = 0; continue; }
        }
        for (auto &e : enemies) {
            if (e.dead || e.spawn > 0 || e.id == b.lastHit) continue;
            float rr = e.r + b.r;
            if (dist2(e.p, b.p) < rr * rr) {
                shotsHit++;
                b.lastHit = e.id;
                damageEnemy(e, b.dmg, norm(b.v));
                if (b.pierce > 0) b.pierce--;
                else { b.life = 0; break; }
            }
        }
    }
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet &b) { return b.life <= 0; }), bullets.end());
    ebullets.erase(std::remove_if(ebullets.begin(), ebullets.end(), [](const EBullet &b) { return b.life <= 0; }), ebullets.end());
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy &e) { return e.dead; }), enemies.end());
    for (auto &e : spawnQ) enemies.push_back(e);
    spawnQ.clear();
}

void Game::updateLoot(float dt) {
    for (auto &s : shards) {
        s.life -= dt;
        s.v *= expf(-dt * 3);
        if (pl.alive) {
            Vector2 d = pl.p - s.p;
            float l = len(d);
            if (l < st.magnet) s.v += d * (2200 / std::max(l, 1.f)) * dt;
            if (l < 20) {
                s.life = 0;
                score += pts(10LL * mult);
                if (overT <= 0) over = std::min(1.f, over + 0.011f * st.overGain);
                snd.shard.play(0.4f, 1 + std::min(1.f, mult * 0.05f));
            }
        }
        s.p += s.v * dt;
    }
    shards.erase(std::remove_if(shards.begin(), shards.end(), [](const Shard &s) { return s.life <= 0; }), shards.end());
    for (auto &k : pickups) {
        k.life -= dt;
        k.t += dt;
        k.p += k.v * dt;
        if (k.p.x < AL + 20 || k.p.x > AR - 20) k.v.x = -k.v.x;
        if (k.p.y < AT + 20 || k.p.y > AB - 20) k.v.y = -k.v.y;
        k.p.x = clampf(k.p.x, AL + 20, AR - 20); k.p.y = clampf(k.p.y, AT + 20, AB - 20);
        if (pl.alive && dist(k.p, pl.p) < 30) collectPickup(k);
    }
    pickups.erase(std::remove_if(pickups.begin(), pickups.end(), [](const Pickup &k) { return k.life <= 0; }), pickups.end());
}

void Game::update(float dt, const Input &in) {
    playTime += dt;
    if (score >= 100000) medal(M_SCORE100K);
    if (!medalQ.empty()) {
        if (medalT == 0) snd.power.play(0.7f, 1.5f);
        medalT += dt;
        if (medalT > 3.6f) { medalQ.erase(medalQ.begin()); medalT = 0; }
    }
    if (comboT > 0) { comboT -= dt; if (comboT <= 0) { combo = 0; mult = 1; } }
    director(dt);
    updatePlayer(dt, in);
    updateEnemies(dt * D().enemyTime);
    updateBoss(dt * (1 + (D().enemyTime - 1) * 0.6f));  // bosses scale less: they are already tuned hard
    updateBullets(dt);
    collide();
    updateLoot(dt);
    if (over >= 1 && overT <= 0) overHint += dt;
    else overHint = 0;
    if (gameOverT >= 0) {
        gameOverT -= dt;
        if (gameOverT < 0) {
            rank = daily ? -1 : submitScore(score, wave, diff, ship);  // the daily has its own best, in the profile
            state = S_OVER;
            overScreenT = 0;
            gameOverT = -1;
        }
    }
}

void Game::drawEnemy(const Enemy &e) {
    Color c = e.flash > 0 ? C_WHITE : e.col;
    if (e.spawn > 0) {
        float k = e.spawn / 0.95f;
        float a = (fmodf(t * 14, 1.f) < 0.5f) ? 0.85f : 0.3f;
        c = fadeC(e.col, a);
        neonCircle(e.p, e.r * (1 + k * 2.2f), fadeC(e.col, 0.5f * (1 - k)), 1.5f);
    }
    float sc = e.spawn > 0 ? 1 + e.spawn * 1.2f : 1;
    switch (e.type) {
        case E_ROCK: {
            Vector2 pts[10];
            for (int i = 0; i < 10; i++) pts[i] = dirv(i * 2 * PI / 10) * e.shape[i];
            neonShape(e.p, pts, 10, e.ang, e.r * sc, c, 2.6f);
            Vector2 in[10];
            for (int i = 0; i < 10; i++) in[i] = pts[i] * 0.45f;
            neonShape(e.p, in, 10, -e.ang * 0.7f, e.r * sc, fadeC(c, 0.35f), 1.2f);
        } break;
        case E_SEEKER:
            neonShape(e.p, DIAMOND, 4, e.ang, e.r * 1.25f * sc, c, 2.6f);
            neonShape(e.p, DIAMOND, 4, e.ang, e.r * 0.55f * sc, fadeC(c, 0.6f), 1.5f);
            break;
        case E_MINI: neonShape(e.p, TRI, 3, e.ang, e.r * 1.2f * sc, c, 2.2f); break;
        case E_WEAVER:
            neonShape(e.p, SQUARE, 4, e.ang, e.r * 1.3f * sc, c, 2.6f);
            neonShape(e.p, SQUARE, 4, -e.ang * 1.6f + PI / 4, e.r * 0.7f * sc, fadeC(c, 0.6f), 1.6f);
            break;
        case E_GUNNER: {
            float charge = clampf(1 - e.shoot / 0.45f, 0, 1);
            neonShape(e.p, TRI, 3, e.ang, e.r * 1.2f * sc, c, 2.8f);
            neonLine(e.p, e.p + dirv(e.ang) * (e.r + 12), c, 3);
            if (charge > 0 && e.spawn <= 0) {
                DrawCircleV(e.p + dirv(e.ang) * (e.r + 14), 3 + charge * 7, fadeC(C_WHITE, charge));
                DrawCircleV(e.p + dirv(e.ang) * (e.r + 14), 8 + charge * 12, fadeC(C_YELLOW, charge * 0.3f));
            }
        } break;
        case E_SPLITTER:
            for (int k = 0; k < 3; k++) {
                float a = e.ang + k * 2 * PI / 3;
                neonShape(e.p + dirv(a) * e.r * 0.55f * sc, TRI, 3, a, e.r * 0.55f * sc, c, 2.2f);
            }
            neonCircle(e.p, e.r * 0.25f * sc, c, 1.5f);
            break;
        case E_WELL: {
            float pulse = 1 + sinf(t * 5) * 0.08f;
            DrawCircleV(e.p, e.r * 1.05f * sc, fadeC(BLACK, 0.85f));
            neonCircle(e.p, e.r * pulse * sc, c, 3);
            for (int k = 0; k < 3; k++) {
                float rr = e.r * (1.6f + k * 0.55f) * sc, a0 = (e.ang * (k % 2 ? -1 : 1) + k) * RAD2DEG;
                for (int s = 0; s < 4; s++)
                    DrawRing(e.p, rr - 1.5f, rr + 1.5f, a0 + s * 90, a0 + s * 90 + 50, 12, fadeC(k == 1 ? C_PURPLE : c, 0.7f - k * 0.18f));
            }
            if (e.hp < e.maxhp) DrawRing(e.p, e.r * 0.6f, e.r * 0.72f, -90, -90 + 360 * (e.hp / e.maxhp), 32, fadeC(C_WHITE, 0.6f));
        } break;
    }
}

// Space behind the arena: three layers of drifting stars with a little parallax, slow nebula clouds and the
// odd shooting star. It fades out while a boss is on screen, so the fight owns the stage, and comes back after.
// Uses its own random generator: the game's sequence (and so the Daily Rift) must not change.
void Game::drawSpace() {
    struct Star { float x, y, depth, tw, size; Color c; };
    static std::vector<Star> stars;
    static float lastT = 0, shootT = 4, shootAge = -1;
    static Vector2 shootP, shootV;
    static std::mt19937 sr(4242u);
    auto sf = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(sr); };
    if (stars.empty()) {
        static const Color tint[4] = {{255, 255, 255, 255}, {170, 200, 255, 255}, {255, 200, 230, 255}, {200, 255, 240, 255}};
        for (int i = 0; i < 260; i++) {
            float d = i < 160 ? 0.25f : (i < 230 ? 0.55f : 1.f);
            stars.push_back({sf(0, 1), sf(0, 1), d, sf(0, 2 * PI), d < 0.5f ? 1.2f : (d < 1 ? 1.7f : 2.4f), tint[(int)sf(0, 3.99f)]});
        }
    }
    float dt = clampf(t - lastT, 0, 0.1f);
    lastT = t;
    bool bossOn = (state == S_PLAY || state == S_UPGRADE) && boss.active && !boss.dying;
    spaceA += ((bossOn ? 0.f : 1.f) - spaceA) * std::min(1.f, dt * 1.2f);
    if (spaceA < 0.01f) return;
    float A = spaceA;
    Vector2 par = (state == S_TITLE ? V(sinf(t * 0.1f) * 200, cosf(t * 0.07f) * 120) : pl.p - V(VW / 2.f, VH / 2.f)) * -0.04f;

    BeginBlendMode(BLEND_ADDITIVE);
    // nebulae: big soft clouds drifting on slow orbits
    static const Color neb[3] = {{120, 40, 200, 255}, {200, 40, 130, 255}, {30, 80, 200, 255}};
    for (int k = 0; k < 3; k++) {
        float a = t * (0.013f + k * 0.006f) + k * 2.1f;
        Vector2 c = V(VW * (0.5f + 0.32f * cosf(a)), VH * (0.5f + 0.28f * sinf(a * 1.3f))) + par * 0.5f;
        float r = 330 + 70 * sinf(t * 0.05f + k);
        DrawCircleGradient(c, r, fadeC(neb[k], 0.14f * A), BLANK);
        DrawCircleGradient(c + V(r * 0.4f, -r * 0.2f), r * 0.6f, fadeC(neb[(k + 1) % 3], 0.09f * A), BLANK);
    }
    // stars: far ones drift slowly, near ones faster; each twinkles on its own phase
    for (auto &s : stars) {
        float x = fmodf(s.x * VW - t * 9 * s.depth + par.x * s.depth * 2 + VW * 4, (float)VW);
        float y = fmodf(s.y * VH + par.y * s.depth * 2 + VH * 4, (float)VH);
        float tw = 0.55f + 0.45f * sinf(t * (1.3f + s.depth * 2) + s.tw);
        float a = (0.25f + 0.55f * s.depth) * tw * A;
        DrawRectangleV(V(x - s.size / 2, y - s.size / 2), V(s.size, s.size), fadeC(s.c, a));
        if (s.depth >= 1 && tw > 0.9f) {  // the nearest, brightest ones get a little cross flare
            DrawRectangleV(V(x - 4, y - 0.5f), V(8, 1), fadeC(s.c, a * 0.5f));
            DrawRectangleV(V(x - 0.5f, y - 4), V(1, 8), fadeC(s.c, a * 0.5f));
        }
    }
    // a shooting star every several seconds
    shootT -= dt;
    if (shootT <= 0 && shootAge < 0) {
        shootP = V(sf(VW * 0.1f, VW * 0.9f), sf(-20, VH * 0.4f));
        shootV = dirv(sf(0.35f, 0.75f) + (sf(0, 1) < 0.5f ? 0 : PI - 1.1f)) * sf(700, 1000);
        shootAge = 0;
        shootT = sf(5, 11);
    }
    if (shootAge >= 0) {
        shootAge += dt;
        shootP += shootV * dt;
        float a = sinf(clampf(shootAge / 0.9f, 0, 1) * PI) * A;
        Vector2 tail = shootP - norm(shootV) * 120;
        DrawLineEx(tail, shootP, 2.5f, fadeC(C_CYAN, 0.25f * a));
        DrawLineEx(shootP - norm(shootV) * 50, shootP, 1.5f, fadeC(C_WHITE, 0.8f * a));
        if (shootAge > 0.9f) shootAge = -1;
    }
    EndBlendMode();
}

void Game::drawWorld() {
    drawSpace();
    BeginBlendMode(BLEND_ADDITIVE);
    grid.draw(overT > 0 ? Color{90, 70, 20, 255} : C_GRID);
    EndBlendMode();
    Color border = overT > 0 ? C_GOLD : mixC(C_CYAN, C_PINK, 0.5f + 0.5f * sinf(t * 0.6f));
    Vector2 cr[4] = {{AL, AT}, {AR, AT}, {AR, AB}, {AL, AB}};
    for (int i = 0; i < 4; i++) neonLine(cr[i], cr[(i + 1) % 4], fadeC(border, 0.8f), 2.5f);

    BeginBlendMode(BLEND_ADDITIVE);
    for (auto &s : shards) {
        float a = s.life < 2 ? s.life / 2 : 1;
        Vector2 d[4] = {{0, -5}, {3.5f, 0}, {0, 5}, {-3.5f, 0}};
        neonShape(s.p, d, 4, t * 3 + s.p.x, 1, fadeC(C_GREEN, a), 1.6f);
    }
    EndBlendMode();
    static const char *lt[4] = {"W", "S", "B", "+"};
    const Color pc[4] = {C_YELLOW, C_CYAN, C_ORANGE, C_GREEN};
    for (auto &k : pickups) {
        if (k.life < 3 && fmodf(k.life * 6, 1.f) < 0.5f) continue;
        float s = 17 + sinf(k.t * 6) * 2;
        neonShape(k.p, HEX, 6, k.t * 1.5f, s, pc[k.kind], 2.5f);
        DrawCircleV(k.p, s * 0.8f, fadeC(pc[k.kind], 0.15f));
        text(lt[k.kind], k.p.x, k.p.y - 12, 24, C_WHITE, 1);
    }
    for (auto &e : enemies) drawEnemy(e);
    drawBoss();

    BeginBlendMode(BLEND_ADDITIVE);
    for (auto &b : bullets) {
        Color c = b.over ? C_GOLD : C_CYAN;
        Vector2 tail = b.p - norm(b.v) * 18;
        DrawLineEx(tail, b.p, 7, fadeC(c, 0.35f));
        DrawLineEx(tail, b.p, 3, C_WHITE);
    }
    EndBlendMode();

    const ShipInfo &si = SHIPS[ship];
    for (auto &g : ghosts) neonShape(g.p, si.shape, si.n, g.ang, 1, fadeC(si.col, g.life * 2), 2);
    if (state != S_TITLE && pl.alive && !(pl.invuln > 0 && pl.dashT <= 0 && fmodf(t * 12, 1.f) < 0.4f)) {
        Color c = overT > 0 ? C_GOLD : si.col;
        neonShape(pl.p, si.shape, si.n, pl.ang, 1, c, 2.8f);
        DrawCircleV(pl.p, 3, C_WHITE);
        if (pl.shield > 0) neonShape(pl.p, HEX, 6, t * 2, 30 + sinf(t * 6) * 2, fadeC(C_CYAN, 0.8f), 2);
    }

    for (auto &b : ebullets) {
        DrawCircleV(b.p, b.r + 4, fadeC(b.c, 0.25f));
        DrawCircleV(b.p, b.r, b.c);
        DrawCircleV(b.p, b.r * 0.5f, C_WHITE);
    }

    BeginBlendMode(BLEND_ADDITIVE);
    for (auto &p : parts) {
        float k = p.life / p.max;
        Vector2 tail = p.p - p.v * 0.035f;
        if (len2(tail - p.p) < 4) tail = p.p - norm(p.v) * 2;
        DrawLineEx(tail, p.p, std::max(1.f, p.size * k), fadeC(p.c, k));
    }
    for (auto &r : rings) {
        float k = 1 - r.life / r.max;
        float rad = lerpf(r.r0, r.r1, 1 - (1 - k) * (1 - k));
        DrawRing(r.p, std::max(0.f, rad - r.w * (1 - k)), rad, 0, 360, 64, fadeC(r.c, 1 - k));
    }
    EndBlendMode();
    for (auto &p : popups) {
        float k = p.life / p.max;
        text(p.s, p.p.x, p.p.y, p.size, fadeC(p.c, std::min(1.f, k * 2)), 1);
    }
}

void Game::drawShipIcon(Vector2 c, Color col) { neonShape(c, SHIPS[ship].shape, SHIPS[ship].n, -PI / 2, 0.6f, col, 2); }

// ---------------------------------------------------------------- medals
void Game::medal(int m) {
    if (prof.has(m)) return;
    prof.medals |= 1u << m;
    prof.save();
    medalQ.push_back(m);
    runMedals.push_back(m);
}

// A card under the top of the screen for each new medal, one after another.
void Game::drawMedalToast() {
    if (medalQ.empty()) return;
    int m = medalQ.front();
    float a = clampf(std::min(medalT, 3.6f - medalT) / 0.25f, 0, 1);
    int opens = -1;
    for (int s = 0; s < numShips(); s++) if (SHIPS[s].unlockMedal == m) opens = s;
    // top left, under the score: the wave and boss banners own the centre
    float w = 400, h = opens >= 0 ? 106 : 80, x = 34 - (1 - a) * 30, y = 146;
    DrawRectangleRec({x, y, w, h}, fadeC({10, 8, 24, 255}, 0.88f * a));
    DrawRectangleLinesEx({x, y, w, h}, 2, fadeC(C_GOLD, a));
    neonShape(V(x + 44, y + 40), HEX, 6, t, 18, fadeC(C_GOLD, a), 2);
    text("MEDAL", x + 84, y + 12, 15, fadeC(C_GOLD, 0.8f * a));
    text(MEDALS[m].name, x + 84, y + 30, 26, fadeC(C_WHITE, a));
    text(MEDALS[m].desc, x + 84, y + 58, 16, fadeC(C_WHITE, 0.6f * a));
    if (opens >= 0) text(std::string("New ship in the hangar: ") + SHIPS[opens].name, x + 84, y + 80, 17, fadeC(SHIPS[opens].col, a));
}

void Game::drawHUD() {
    text(std::to_string(score), 40, 30, 44, C_WHITE);
    Color mc = mult >= 10 ? C_YELLOW : mult >= 5 ? C_PINK : C_CYAN;
    text("x" + std::to_string(mult), 42, 78, 30, mc);
    if (comboT > 0) DrawRectangleRec({90, 92, 110 * comboT / 2.6f, 5}, mc);
    text("Best " + std::to_string(best()), 42, 112, 18, fadeC(C_WHITE, 0.55f));

    text("WAVE " + std::to_string(std::max(1, wave)), AR - 18, 30, 30, C_PINK, 2);
    for (int i = 0; i < pl.lives; i++) drawShipIcon(V(AR - 30 - i * 26.f, 82), SHIPS[ship].col);
    for (int i = 0; i < pl.bombs; i++) {
        Vector2 c = V(AR - 30 - i * 24.f, 112);
        neonCircle(c, 8, C_ORANGE, 2);
        DrawCircleV(c, 3, C_ORANGE);
    }

    text(D().name, AR - 18, 128, 15, fadeC(D().col, 0.85f), 2);
    drawMedalToast();

    text("POWER", 42, AB - 52, 16, fadeC(C_WHITE, 0.6f));
    for (int i = 0; i < 5; i++) {
        Rectangle r = {104 + i * 20.f, AB - 50, 14, 14};
        if (i < pl.wlevel) DrawRectangleRec(r, C_YELLOW);
        else DrawRectangleLinesEx(r, 1.5f, fadeC(C_YELLOW, 0.4f));
    }
    if (pl.shield > 0) text("SHIELD", 42, AB - 30, 16, C_CYAN);

    float bw = 340, bx = VW / 2.f - bw / 2, by = AB - 34;
    Color oc = overT > 0 ? C_GOLD : (over >= 1 ? mixC(C_GOLD, C_WHITE, 0.5f + 0.5f * sinf(t * 10)) : C_GREEN);
    DrawRectangleLinesEx({bx, by, bw, 12}, 1.5f, fadeC(oc, 0.6f));
    float fill = overT > 0 ? overT / 7 : over;
    DrawRectangleRec({bx + 2, by + 2, (bw - 4) * fill, 8}, oc);
    std::string ol = overT > 0 ? "OVERDRIVE" : (over >= 1 ? (touchUI ? "OVERDRIVE READY" : "OVERDRIVE READY  [F]") : "OVERDRIVE");
    text(ol, VW / 2.f, by - 24, 18, oc, 1);

    float dk = pl.dashCD > 0 ? 1 - pl.dashCD / st.dashCD : 1;
    if (!touchUI) DrawRing(mouse, 15, 17.5f, -90, -90 + 360 * dk, 32, fadeC(dk >= 1 ? C_CYAN : C_WHITE, dk >= 1 ? 0.9f : 0.5f));

    if (boss.active) {
        float w = 520, x = VW / 2.f - w / 2, y = 36;
        const BossInfo &bi = BOSSES[boss.kind];
        int mk = boss.tier / B_COUNT + 1;
        Color bc = bi.col;
        text(std::string(bi.name) + (mk > 1 ? "  MK " + std::to_string(mk) : ""), VW / 2.f, y - 4, 20, bc, 1);
        DrawRectangleLinesEx({x, y + 22, w, 14}, 1.5f, fadeC(bc, 0.7f));
        DrawRectangleRec({x + 2, y + 24, (w - 4) * clampf(boss.health(), 0, 1), 10}, bc);
        if (boss.kind == B_PRISM && boss.vent > 0 && !boss.dying)
            text("VENTING: FULL DAMAGE", VW / 2.f, y + 42, 16, fmodf(t * 4, 1.f) < 0.5f ? C_YELLOW : C_WHITE, 1);
    }
    if (banner > 0 && !bannerText.empty()) {
        float a = std::min(1.f, banner * 2);
        float sc = 1 + std::max(0.f, banner - 1.6f) * 0.4f;
        Color bc = bannerText == "WARNING" ? (fmodf(t * 4, 1.f) < 0.5f ? C_PINK : C_ORANGE) : C_WHITE;
        text(bannerText, VW / 2.f, VH / 2.f - 150, 72 * sc, fadeC(bc, a), 1);
        if (!bannerSub.empty()) text(bannerSub, VW / 2.f, VH / 2.f - 72, 24, fadeC(C_CYAN, a), 1);
    }
}

void Game::drawCrosshair() {
    Color c = fadeC(C_WHITE, 0.9f);
    DrawRing(mouse, 9, 10.5f, 0, 360, 24, c);
    for (int i = 0; i < 4; i++) {
        Vector2 d = dirv(i * PI / 2);
        DrawLineEx(mouse + d * 5, mouse + d * 13, 2, c);
    }
}

void Game::dim(float a) { DrawRectangle(0, 0, VW, VH, fadeC(C_BG, a)); }

Rectangle Game::cardRect(int i) { return {VW / 2.f - 490 + i * 340.f, 210, 300, 330}; }

void Game::drawUpgrade() {
    dim(0.72f);
    text("CHOOSE AN UPGRADE", VW / 2.f, 110, 54, C_WHITE, 1);
    text(touchUI ? "Tap a card" : "Click a card, or press 1, 2 or 3", VW / 2.f, 170, 20, fadeC(C_CYAN, 0.8f), 1);
    for (int i = 0; i < 3; i++) {
        const UpgInfo &u = UPG[cards[i]];
        Rectangle r = cardRect(i);
        bool sel = i == cardSel;
        float lift = sel ? -10 : 0;
        r.y += lift;
        DrawRectangleRec(r, fadeC(C_BG, 0.9f));
        DrawRectangleRec(r, fadeC(u.col, sel ? 0.12f : 0.05f));
        DrawRectangleLinesEx(r, sel ? 3.f : 1.5f, fadeC(u.col, sel ? 1 : 0.5f));
        Vector2 c = V(r.x + r.width / 2, r.y + 90);
        neonShape(c, HEX, 6, t * (sel ? 1.5f : 0.4f), 44, u.col, 3);
        text(std::to_string(i + 1), c.x, c.y - 22, 40, C_WHITE, 1);
        text(u.name, c.x, r.y + 170, 30, u.col, 1);
        text(u.desc, c.x, r.y + 214, 18, fadeC(C_WHITE, 0.85f), 1);
        std::string lv = upgLv[cards[i]] > 0 ? "Level " + std::to_string(upgLv[cards[i]]) + " > " + std::to_string(upgLv[cards[i]] + 1) : "New";
        text(lv, c.x, r.y + 280, 18, fadeC(u.col, 0.8f), 1);
    }
}
