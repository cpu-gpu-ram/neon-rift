#include "bot.hpp"

// ------------------------------------------------------------------- bot ---
// plays the game for --autotest: aims at the nearest threat, dodges bullets, grabs loot
Input botInput(Game &g, float &dashWait) {
    Input in;
    Player &p = g.pl;
    if (!p.alive) return in;
    Vector2 target = p.p + V(1, 0);
    float bd = 1e18f;
    const Enemy *te = nullptr;
    for (auto &e : g.enemies)
        if (!e.dead && e.spawn <= 0) {
            float d = dist2(e.p, p.p);
            if (d < bd) { bd = d; target = e.p; te = &e; }
        }
    // lead the shot: aim where the enemy will be when the bullet (980 units/s) arrives.
    // Aiming at where it is now made the bot orbit a fast Seeker forever, missing every shot.
    if (te) {
        Vector2 aimAt = te->p;
        for (int k = 0; k < 2; k++) aimAt = te->p + te->v * (dist(aimAt, p.p) / 980.f);
        target = aimAt;
    }
    if (g.boss.active && !g.boss.dying && g.boss.enter <= 0) {
        int best = -1; float sd = 1e18f;
        for (int i = 0; i < 6; i++)
            if (g.boss.segHp[i] > 0) { float d = dist2(g.boss.segPos(i), p.p); if (d < sd) { sd = d; best = i; } }
        Vector2 bt = (best >= 0 && !g.boss.coreOpen()) ? g.boss.segPos(best) : g.boss.p;
        if (bd > 200 * 200) target = bt;
    }
    in.aim = norm(target - p.p);
    in.fire = true;
    Vector2 mv = (V(VW / 2.f, VH / 2.f + 120) - p.p) * 0.004f;
    // with only a straggler or two left, close in instead of keeping a wide berth
    int left = g.activeEnemies();
    float keep = left <= 2 && !g.boss.active ? 110.f : 240.f;
    for (auto &e : g.enemies) {
        if (e.dead) continue;
        Vector2 d = p.p - e.p;
        float l = len(d), R = e.type == E_WELL ? 460.f : keep;
        if (l < R && l > 0.1f) mv += d * ((1 - l / R) * (e.type == E_WELL ? 3.f : 1.6f) / l);
    }
    int close = 0;
    for (auto &b : g.ebullets) {
        Vector2 d = p.p - b.p;
        float l = len(d);
        if (l < 160 && l > 0.1f) mv += d * ((1 - l / 160) * 2.2f / l);
        if (l < 55) close++;
    }
    if (g.boss.active) {
        Vector2 d = p.p - g.boss.p;
        float l = len(d);
        if (l < 330 && l > 0.1f) mv += d * ((1 - l / 330) * 3 / l);
    }
    for (auto &k : g.pickups) {
        Vector2 d = k.p - p.p;
        float l = len(d);
        if (l < 320 && l > 0.1f) mv += d * (0.8f / l);
    }
    in.move = norm(mv);
    dashWait -= 1 / 60.f;
    if (close > 0 && dashWait <= 0) { in.dash = true; dashWait = 0.3f; }
    in.bomb = close > 4 && p.bombs > 0;
    in.over = g.over >= 1;
    return in;
}
