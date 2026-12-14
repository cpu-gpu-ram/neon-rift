// The four bosses. One arrives every five waves, in turn:
//   Warden  armour plates around a shielded core; spiral, ring, volley and summon patterns
//   Coil    a serpent that hunts, lunges in straight lines and constricts; break its nodes, then the head
//   Prism   a teleporting crystal with sweeping lasers and laser grids; takes full damage only while venting
//   Hive    a mothership behind a shield of drones that dive at you; lobs mortars that burst into rings
// After the fourth, the cycle repeats as MK 2, MK 3, ... with more health and faster attacks.
#include "audio.hpp"
#include "game.hpp"

const BossInfo BOSSES[B_COUNT] = {
    {"THE WARDEN", "The Warden approaches", "Armour plates shield its core. Break three to open it.", C_PINK},
    {"THE COIL", "The Coil is hunting", "Lunges and constricts. Break its glowing nodes, then hit the head.", C_GREEN},
    {"THE PRISM", "The Prism refracts in", "Sweeping lasers and laser grids. Takes full damage only while venting.", C_PURPLE},
    {"THE HIVE", "The Hive is swarming", "Drones shield it and dive at you. Mortars burst into rings.", C_ORANGE},
};

Vector2 Boss::segPos(int i) const {
    if (kind == B_COIL) return body[2 + 3 * i];
    return p + dirv(ang + i * PI / 3) * 92;
}

bool Boss::coreOpen() const {
    if (kind == B_WARDEN) return segsAlive() <= 3;
    if (kind == B_COIL) return segsAlive() == 0;
    return true;
}

float Boss::health() const {
    if (kind == B_WARDEN || kind == B_COIL) {
        float segs = 0;
        for (float h : segHp) segs += std::max(0.f, h);
        return (std::max(0.f, coreHp) + segs) / (coreMax + 6 * segMax);
    }
    return std::max(0.f, coreHp) / coreMax;
}

// distance from q to the ray starting at a in direction ang (infinite length)
static float rayDist(Vector2 q, Vector2 a, float ang) {
    Vector2 d = dirv(ang), w = q - a;
    float along = w.x * d.x + w.y * d.y;
    if (along < 0) return len(w);
    return fabsf(w.x * d.y - w.y * d.x);
}

// how far a ray from a (inside the arena) travels before it leaves the arena
static float toArenaEdge(Vector2 a, Vector2 d) {
    float tx = d.x > 1e-4f ? (AR - a.x) / d.x : d.x < -1e-4f ? (AL - a.x) / d.x : 1e9f;
    float ty = d.y > 1e-4f ? (AB - a.y) / d.y : d.y < -1e-4f ? (AT - a.y) / d.y : 1e9f;
    return std::max(0.f, std::min(tx, ty));
}

static void coilChain(Boss &b) {
    for (int i = 1; i < Boss::BODY; i++) {
        float sp = i == 1 ? 30.f : 24.f;
        Vector2 d = b.body[i] - b.body[i - 1];
        float l = len(d);
        if (l > sp) b.body[i] = b.body[i - 1] + d * (sp / l);
    }
}

void Game::startBoss() {
    boss = Boss();
    Boss &b = boss;
    b.active = true;
    b.tier = wave / 5 - 1;
    b.kind = b.tier % B_COUNT;
    b.p = V(VW / 2.f, -140);
    b.enter = 2.2f;
    b.patT = 3.0f;
    b.fireT = 1.0f;
    float k = 1 + 0.5f * b.tier;
    switch (b.kind) {
        case B_WARDEN:
            b.segMax = 40 * k;
            b.coreMax = 170 * k;
            break;
        case B_COIL:
            b.segMax = 34 * k;
            b.coreMax = 150 * k;
            for (int i = 0; i < Boss::BODY; i++) b.body[i] = V(VW / 2.f, -140 - i * 24.f);
            b.patT = 5.0f;
            break;
        case B_PRISM:
            b.coreMax = 200 * k;
            b.patT = 3.8f;
            break;
        case B_HIVE:
            b.coreMax = 260 * k;
            for (int i = 0; i < 8; i++) b.drones.push_back({b.p, V(0, 0), 2.f + b.tier * 0.5f, i * 2 * PI / 8, 0, 0});
            b.patT = 2.5f;
            break;
    }
    if (b.kind == B_WARDEN || b.kind == B_COIL)
        for (float &h : b.segHp) h = b.segMax;
    b.coreHp = b.coreMax;
}

void Game::killBoss() {
    Boss &b = boss;
    b.active = false;
    bossKills++;
    prof.bossesBeaten |= 1u << b.kind;
    prof.save();
    if (b.kind == B_WARDEN) medal(M_WARDEN);
    if (!daily && diff >= 2) medal(M_HARD_BOSS);
    if (prof.bossesBeaten == (1u << B_COUNT) - 1) medal(M_ALL_BOSSES);
    Color col = BOSSES[b.kind].col;
    explode(b.p, col, 300, 900, 1.6f);
    explode(b.p, C_CYAN, 200, 700, 1.4f);
    for (int i = 0; i < 3; i++) ring(b.p, 10, 500 + i * 250.f, 0.8f + i * 0.3f, i == 1 ? C_CYAN : col, 6);
    grid.impulse(b.p, 2500, 900);
    long long bonus = pts(5000LL * (b.tier + 1));
    score += bonus;
    std::string name = BOSSES[b.kind].name + 4;  // drop "THE "
    popup(b.p, name + " DOWN +" + std::to_string(bonus), C_YELLOW, 40, 2.2f);
    for (int i = 0; i < 30; i++) shards.push_back({b.p, dirv(frand(0, 2 * PI)) * frand(100, 500), 9});
    pickups.push_back({b.p, V(0, 60), 0, 12, 0});
    shake = 34; aberr = 0.028f; flash = 0.7f; timeScale = 0.25f; freezeT = 0.12f;
    ebullets.clear();
    snd.bigboom.play(1.0f, 0.8f);
}

void Game::updateBoss(float dt) {
    Boss &b = boss;
    if (!b.active) return;
    b.t += dt;
    b.flash -= dt;
    for (float &f : b.segFlash) f -= dt;
    if (b.dying) {
        b.dieT -= dt;
        b.boomT -= dt;
        b.ang += dt * 3;
        if (b.boomT <= 0) {
            b.boomT = 0.09f;
            Vector2 q = b.kind == B_COIL ? b.body[irand(0, Boss::BODY - 1)] : b.p + dirv(frand(0, 2 * PI)) * frand(0, 110);
            explode(q, chance(0.5f) ? BOSSES[b.kind].col : C_ORANGE, 40, 380, 0.9f);
            ring(q, 5, 90, 0.4f, C_WHITE, 3);
            grid.impulse(q, 500, 200);
            snd.explode.play(0.8f, frand(0.6f, 0.9f));
            shake = std::max(shake, 10.f);
        }
        if (b.dieT <= 0) killBoss();
        return;
    }
    if (b.enter > 0) {
        b.enter -= dt;
        float k = 1 - clampf(b.enter / 2.2f, 0, 1);
        float y = lerpf(-140, b.kind == B_HIVE ? 200.f : 240.f, 1 - (1 - k) * (1 - k));
        b.p.y = y;
        b.ang += dt * 0.8f;
        if (b.kind == B_COIL) {
            b.body[0] = b.p;
            coilChain(b);
        }
        if (b.kind == B_HIVE)
            for (auto &d : b.drones) { d.a += dt * 1.4f; d.p = b.p + dirv(d.a) * 120; }
        return;
    }
    switch (b.kind) {
        case B_WARDEN: bossWarden(dt); break;
        case B_COIL: bossCoil(dt); break;
        case B_PRISM: bossPrism(dt); break;
        case B_HIVE: bossHive(dt); break;
    }
}

// ------------------------------------------------------------------ Warden
void Game::bossWarden(float dt) {
    Boss &b = boss;
    float hpFrac = b.coreHp / b.coreMax;
    bool enrage = hpFrac < 0.4f;
    Vector2 target = V(VW / 2.f + sinf(b.t * 0.4f) * 360, 240 + sinf(b.t * 0.7f) * 100);
    b.p += (target - b.p) * std::min(1.f, dt * 1.2f);
    b.ang += dt * (0.5f + (enrage ? 0.5f : 0));
    float rate = 1 + 0.15f * b.tier + (enrage ? 0.4f : 0);
    b.patT -= dt;
    b.fireT -= dt * rate;
    Vector2 toP = norm(pl.p - b.p);
    switch (b.pattern) {
        case 0:  // spiral arms
            if (b.fireT <= 0) {
                b.fireT = 0.085f;
                int arms = 3 + std::min(b.tier, 3);
                for (int a = 0; a < arms; a++) {
                    Vector2 d = dirv(b.spiralA + a * 2 * PI / arms);
                    fireE(b.p + d * 50, d * (190 + 20.f * b.tier), 6, C_PINK);
                }
                b.spiralA += 0.2f;
                if (irand(0, 2) == 0) snd.eshot.play(0.35f, 1.3f);
            }
            break;
        case 1:  // rings
            if (b.fireT <= 0) {
                b.fireT = 0.85f;
                int n = 20 + 4 * b.tier;
                float off = frand(0, 2 * PI);
                for (int i = 0; i < n; i++) {
                    Vector2 d = dirv(off + i * 2 * PI / n);
                    fireE(b.p + d * 50, d * 165, 7, C_CYAN);
                }
                snd.eshot.play(0.7f, 0.7f);
                ring(b.p, 40, 120, 0.3f, C_CYAN, 3);
            }
            break;
        case 2:  // aimed volleys from armour plates
            if (b.fireT <= 0) {
                b.fireT = 0.55f;
                for (int i = 0; i < 6; i++)
                    if (b.segHp[i] > 0) {
                        Vector2 sp = b.segPos(i);
                        fireE(sp, norm(pl.p - sp) * 250, 6, C_ORANGE);
                    }
                if (b.coreOpen())
                    for (int k = -1; k <= 1; k++) fireE(b.p, dirv(angOf(toP) + k * 0.2f) * 280, 7, C_PINK);
                snd.eshot.play(0.6f);
            }
            break;
        case 3:  // summon
            if (!b.summoned) {
                b.summoned = true;
                for (int i = 0; i < 3 + std::min(b.tier, 5); i++)
                    enemies.push_back(makeEnemy(E_SEEKER, b.p + dirv(i * 2 * PI / (3 + std::min(b.tier, 5))) * 140, 0.5f));
                ring(b.p, 50, 200, 0.5f, C_PINK, 4);
                snd.spawn.play(0.9f, 0.7f);
            }
            if (b.fireT <= 0) {
                b.fireT = 1.1f;
                for (int i = 0; i < 12; i++) fireE(b.p, dirv(i * PI / 6 + b.t) * 120, 8, C_PURPLE);
            }
            break;
    }
    if (b.patT <= 0) {
        b.pattern = (b.pattern + 1) % 4;
        static const float durs[4] = {3.2f, 3.0f, 3.5f, 2.2f};
        b.patT = durs[b.pattern];
        b.fireT = 0.6f;
        b.summoned = false;
    }
    if (pl.alive) {
        if (dist(pl.p, b.p) < 52) hitPlayer();
        for (int i = 0; i < 6; i++)
            if (b.segHp[i] > 0 && dist(pl.p, b.segPos(i)) < 34) hitPlayer();
    }
}

// -------------------------------------------------------------------- Coil
void Game::bossCoil(float dt) {
    Boss &b = boss;
    int lost = 6 - b.segsAlive();
    bool enrage = b.coreOpen() && b.coreHp / b.coreMax < 0.5f;
    float speedK = 1 + 0.06f * lost + 0.03f * std::min(b.tier, 8) + (enrage ? 0.2f : 0);  // MK 2+ was too fast to dodge
    b.patT -= dt;
    b.fireT -= dt * (1 + 0.12f * std::min(b.tier, 8));
    Vector2 head = b.body[0];
    float want = b.heading, spd = 0, turn = 2.4f;
    switch (b.pattern) {
        case 0: {  // hunt: weave toward the player, nodes fire to both sides
            want = angOf(pl.p - head) + sinf(b.t * 3) * 0.6f;
            spd = 230 * speedK;
            if (b.fireT <= 0) {
                b.fireT = 1.1f;
                for (int i = 0; i < 6; i++) {
                    if (b.segHp[i] <= 0) continue;
                    int s = 2 + 3 * i;
                    Vector2 d = norm(b.body[s - 1] - b.body[s + 1]), side = V(-d.y, d.x);
                    fireE(b.body[s], side * 170, 6, C_GREEN);
                    fireE(b.body[s], side * -170, 6, C_GREEN);
                }
                snd.eshot.play(0.5f, 0.8f);
            }
        } break;
        case 1: {  // lunge: slow down and aim (the telegraph line shows where), then dash in a straight line
            if (b.windup > 0) {
                b.windup -= dt;
                want = angOf(pl.p - head);
                spd = 40;
                turn = 5;
                if (b.windup <= 0) {
                    b.lungeT = 0.75f;
                    b.lungeDir = dirv(b.heading);
                    snd.dash.play(0.9f, 0.6f);
                    grid.impulse(head, 900, 250);
                }
            } else if (b.lungeT > 0) {
                b.lungeT -= dt;
                spd = 820 * (0.8f + 0.2f * speedK);
                turn = 0;
                if (b.fireT <= 0) {  // a trail of slow bullets left behind
                    b.fireT = 0.07f;
                    Vector2 side = V(-b.lungeDir.y, b.lungeDir.x);
                    fireE(head, side * (chance(0.5f) ? 60.f : -60.f), 5, C_GREEN);
                }
                if (b.lungeT <= 0) b.windup = 0.9f / speedK;
            }
        } break;
        case 2: {  // constrict: circle the player and tighten, nodes fire inward
            float r = 170 + std::max(0.f, b.patT) * 45;
            Vector2 target = pl.p + dirv(angOf(head - pl.p) + 1.2f) * r;
            want = angOf(target - head);
            spd = 300 * speedK;
            turn = 4;
            if (b.fireT <= 0) {
                b.fireT = 0.7f;
                for (int i = 0; i < 6; i++)
                    if (b.segHp[i] > 0) fireE(b.segPos(i), norm(pl.p - b.segPos(i)) * 200, 6, C_GREEN);
                snd.eshot.play(0.5f);
            }
        } break;
    }
    b.heading += clampf(angDiff(b.heading, want), -turn * dt, turn * dt);
    head += dirv(b.heading) * spd * dt;
    // bounce off the arena walls
    if (head.x < AL + 30) { head.x = AL + 30; b.heading = PI - b.heading; }
    if (head.x > AR - 30) { head.x = AR - 30; b.heading = PI - b.heading; }
    if (head.y < AT + 30) { head.y = AT + 30; b.heading = -b.heading; }
    if (head.y > AB - 30) { head.y = AB - 30; b.heading = -b.heading; }
    if (b.lungeT > 0) b.lungeDir = dirv(b.heading);
    b.body[0] = head;
    b.p = head;
    coilChain(b);
    b.ang += dt * 2;
    if (b.patT <= 0) {
        b.pattern = (b.pattern + 1) % 3;
        static const float durs[3] = {5.0f, 3.6f, 4.5f};
        b.patT = durs[b.pattern];
        b.fireT = 0.5f;
        if (b.pattern == 1) { b.windup = 0.9f; b.lungeT = 0; }
    }
    if (pl.alive)
        for (int i = 0; i < Boss::BODY; i++)
            if (dist(pl.p, b.body[i]) < (i == 0 ? 30.f : 18.f) + 8) { hitPlayer(); break; }
}

// ------------------------------------------------------------------- Prism
// Attack order: sweep, vent, blink, lattice, vent, and again.
static const int PRISM_SEQ[5] = {0, 3, 1, 2, 3};

void Game::bossPrism(float dt) {
    Boss &b = boss;
    bool enrage = b.coreHp / b.coreMax < 0.4f;
    float rate = 1 + 0.12f * std::min(b.tier, 8) + (enrage ? 0.3f : 0);
    int act = PRISM_SEQ[b.pattern % 5];
    b.patT -= dt;
    b.fireT -= dt;
    b.vent = act == 3 ? b.patT : 0;
    b.ang += dt * (act == 3 ? 0.25f : act == 0 ? 0.55f * rate : 1.0f);

    // beams: a warning line first, then the live beam
    for (auto &bm : b.beams) {
        if (bm.spin) bm.a = b.p;
        if (bm.warn > 0) {
            bm.warn -= dt;
            if (bm.warn <= 0) {
                snd.bomb.play(0.25f, 2.2f);
                shake = std::max(shake, 4.f);
            }
        } else bm.life -= dt;
    }
    b.beams.erase(std::remove_if(b.beams.begin(), b.beams.end(), [](const Boss::Beam &bm) { return bm.warn <= 0 && bm.life <= 0; }),
                  b.beams.end());
    if (pl.alive)
        for (auto &bm : b.beams)
            if (bm.warn <= 0 && rayDist(pl.p, bm.a, bm.spin ? b.ang + bm.ang : bm.ang) < bm.w * 0.5f + 6) { hitPlayer(); break; }

    if (act != 1) {  // drift; blinking moves it instead
        Vector2 target = act == 0 ? V(VW / 2.f, VH / 2.f - 20) : V(VW / 2.f + sinf(b.t * 0.3f) * VW * 0.2f, 230 + sinf(b.t * 0.5f) * 60);
        b.p += (target - b.p) * std::min(1.f, dt * 1.0f);
    }
    switch (act) {
        case 0:  // sweep: three beams from the vertices turn with the crystal
            if (!b.summoned) {
                b.summoned = true;
                int n = enrage || b.tier >= B_COUNT ? 4 : 3;
                for (int k = 0; k < n; k++) b.beams.push_back({b.p, k * 2 * PI / n, 1.1f, 2.7f, 18, true});
                snd.alarm.play(0.35f, 1.6f);
            }
            break;
        case 1:  // blink: teleport three times; each arrival fires a ring
            if (!b.summoned) {
                b.summoned = true;
                b.blinks = 3 + (enrage ? 1 : 0);
                b.blinkTo = farPoint(240);
                b.blinkT = 0.75f / rate;
            }
            b.blinkT -= dt;
            if (b.blinks > 0 && b.blinkT <= 0) {
                explode(b.p, C_PURPLE, 30, 300, 0.5f);
                b.p = b.blinkTo;
                int n = 16 + 3 * std::min(b.tier, 6);
                float off = frand(0, 2 * PI);
                for (int i = 0; i < n; i++) fireE(b.p, dirv(off + i * 2 * PI / n) * 165, 7, C_PURPLE);
                ring(b.p, 10, 160, 0.35f, C_PURPLE, 4);
                grid.impulse(b.p, 1200, 280);
                snd.eshot.play(0.8f, 0.6f);
                b.blinks--;
                b.blinkTo = farPoint(240);
                b.blinkT = 0.75f / rate;
            }
            break;
        case 2:  // lattice: a grid of laser lines lights up; stand in a gap before it fires
            if (b.fireT <= 0) {
                b.fireT = 2.2f;
                int nx = 3 + (enrage ? 1 : 0), ny = 2;
                float w = AR - AL, h = AB - AT;
                for (int i = 0; i < nx; i++) {
                    float x = AL + (i + frand(0.25f, 0.75f)) * w / nx;
                    b.beams.push_back({V(x, AT), PI / 2, 1.2f / rate + 0.25f, 0.6f, 14, false});
                }
                for (int i = 0; i < ny; i++) {
                    float y = AT + (i + frand(0.25f, 0.75f)) * h / ny;
                    b.beams.push_back({V(AL, y), 0, 1.2f / rate + 0.25f, 0.6f, 14, false});
                }
                snd.alarm.play(0.3f, 2.0f);
            }
            break;
        case 3:  // vent: no attacks, the core is exposed
            break;
    }
    if (b.patT <= 0) {
        b.pattern = (b.pattern + 1) % 5;
        int next = PRISM_SEQ[b.pattern];
        static const float durs[4] = {3.8f, 3.4f, 4.6f, 2.4f};
        b.patT = durs[next];
        b.fireT = 0;
        b.summoned = false;
        if (next == 3) {
            b.beams.clear();
            popup(b.p + V(0, -70), "VENTING", C_YELLOW, 24, 1.0f);
            snd.shield.play(0.6f, 0.6f);
        }
    }
    if (pl.alive && dist(pl.p, b.p) < 44) hitPlayer();
}

// -------------------------------------------------------------------- Hive
void Game::bossHive(float dt) {
    Boss &b = boss;
    bool enrage = b.coreHp / b.coreMax < 0.4f;
    float rate = 1 + 0.12f * std::min(b.tier, 8) + (enrage ? 0.35f : 0);
    Vector2 target = V(VW / 2.f + sinf(b.t * 0.25f) * VW * 0.28f, 200 + sinf(b.t * 0.5f) * 60);
    b.p += (target - b.p) * std::min(1.f, dt * 0.6f);
    b.ang += dt * 0.3f;
    b.patT -= dt;
    b.fireT -= dt * rate;
    int maxDrones = 12 + 2 * std::min(b.tier / B_COUNT, 3);

    for (size_t i = 0; i < b.drones.size(); i++) {
        auto &d = b.drones[i];
        d.t += dt;
        if (d.mode == 0) {  // orbit in two rings
            d.a += dt * (i % 2 ? -1.1f : 1.3f);
            Vector2 want = b.p + dirv(d.a) * (i % 2 ? 150.f : 112.f);
            d.v = (want - d.p) * 6;
            d.p += d.v * dt;
        } else {  // launched: homes for a moment, then flies straight
            if (d.t < 0.6f) d.v += norm(pl.p - d.p) * 900 * dt;
            float sp = len(d.v);
            if (sp > 430) d.v = d.v * (430 / sp);
            d.p += d.v * dt;
            if (d.p.x < AL - 40 || d.p.x > AR + 40 || d.p.y < AT - 40 || d.p.y > AB + 40) d.hp = 0;
        }
        if (pl.alive && d.hp > 0 && dist(pl.p, d.p) < 20) {
            hitPlayer();
            d.hp = 0;
            explode(d.p, C_YELLOW, 20, 250, 0.4f);
        }
    }
    b.drones.erase(std::remove_if(b.drones.begin(), b.drones.end(), [](const Boss::Drone &d) { return d.hp <= 0; }), b.drones.end());

    for (auto &m : b.mortars) {
        m.t += dt;
        if (m.t >= m.dur) {
            int n = 10 + 2 * std::min(b.tier, 6);
            float off = frand(0, 2 * PI);
            for (int i = 0; i < n; i++) fireE(m.to, dirv(off + i * 2 * PI / n) * 150, 7, C_ORANGE);
            explode(m.to, C_ORANGE, 40, 300, 0.6f);
            ring(m.to, 10, 120, 0.35f, C_ORANGE, 4);
            grid.impulse(m.to, 1100, 240);
            snd.explode.play(0.6f, 1.2f);
            shake = std::max(shake, 6.f);
            if (pl.alive && dist(pl.p, m.to) < 50) hitPlayer();
        }
    }
    b.mortars.erase(std::remove_if(b.mortars.begin(), b.mortars.end(), [](const Boss::Mortar &m) { return m.t >= m.dur; }), b.mortars.end());

    switch (b.pattern) {
        case 0:  // swarm: build the drone shield back up
            if (b.fireT <= 0 && (int)b.drones.size() < maxDrones) {
                b.fireT = 0.22f;
                float a = frand(0, 2 * PI);
                b.drones.push_back({b.p, V(0, 0), 2.f + b.tier * 0.5f, a, 0, 0});
                snd.spawn.play(0.35f, 1.4f);
            }
            break;
        case 1:  // release: drones peel off and dive at the player
            if (b.fireT <= 0) {
                b.fireT = 0.38f;
                int best = -1;
                float bd = 1e9f;
                for (size_t i = 0; i < b.drones.size(); i++)
                    if (b.drones[i].mode == 0) {
                        float d2 = dist2(b.drones[i].p, pl.p);
                        if (d2 < bd) { bd = d2; best = (int)i; }
                    }
                if (best >= 0) {
                    auto &d = b.drones[best];
                    d.mode = 1;
                    d.t = 0;
                    d.v = norm(pl.p - d.p) * 260;
                    snd.dash.play(0.3f, 1.6f);
                }
            }
            break;
        case 2:  // mortar: shells arc toward where the player is standing
            if (b.fireT <= 0) {
                b.fireT = 1.0f;
                int n = enrage ? 2 : 1;
                for (int k = 0; k < n; k++) {
                    Vector2 to = pl.p + V(frand(-70, 70), frand(-70, 70));
                    to.x = clampf(to.x, AL + 20, AR - 20);
                    to.y = clampf(to.y, AT + 20, AB - 20);
                    b.mortars.push_back({b.p, to, 0, 1.25f});
                }
                snd.eshot.play(0.7f, 0.5f);
            }
            break;
    }
    if (b.patT <= 0) {
        b.pattern = (b.pattern + 1) % 3;
        static const float durs[3] = {2.5f, 3.5f, 4.0f};
        b.patT = durs[b.pattern];
        b.fireT = 0.3f;
    }
    if (pl.alive && dist(pl.p, b.p) < 66) hitPlayer();
}

// ------------------------------------------------------------- bullets, bomb
bool Game::bulletVsBoss(Bullet &bu) {
    Boss &b = boss;
    if (!b.active || b.dying || b.enter > 0) return false;
    auto startDying = [&]() {
        b.dying = true;
        b.dieT = 2.2f;
        ebullets.clear();
        b.beams.clear();
        b.mortars.clear();
        for (auto &d : b.drones) explode(d.p, C_YELLOW, 15, 250, 0.4f);
        b.drones.clear();
        for (int i = (int)enemies.size() - 1; i >= 0; i--) enemies[i].dead = true;
        snd.alarm.play(0.5f, 1.5f);
    };
    auto damageCore = [&](float dmg, Color c) {
        b.coreHp -= dmg;
        b.flash = 0.06f;
        shotsHit++;
        addP(bu.p, norm(bu.v) * -220, c, 0.25f, 2);
        snd.hit.play(0.25f, frand(1.0f, 1.2f));
        if (b.coreHp <= 0) startDying();
    };
    auto deflect = [&]() {
        addP(bu.p, norm(bu.v) * -300 + V(frand(-80, 80), frand(-80, 80)), C_CYAN, 0.3f, 2);
        snd.deflect.play(0.3f, frand(0.9f, 1.2f));
    };

    // armour plates (Warden) and body nodes (Coil)
    if (b.kind == B_WARDEN || b.kind == B_COIL) {
        float sr = b.segRadius();
        for (int i = 0; i < 6; i++) {
            if (b.segHp[i] <= 0) continue;
            Vector2 sp = b.segPos(i);
            if (dist2(bu.p, sp) < (sr + bu.r) * (sr + bu.r)) {
                b.segHp[i] -= bu.dmg;
                b.segFlash[i] = 0.06f;
                shotsHit++;
                Color c = b.kind == B_COIL ? C_GREEN : C_ORANGE;
                addP(bu.p, norm(bu.v) * -200, c, 0.25f, 2);
                if (b.segHp[i] <= 0) {
                    explode(sp, c, 70, 500, 1.0f);
                    ring(sp, 10, 160, 0.5f, c, 4);
                    grid.impulse(sp, 900, 260);
                    long long p = pts(500LL * mult);
                    score += p;
                    popup(sp, "+" + std::to_string(p), C_YELLOW, 26);
                    for (int k = 0; k < 6; k++) shards.push_back({sp, dirv(frand(0, 2 * PI)) * frand(80, 300), 9});
                    shake = std::max(shake, 14.f);
                    snd.explode.play(1, 0.7f);
                    if (b.kind == B_WARDEN && b.segsAlive() == 3) popup(b.p + V(0, -80), "CORE EXPOSED", C_PINK, 30, 1.6f);
                    if (b.kind == B_COIL && b.segsAlive() == 0) popup(b.p + V(0, -60), "HEAD EXPOSED", C_GREEN, 30, 1.6f);
                } else snd.hit.play(0.25f, frand(0.8f, 1.0f));
                return true;
            }
        }
    }
    switch (b.kind) {
        case B_WARDEN:
            if (dist2(bu.p, b.p) < (48 + bu.r) * (48 + bu.r)) {
                if (b.coreOpen()) damageCore(bu.dmg, C_PINK);
                else deflect();
                return true;
            }
            break;
        case B_COIL:
            if (dist2(bu.p, b.body[0]) < (30 + bu.r) * (30 + bu.r)) {
                if (b.coreOpen()) damageCore(bu.dmg, C_GREEN);
                else deflect();
                return true;
            }
            for (int i = 1; i < Boss::BODY; i++)
                if (dist2(bu.p, b.body[i]) < (16 + bu.r) * (16 + bu.r)) { deflect(); return true; }
            break;
        case B_PRISM:
            if (dist2(bu.p, b.p) < (46 + bu.r) * (46 + bu.r)) {
                if (b.vent > 0) damageCore(bu.dmg, C_YELLOW);
                else {
                    damageCore(bu.dmg * 0.25f, C_PURPLE);  // the crystal shrugs off most of it
                    if (b.dying) return true;
                    deflect();
                }
                return true;
            }
            break;
        case B_HIVE:
            for (auto &d : b.drones) {
                if (d.hp <= 0 || dist2(bu.p, d.p) > (13 + bu.r) * (13 + bu.r)) continue;
                d.hp -= bu.dmg;
                shotsHit++;
                if (d.hp <= 0) {
                    explode(d.p, C_YELLOW, 20, 260, 0.45f);
                    long long p = pts(50LL * mult);
                    score += p;
                    popup(d.p, "+" + std::to_string(p), C_YELLOW, 18, 0.6f);
                    if (chance(0.4f)) shards.push_back({d.p, dirv(frand(0, 2 * PI)) * frand(60, 200), 9});
                    snd.explode.play(0.4f, 1.5f);
                } else snd.hit.play(0.2f, 1.4f);
                return true;
            }
            if (dist2(bu.p, b.p) < (64 + bu.r) * (64 + bu.r)) { damageCore(bu.dmg, C_ORANGE); return true; }
            break;
    }
    return false;
}

void Game::bombBoss() {
    Boss &b = boss;
    if (!b.active || b.dying || b.enter > 0) return;
    for (float &h : b.segHp) if (h > 0) h = std::max(1.f, h - 30);
    if (b.coreOpen()) b.coreHp = std::max(1.f, b.coreHp - 30);
    b.beams.clear();
    b.mortars.clear();
    for (auto &d : b.drones) explode(d.p, C_YELLOW, 15, 250, 0.4f);
    b.drones.clear();
}

// ------------------------------------------------------------------ drawing
void Game::drawBoss() {
    if (!boss.active) return;
    switch (boss.kind) {
        case B_WARDEN: drawWarden(); break;
        case B_COIL: drawCoil(); break;
        case B_PRISM: drawPrism(); break;
        case B_HIVE: drawHive(); break;
    }
}

void Game::drawWarden() {
    const Boss &b = boss;
    bool open = b.coreOpen();
    for (int i = 0; i < 6; i++) {
        float a = b.ang + i * PI / 3;
        if (b.segHp[i] > 0) {
            Color c = b.segFlash[i] > 0 ? C_WHITE : mixC(C_ORANGE, C_PINK, 1 - b.segHp[i] / b.segMax);
            Vector2 q[4] = {b.p + dirv(a - 0.36f) * 68, b.p + dirv(a - 0.28f) * 116, b.p + dirv(a + 0.28f) * 116, b.p + dirv(a + 0.36f) * 68};
            Vector2 rel[4];
            for (int k = 0; k < 4; k++) rel[k] = q[k] - b.p;
            neonShape(b.p, rel, 4, 0, 1, c, 3);
            neonLine(b.p + dirv(a) * 50, b.p + dirv(a) * 68, fadeC(c, 0.6f), 2);
            DrawCircleV(b.segPos(i), 5, c);
        } else {
            if (fmodf(t * 9 + i, 1.f) < 0.5f) addP(b.p + dirv(a) * 80, dirv(a + frand(-0.5f, 0.5f)) * 120, C_ORANGE, 0.25f, 2);
            neonLine(b.p + dirv(a) * 50, b.p + dirv(a) * 72, fadeC(C_ORANGE, 0.3f), 2);
        }
    }
    Color cc = b.flash > 0 ? C_WHITE : (b.dying ? mixC(C_PINK, C_WHITE, fmodf(t * 8, 1.f)) : C_PINK);
    neonShape(b.p, HEX, 6, -b.ang * 1.5f, 48, cc, 3.5f);
    neonShape(b.p, HEX, 6, b.ang * 2.2f, 28, fadeC(cc, 0.7f), 2.5f);
    DrawCircleV(b.p, 12 + sinf(t * 8) * 3, fadeC(open ? C_WHITE : C_PINK, 0.9f));
    if (!open && b.enter <= 0) {
        float a0 = t * 120;
        for (int s = 0; s < 8; s++) DrawRing(b.p, 57, 60, a0 + s * 45, a0 + s * 45 + 28, 8, fadeC(C_CYAN, 0.75f));
    }
}

void Game::drawCoil() {
    const Boss &b = boss;
    bool open = b.coreOpen();
    Color base = b.dying ? mixC(C_GREEN, C_WHITE, fmodf(t * 8, 1.f)) : C_GREEN;
    // lunge telegraph
    if (!b.dying && b.enter <= 0 && b.pattern == 1 && b.windup > 0 && fmodf(t * 10, 1.f) < 0.6f) {
        Vector2 d = dirv(b.heading);
        for (int k = 0; k < 14; k++) neonLine(b.body[0] + d * (40 + k * 50.f), b.body[0] + d * (65 + k * 50.f), fadeC(C_GREEN, 0.55f), 2);
    }
    for (int i = Boss::BODY - 1; i >= 1; i--) {
        neonLine(b.body[i], b.body[i - 1], fadeC(base, 0.45f), 2);
        float r = 16 - i * 0.35f;
        DrawCircleV(b.body[i], r, fadeC(C_BG, 0.85f));
        neonCircle(b.body[i], r, fadeC(base, 0.8f), 2);
    }
    for (int i = 0; i < 6; i++) {
        Vector2 q = b.segPos(i);
        if (b.segHp[i] > 0) {
            Color c = b.segFlash[i] > 0 ? C_WHITE : mixC(C_GREEN, C_YELLOW, 1 - b.segHp[i] / b.segMax);
            DrawCircleV(q, 10 + sinf(t * 6 + i) * 2, fadeC(c, 0.6f));
            neonShape(q, DIAMOND, 4, b.ang + i, 22, c, 2.5f);
        } else neonShape(q, DIAMOND, 4, 0, 12, fadeC(C_GREEN, 0.25f), 1.5f);
    }
    Color hc = b.flash > 0 ? C_WHITE : (open ? C_PINK : base);
    neonShape(b.body[0], TRI, 3, b.heading, 34, hc, 3.5f);
    neonShape(b.body[0], TRI, 3, b.heading, 18, fadeC(hc, 0.6f), 2);
    Vector2 side = V(-sinf(b.heading), cosf(b.heading));
    DrawCircleV(b.body[0] + dirv(b.heading) * 8 + side * 9, 3.5f, C_WHITE);
    DrawCircleV(b.body[0] + dirv(b.heading) * 8 - side * 9, 3.5f, C_WHITE);
    if (!open && b.enter <= 0) {
        float a0 = t * 140;
        for (int s = 0; s < 6; s++) DrawRing(b.body[0], 36, 39, a0 + s * 60, a0 + s * 60 + 30, 8, fadeC(C_CYAN, 0.7f));
    }
}

void Game::drawPrism() {
    const Boss &b = boss;
    for (auto &bm : b.beams) {
        float ang = bm.spin ? b.ang + bm.ang : bm.ang;
        Vector2 a = bm.spin ? b.p + dirv(ang) * 50 : bm.a, e = a + dirv(ang) * toArenaEdge(a, dirv(ang));
        if (bm.warn > 0) {
            if (fmodf(t * 12, 1.f) < 0.65f) DrawLineEx(a, e, 2, fadeC(C_PURPLE, 0.6f));
        } else {
            float k = std::min(1.f, bm.life * 4);
            DrawLineEx(a, e, bm.w * 1.8f * k, fadeC(C_PURPLE, 0.25f));
            DrawLineEx(a, e, bm.w * k, fadeC(C_PINK, 0.85f));
            DrawLineEx(a, e, bm.w * 0.35f * k, C_WHITE);
        }
    }
    if (b.blinks > 0 && !b.dying) {
        float k = clampf(b.blinkT / 0.75f, 0, 1);
        neonCircle(b.blinkTo, 20 + 60 * k, fadeC(C_PURPLE, 0.8f), 2);
        neonShape(b.blinkTo, TRI, 3, -t * 4, 20, fadeC(C_PURPLE, 0.5f), 1.5f);
    }
    bool vent = b.vent > 0;
    Color c = b.flash > 0 ? C_WHITE : (b.dying ? mixC(C_PURPLE, C_WHITE, fmodf(t * 8, 1.f)) : vent ? C_YELLOW : C_PURPLE);
    neonShape(b.p, TRI, 3, b.ang, 58, c, 3.5f);
    neonShape(b.p, TRI, 3, -b.ang * 1.7f + PI, 34, fadeC(c, 0.7f), 2.5f);
    for (int k = 0; k < 3; k++) DrawCircleV(b.p + dirv(b.ang + k * 2 * PI / 3) * 63, 5, c);
    DrawCircleV(b.p, vent ? 16 + sinf(t * 14) * 4 : 9, fadeC(vent ? C_WHITE : C_PINK, 0.9f));
    if (vent) neonCircle(b.p, 70 + sinf(t * 10) * 4, fadeC(C_YELLOW, 0.5f), 2);
}

void Game::drawHive() {
    const Boss &b = boss;
    for (auto &m : b.mortars) {
        float u = m.t / m.dur;
        Vector2 q = m.from + (m.to - m.from) * u + V(0, -sinf(PI * u) * 140);
        neonCircle(m.to, 50 * (1 - u) + 8, fadeC(C_ORANGE, 0.35f + 0.4f * u), 2);
        DrawCircleV(q, 9, C_ORANGE);
        DrawCircleV(q, 4, C_WHITE);
    }
    Color c = b.flash > 0 ? C_WHITE : (b.dying ? mixC(C_ORANGE, C_WHITE, fmodf(t * 8, 1.f)) : C_ORANGE);
    neonShape(b.p, HEX, 6, b.ang, 62, c, 3.5f);
    for (int k = 0; k < 6; k++) neonShape(b.p + dirv(b.ang + k * PI / 3 + PI / 6) * 40, HEX, 6, b.ang, 15, fadeC(C_GOLD, 0.7f), 2);
    DrawCircleV(b.p, 13 + sinf(t * 5) * 3, fadeC(C_YELLOW, 0.9f));
    for (auto &d : b.drones) {
        float a = d.mode == 1 ? angOf(d.v) : d.a + PI / 2;
        neonShape(d.p, TRI, 3, a, 12, d.mode == 1 ? C_PINK : C_YELLOW, 2);
    }
}
