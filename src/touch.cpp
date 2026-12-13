#include "touch.hpp"

void TouchControls::reset() {
    moveId = aimId = -1;
    for (Btn *b : {&dash, &over, &bomb, &pause}) { b->id = -1; b->pressed = false; }
}

void TouchControls::update(const std::vector<TouchPt> &pts) {
    Btn *btns[4] = {&dash, &over, &bomb, &pause};
    auto down = [&](int id) {
        for (auto &t : pts) if (t.id == id) return true;
        return false;
    };
    for (Btn *b : btns) {
        b->pressed = false;
        if (b->id >= 0 && !down(b->id)) b->id = -1;
    }
    if (moveId >= 0 && !down(moveId)) moveId = -1;
    if (aimId >= 0 && !down(aimId)) aimId = -1;

    for (auto &t : pts) {
        bool owned = t.id == moveId || t.id == aimId;
        for (Btn *b : btns) owned |= b->id == t.id;
        if (owned) {
            if (t.id == moveId) moveC = t.p;
            if (t.id == aimId) aimC = t.p;
            continue;
        }
        // a new finger: buttons first, then whichever stick owns that half of the screen
        bool hit = false;
        for (Btn *b : btns)
            if (dist(t.p, b->c) < b->r * 1.3f) { b->id = t.id; b->pressed = true; hit = true; break; }
        if (hit) continue;
        if (t.p.x < VW * 0.45f) { if (moveId < 0) { moveId = t.id; moveO = moveC = t.p; } }
        else if (aimId < 0) { aimId = t.id; aimO = aimC = t.p; }
    }
    // floating sticks: dragging past the rim drags the base along
    auto follow = [](Vector2 &o, Vector2 c) {
        Vector2 d = c - o;
        float l = len(d);
        if (l > R) o = c - d * (R / l);
    };
    if (moveId >= 0) follow(moveO, moveC);
    if (aimId >= 0) {
        follow(aimO, aimC);
        if (len(aimC - aimO) > R * 0.22f) lastAim = norm(aimC - aimO);
    }
}

Input TouchControls::input() const {
    Input in;
    if (moveId >= 0) {
        Vector2 d = (moveC - moveO) * (1 / R);
        if (len(d) > 0.12f) in.move = d;
    }
    in.aim = lastAim;
    if (aimId >= 0 && len(aimC - aimO) > R * 0.22f) {
        in.aim = aimC - aimO;
        in.fire = true;
    }
    in.dash = dash.pressed;
    in.bomb = bomb.pressed;
    in.over = over.pressed;
    return in;
}

static void stick(Vector2 o, Vector2 c, bool active, const char *label) {
    float a = active ? 0.75f : 0.22f;
    DrawCircleV(o, TouchControls::R, fadeC(C_BG, 0.35f * a));
    neonCircle(o, TouchControls::R, fadeC(C_CYAN, a * 0.7f), 2);
    DrawCircleV(c, 34, fadeC(C_CYAN, a * 0.25f));
    neonCircle(c, 34, fadeC(C_CYAN, a), 2.5f);
    if (!active) text(label, o.x, o.y - TouchControls::R - 26, 16, fadeC(C_WHITE, 0.35f), 1);  // above: the POWER pips sit below
}

void TouchControls::draw(const Game &g) const {
    if (moveId >= 0) stick(moveO, moveC, true, "");
    else stick(V(200, VH - 170.f), V(200, VH - 170.f), false, "MOVE");
    if (aimId >= 0) stick(aimO, aimC, true, "");
    else stick(V(VW - 260.f, VH - 170.f), V(VW - 260.f, VH - 170.f), false, "AIM + FIRE");

    auto button = [&](const Btn &b, Color c, float ready, const std::string &label) {
        bool held = b.id >= 0;
        DrawCircleV(b.c, b.r, fadeC(c, held ? 0.35f : 0.12f));
        neonCircle(b.c, b.r, fadeC(c, ready >= 1 ? 0.95f : 0.4f), 2.5f);
        if (ready < 1) DrawRing(b.c, b.r - 6, b.r - 2, -90, -90 + 360 * ready, 32, fadeC(c, 0.8f));
        text(label, b.c.x, b.c.y - 11, 20, fadeC(C_WHITE, ready >= 1 ? 1 : 0.5f), 1);
    };
    float dashReady = g.pl.dashCD > 0 ? 1 - g.pl.dashCD / g.st.dashCD : 1;
    button(dash, C_CYAN, dashReady, "DASH");
    button(bomb, C_ORANGE, g.pl.bombs > 0 ? 1 : 0, "BOMB " + std::to_string(g.pl.bombs));
    float od = g.overT > 0 ? 1 : g.over;
    button(over, C_GOLD, od, "OVER");
    // pause: two bars
    DrawCircleV(pause.c, pause.r, fadeC(C_WHITE, pause.id >= 0 ? 0.3f : 0.1f));
    neonCircle(pause.c, pause.r, fadeC(C_WHITE, 0.5f), 2);
    DrawRectangleRec({pause.c.x - 8, pause.c.y - 10, 5, 20}, fadeC(C_WHITE, 0.8f));
    DrawRectangleRec({pause.c.x + 3, pause.c.y - 10, 5, 20}, fadeC(C_WHITE, 0.8f));
}

std::vector<TouchPt> readTouches(float scale, Vector2 offs) {
    std::vector<TouchPt> v;
    int n = GetTouchPointCount();
    for (int i = 0; i < n; i++) v.push_back({GetTouchPointId(i), (GetTouchPosition(i) - offs) * (1 / scale)});
    return v;
}

std::vector<TouchPt> BotFingers::make(const Input &in, const TouchControls &tc) {
    std::vector<TouchPt> v;
    const Vector2 moveBase = V(220, VH - 170.f), aimBase = V(VW - 280.f, VH - 170.f);
    if (len2(in.move) > 0.01f) {
        // first frame: put the finger down at the base, after that push it in the wanted direction
        v.push_back({1, moving ? moveBase + norm(in.move) * (TouchControls::R * 0.9f) : moveBase});
        moving = true;
    } else moving = false;
    if (in.fire) {
        v.push_back({2, aiming ? aimBase + norm(in.aim) * (TouchControls::R * 0.9f) : aimBase});
        aiming = true;
    } else aiming = false;
    if (in.dash) v.push_back({3, tc.dash.c});
    if (in.bomb) v.push_back({4, tc.bomb.c});
    if (in.over) v.push_back({5, tc.over.c});
    return v;
}
