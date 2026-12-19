#include "menu.hpp"
#include "plugins.hpp"
#include "online.hpp"
#include "platform.hpp"

#include <algorithm>
#include <ctime>

#include "audio.hpp"

const char *VERSION = "1.5.0";

// Short difficulty names for tight tables.
static const char *DIFF_SHORT_BUILTIN[BUILTIN_DIFFS] = {"GLOW", "BRIGHT", "ULTRA-NEON", "OVERLOAD", "ULTRA-OVERLOAD"};
// plugin tiers use their own name
static const char *diffShort(int d) { return d >= 0 && d < BUILTIN_DIFFS ? DIFF_SHORT_BUILTIN[d] : DIFFS[std::clamp(d, 0, numDiffs() - 1)].name; }

// Arcade cabinet touches for the menus: faint CRT scanlines and a darker rim.
static void crtOverlay(float strength) {
    Color line = fadeC(BLACK, 0.16f * strength);
    for (int y = 0; y < VH; y += 4) DrawRectangle(0, y, VW, 2, line);
    DrawRectangleGradientV(0, 0, VW, 90, fadeC(BLACK, 0.35f * strength), BLANK);
    DrawRectangleGradientV(0, VH - 90, VW, 90, BLANK, fadeC(BLACK, 0.35f * strength));
    DrawRectangleGradientH(0, 0, 120, VH, fadeC(BLACK, 0.3f * strength), BLANK);
    DrawRectangleGradientH(VW - 120, 0, 120, VH, BLANK, fadeC(BLACK, 0.3f * strength));
}

// =================================================================== widgets
void UI::begin(const UIInput &i, float time) {
    in = i;
    t = time;
    count = 0;
    if (in.up || in.down || in.left || in.right || in.confirm) keyMode = true;
    if (in.moved || in.press) keyMode = false;
    if (lastCount > 0) {
        if (in.up) focus = (focus + lastCount - 1) % lastCount;
        if (in.down) focus = (focus + 1) % lastCount;
        if (in.up || in.down) snd.deflect.play(0.5f, 1.5f);
    }
}

void UI::end() {
    lastCount = count;
    if (focus >= count) focus = count > 0 ? count - 1 : 0;
    if (!in.held) pressed = -1;
}

void UI::reset() {
    focus = 0;
    pressed = -1;
    lastCount = 0;
}

bool UI::track(int id, Rectangle r) {
    bool over = inside(r);
    if (in.press && over) { pressed = id; focus = id; }
    if (!in.touch && in.moved && over) focus = id;
    if (pressed == id && in.held) return true;
    if (focus == id && (keyMode || (!in.touch && over))) return true;
    return false;
}

void UI::frame(Rectangle r, Color c, bool hl) {
    DrawRectangleRec(r, fadeC(C_BG, 0.82f));
    if (hl) DrawRectangleRec(r, fadeC(c, 0.16f));
    DrawRectangleLinesEx(r, hl ? 2.5f : 1.5f, fadeC(c, hl ? 1.f : 0.4f));
    if (hl) {  // a small marker on the left edge
        float y = r.y + r.height / 2;
        DrawTriangle(V(r.x + 6, y - 7), V(r.x + 6, y + 7), V(r.x + 14, y), c);
    }
}

bool UI::button(Rectangle r, const std::string &label, Color c, float size, bool enabled) {
    int id = next();
    bool hl = enabled && track(id, r);
    frame(r, enabled ? c : fadeC(c, 0.35f), hl);
    text(label, r.x + r.width / 2, r.y + (r.height - size) / 2 - 1, size, enabled ? (hl ? C_WHITE : fadeC(C_WHITE, 0.85f)) : fadeC(C_WHITE, 0.3f), 1);
    if (!enabled) return false;
    bool hit = (in.release && pressed == id && inside(r)) || (focus == id && keyMode && in.confirm);
    if (hit) {
        pressed = -1;
        snd.select.play(0.5f);
    }
    return hit;
}

bool UI::slider(Rectangle r, const std::string &label, int &v, int lo, int hi, const std::string &valueText) {
    int id = next();
    bool hl = track(id, r);
    frame(r, C_CYAN, hl);
    text(label, r.x + 24, r.y + (r.height - 22) / 2, 22, C_WHITE);
    Rectangle bar = {r.x + r.width * 0.45f, r.y + r.height / 2 - 4, r.width * 0.38f, 8};
    int old = v;
    if (pressed == id && in.held) {  // drag (or tap) on the row sets the value from the pointer
        float k = clampf((in.pointer.x - bar.x) / bar.width, 0, 1);
        v = lo + (int)lroundf(k * (hi - lo));
    }
    if (focus == id && keyMode) {
        if (in.left) v = std::max(lo, v - 1);
        if (in.right) v = std::min(hi, v + 1);
    }
    float k = (v - lo) / (float)std::max(1, hi - lo);
    DrawRectangleRec(bar, fadeC(C_WHITE, 0.15f));
    DrawRectangleRec({bar.x, bar.y, bar.width * k, bar.height}, C_CYAN);
    DrawCircleV(V(bar.x + bar.width * k, bar.y + 4), hl ? 11.f : 9.f, C_WHITE);
    text(valueText, r.x + r.width - 18, r.y + (r.height - 22) / 2, 22, C_CYAN, 2);
    if (v != old) snd.deflect.play(0.6f, 1.0f + 0.05f * v);
    return v != old;
}

bool UI::toggle(Rectangle r, const std::string &label, bool &v) {
    int id = next();
    bool hl = track(id, r);
    frame(r, C_CYAN, hl);
    text(label, r.x + 24, r.y + (r.height - 22) / 2, 22, C_WHITE);
    bool hit = (in.release && pressed == id && inside(r)) || (focus == id && keyMode && (in.confirm || in.left || in.right));
    if (hit) {
        v = !v;
        pressed = -1;
        snd.select.play(0.4f, v ? 1.2f : 0.9f);
    }
    // a switch: pill with a knob
    Rectangle sw = {r.x + r.width - 92, r.y + r.height / 2 - 14, 68, 28};
    DrawRectangleRounded(sw, 1, 12, fadeC(v ? C_CYAN : C_WHITE, v ? 0.45f : 0.12f));
    DrawRectangleRoundedLinesEx(sw, 1, 12, 1.5f, fadeC(v ? C_CYAN : C_WHITE, 0.7f));
    DrawCircleV(V(v ? sw.x + sw.width - 14 : sw.x + 14, sw.y + 14), 10, v ? C_WHITE : fadeC(C_WHITE, 0.6f));
    text(v ? "ON" : "OFF", sw.x - 12, r.y + (r.height - 18) / 2, 18, fadeC(v ? C_CYAN : C_WHITE, 0.8f), 2);
    return hit;
}

bool UI::choice(Rectangle r, const std::string &label, int &v, const char *const *names, int n) {
    int id = next();
    bool hl = track(id, r);
    frame(r, C_CYAN, hl);
    text(label, r.x + 24, r.y + (r.height - 22) / 2, 22, C_WHITE);
    int old = v;
    if (in.release && pressed == id && inside(r)) { v = (v + 1) % n; pressed = -1; }
    if (focus == id && keyMode) {
        if (in.left) v = (v + n - 1) % n;
        if (in.right || in.confirm) v = (v + 1) % n;
    }
    // every option shown, the current one lit
    float x = r.x + r.width - 18;
    for (int i = n - 1; i >= 0; i--) {
        float w = MeasureTextEx(gFont, names[i], 20, 0.8f).x;
        text(names[i], x, r.y + (r.height - 20) / 2, 20, i == v ? C_CYAN : fadeC(C_WHITE, 0.3f), 2);
        if (i == v) DrawRectangleRec({x - w, r.y + r.height - 12, w, 2}, C_CYAN);
        x -= w + 22;
    }
    if (v != old) snd.deflect.play(0.6f, 1.2f);
    return v != old;
}

// ================================================================== helpers
Lifetime lifetime(const History &h) {
    Lifetime L;
    for (auto &r : h.runs) {
        L.runs++;
        L.kills += r.kills;
        L.bosses += r.bosses;
        L.seconds += r.seconds;
        L.totalScore += r.score;
        L.bestScore = std::max(L.bestScore, r.score);
        L.bestWave = std::max(L.bestWave, r.wave);
    }
    return L;
}

static void heading(const std::string &s, float y) {
    text(s, VW / 2.f - 3, y, 54, fadeC(C_PINK, 0.7f), 1);
    text(s, VW / 2.f + 3, y, 54, fadeC(C_CYAN, 0.7f), 1);
    text(s, VW / 2.f, y, 54, C_WHITE, 1);
}

static void panel(Rectangle r, Color c) {
    DrawRectangleRec(r, fadeC(C_BG, 0.75f));
    DrawRectangleLinesEx(r, 1.5f, fadeC(c, 0.35f));
}

static std::string withCommas(long long v) {
    std::string s = std::to_string(v), o;
    int n = 0;
    for (int i = (int)s.size() - 1; i >= 0; i--) {
        o.insert(o.begin(), s[i]);
        if (++n % 3 == 0 && i > 0 && s[i - 1] != '-') o.insert(o.begin(), ',');
    }
    return o;
}

static void statRow(float x, float w, float y, const std::string &k, const std::string &v, float size = 21) {
    text(k, x, y, size, fadeC(C_WHITE, 0.6f));
    text(v, x + w, y, size, C_WHITE, 2);
}

void Menu::go(Screen s) {
    screen = s; ui.reset(); histPage = 0; editingName = false;
    if (s == SC_WORLD) online::refresh();
}

// ================================================================ title flow
MenuAct Menu::title(Game &g, Settings &s, const History &h, const BenchLog &bl, Bench &bench, bool canQuit, bool desktop) {
    switch (screen) {
        case SC_SETTINGS: {
            g.dim(0.55f);
            MenuAct a = settingsScreen(g, s, desktop);
            if (a == MA_SETTINGS_CLOSED) { go(SC_MAIN); return MA_SETTINGS_CLOSED; }
            return a;
        }
        case SC_HISTORY: g.dim(0.55f); return historyScreen(g, h);
        case SC_HELP: g.dim(0.6f); return helpScreen(g);
        case SC_BENCH: g.dim(0.55f); return benchScreen(g, bl, bench);
        case SC_HANGAR: g.dim(0.6f); return hangarScreen(g);
        case SC_DAILY: g.dim(0.6f); return dailyScreen(g);
        case SC_WORLD: g.dim(0.6f); return worldScreen(g, s, desktop);
        default: return mainScreen(g, h, canQuit);
    }
}

MenuAct Menu::mainScreen(Game &g, const History &h, bool canQuit) {
    // ---- attract loop: left alone for a while, the cabinet shows its hall of fame, like an arcade
    const UIInput &in = ui.in;
    bool anyInput = in.moved || in.press || in.wheel != 0 || in.up || in.down || in.left || in.right || in.confirm || in.back;
    idleT = anyInput ? 0 : idleT + GetFrameTime();
    const float ATTRACT_AT = 20, ATTRACT_LEN = 10;
    float cyc = idleT > ATTRACT_AT ? fmodf(idleT - ATTRACT_AT, ATTRACT_AT + ATTRACT_LEN) : -1;
    bool attract = cyc >= 0 && cyc < ATTRACT_LEN;
    Lifetime L = lifetime(h);
    long long hi = std::max(L.bestScore, g.scores.empty() ? 0LL : g.scores[0].score);
    long long last = h.runs.empty() ? 0 : h.runs.back().score;

    // ---- cabinet header: 1UP / HI-SCORE / FREE PLAY
    auto header = [&]() {
        text("1UP", 48, 30, 18, C_PINK);
        text(withCommas(last), 48, 50, 22, C_WHITE);
        text("HI-SCORE", VW / 2.f, 30, 18, C_YELLOW, 1);
        text(withCommas(hi), VW / 2.f, 50, 22, C_WHITE, 1);
        if (fmodf(g.t, 1.2f) < 0.8f) text("FREE PLAY", VW - 48.f, 40, 22, C_CYAN, 2);
    };

    if (attract) {
        g.dim(0.72f);
        header();
        float a = std::min(1.f, std::min(cyc, ATTRACT_LEN - cyc) * 3);
        text("HALL OF FAME", VW / 2.f - 3, 104, 72, fadeC(C_PINK, 0.8f * a), 1);
        text("HALL OF FAME", VW / 2.f + 3, 104, 72, fadeC(C_CYAN, 0.8f * a), 1);
        text("HALL OF FAME", VW / 2.f, 104, 72, fadeC(C_WHITE, a), 1);
        static const char *ord[5] = {"1ST", "2ND", "3RD", "4TH", "5TH"};
        const Color rc[5] = {C_YELLOW, C_CYAN, C_PINK, C_GREEN, C_PURPLE};
        float x0 = VW / 2.f - 470;
        Color hc = fadeC(C_WHITE, 0.5f * a);
        text("RANK", x0, 220, 18, hc);
        text("SCORE", x0 + 330, 220, 18, hc, 2);
        text("WAVE", x0 + 440, 220, 18, hc, 2);
        text("SHIP", x0 + 490, 220, 18, hc);
        text("DIFFICULTY", x0 + 640, 220, 18, hc);
        if (g.scores.empty()) text("NO SCORES YET  -  BE THE FIRST", VW / 2.f, 330, 30, fadeC(C_YELLOW, a), 1);
        for (size_t i = 0; i < g.scores.size(); i++) {
            const Game::HiScore &e = g.scores[i];
            float y = 260 + i * 62.f;
            // rows slide in one after another
            float k = clampf(cyc * 4 - i * 0.6f, 0, 1);
            float dx = (1 - k) * (1 - k) * 300;
            Color c = fadeC(rc[i], a * k);
            text(ord[i], x0 - dx, y, 34, c);
            text(withCommas(e.score), x0 + 330 - dx, y, 34, fadeC(C_WHITE, a * k), 2);
            text(std::to_string(e.wave), x0 + 440 - dx, y, 34, fadeC(C_CYAN, a * k), 2);
            text(SHIPS[e.ship].name, x0 + 490 - dx, y + 4, 26, fadeC(SHIPS[e.ship].col, a * k));
            text(DIFFS[e.diff].name, x0 + 640 - dx, y + 6, 22, fadeC(DIFFS[e.diff].col, a * k));
        }
        if (fmodf(g.t, 1.f) < 0.6f) text("PRESS ANY BUTTON", VW / 2.f, VH - 100.f, 30, fadeC(C_YELLOW, a), 1);
        crtOverlay(1);
        return MA_NONE;
    }

    float bob = sinf(g.t * 1.3f) * 5;
    const char *title = "NEON RIFT";
    // arcade marquee: the colour ghosts slide apart on a beat, and a light sweep runs across every few seconds
    float beat = powf(1 - fmodf(g.t * 2.133f, 1.f), 6);  // ~128 bpm, the music's tempo
    float sp = 4 + beat * 5;
    text(title, VW / 2.f - sp, 72 + bob, 120, fadeC(C_PINK, 0.8f), 1);
    text(title, VW / 2.f + sp, 72 + bob, 120, fadeC(C_CYAN, 0.8f), 1);
    text(title, VW / 2.f, 72 + bob, 120, C_WHITE, 1);
    float sweep = fmodf(g.t * 0.35f, 1.f) * 1.6f - 0.3f;
    if (sweep > 0 && sweep < 1) {
        float sx = VW / 2.f - 330 + sweep * 660;
        BeginBlendMode(BLEND_ADDITIVE);
        for (int k = 0; k < 6; k++)
            DrawLineEx(V(sx + k * 4 - 30, 78 + bob), V(sx + k * 4 + 30, 184 + bob), 3, fadeC(C_WHITE, 0.10f * (1 - fabsf(k - 2.5f) / 3)));
        EndBlendMode();
    }
    text("twin-stick neon arena survival", VW / 2.f, 196, 24, C_CYAN, 1);
    header();

    MenuAct act = MA_NONE;
    Rectangle b = {VW / 2.f - 180, 230, 360, 48};
    auto row = [&](const std::string &label, Color c) {
        bool hit = ui.button(b, label, c, 24);
        b.y += 56;
        return hit;
    };
    if (row("PLAY", C_YELLOW)) { act = MA_PLAY; snd.coin.play(0.8f); }
    if (row("DAILY RIFT", C_GOLD)) go(SC_DAILY);
    if (row(std::string("HANGAR: ") + SHIPS[g.prof.ship].name, SHIPS[g.prof.ship].col)) go(SC_HANGAR);
    if (row("HOW TO PLAY", C_CYAN)) go(SC_HELP);
    if (row("SETTINGS", C_CYAN)) go(SC_SETTINGS);
    if (row("HISTORY", C_CYAN)) go(SC_HISTORY);
    if (row("BENCHMARK", C_CYAN)) go(SC_BENCH);
    if (canQuit && row("QUIT", C_PINK)) act = MA_QUIT;

    // side panels: your stats on the left, the high-score board on the right
    float pw = std::min(360.f, VW / 2.f - 230), lx = VW / 2.f - 210 - pw, rx = VW / 2.f + 210;
    panel({lx, 240, pw, 316}, C_CYAN);
    text("YOUR STATS", lx + 24, 258, 22, C_CYAN);
    text(withCommas(hi), lx + 24, 296, 44, C_WHITE);
    text("best score", lx + 24, 342, 18, fadeC(C_WHITE, 0.5f));
    statRow(lx + 24, pw - 48, 386, "Best wave", std::to_string(L.bestWave));
    statRow(lx + 24, pw - 48, 420, "Runs", std::to_string(L.runs));
    statRow(lx + 24, pw - 48, 454, "Bosses defeated", std::to_string(L.bosses));
    statRow(lx + 24, pw - 48, 488, "Time played", clockTime((int)L.seconds));
    statRow(lx + 24, pw - 48, 522, "Medals", std::to_string(g.prof.medalCount()) + " / " + std::to_string(M_COUNT));

    // high scores: each one shows the difficulty it was set on (and the ship)
    panel({rx, 240, pw, 316}, C_PINK);
    text("HIGH SCORES", rx + 24, 258, 22, C_PINK);
    if (ui.button({rx + pw - 150, 250, 136, 36}, "WORLD  >", C_YELLOW, 18)) go(SC_WORLD);
    if (g.scores.empty()) text("No runs yet", rx + 24, 302, 20, fadeC(C_WHITE, 0.5f));
    for (size_t i = 0; i < g.scores.size(); i++) {
        const Game::HiScore &e = g.scores[i];
        float y = 294 + i * 51.f;
        DrawRectangleRec({rx + 12, y - 2, 4, 44}, DIFFS[e.diff].col);
        text(std::to_string(i + 1), rx + 26, y, 22, i == 0 ? C_YELLOW : fadeC(C_WHITE, 0.5f));
        text(withCommas(e.score), rx + 56, y, 22, C_WHITE);
        text("wave " + std::to_string(e.wave), rx + pw - 24, y + 2, 18, fadeC(C_CYAN, 0.8f), 2);
        text(diffShort(e.diff), rx + 56, y + 25, 15, DIFFS[e.diff].col);
        text(SHIPS[e.ship].name, rx + pw - 24, y + 25, 15, fadeC(SHIPS[e.ship].col, 0.8f), 2);
    }
    if (idleT > 2 && fmodf(g.t, 1.f) < 0.6f) text("- PRESS START -", VW / 2.f, VH - 66.f, 22, C_YELLOW, 1);
    text(std::string("v") + VERSION + "   works offline", VW / 2.f, VH - 36, 16, fadeC(C_WHITE, 0.35f), 1);
    crtOverlay(0.6f);
    if (ui.in.back) act = canQuit ? MA_NONE : MA_QUIT;  // Android: Back on the main menu leaves the app
    return act;
}

// Left-aligned text broken into lines that fit maxW.
static void wrapText(const std::string &s, float x, float y, float size, float maxW, Color c, float lineH) {
    std::string line, word;
    auto width = [&](const std::string &t) { return MeasureTextEx(gFont, t.c_str(), size, size * 0.04f).x; };
    auto flush = [&]() { if (!line.empty()) { text(line, x, y, size, c); y += lineH; line.clear(); } };
    for (size_t i = 0; i <= s.size(); i++) {
        if (i == s.size() || s[i] == ' ') {
            std::string next = line.empty() ? word : line + " " + word;
            if (!line.empty() && width(next) > maxW) { flush(); line = word; }
            else line = next;
            word.clear();
        } else word += s[i];
    }
    flush();
}

// ------------------------------------------------------------------- hangar
// Ships (pick one; locked ones say which medal opens them) and the medal board.
MenuAct Menu::hangarScreen(Game &g) {
    heading("HANGAR", 30);
    static const char *tabs[] = {"SHIPS", "MEDALS", "PLUGINS"};
    float tw = 220, tx = VW / 2.f - tw * 1.5f - 10;
    for (int i = 0; i < 3; i++) {
        Rectangle r = {tx + i * (tw + 10), 100, tw, 46};
        if (ui.button(r, tabs[i], i == hangarTab ? C_YELLOW : C_CYAN, 20)) hangarTab = i;
        if (i == hangarTab) DrawRectangleRec({r.x + 10, r.y + r.height - 4, r.width - 20, 3}, C_YELLOW);
    }
    if (hangarTab == 0) {
        float gap = 16, cw = std::min(290.f, (VW - 80 - gap * 3) / 4.f), ch = 468, y = 160;
        float x0 = VW / 2.f - (cw * 4 + gap * 3) / 2;
        static const char *bars[4] = {"Power", "Spread", "Speed", "Dash"};
        // four ships a page; plugin ships add pages
        const int pages = (numShips() + 3) / 4;
        shipPage = std::clamp(shipPage, 0, pages - 1);
        if (pages > 1) {
            if (ui.button({x0 - 64, y + ch / 2 - 30, 48, 60}, "<", C_CYAN, 28, shipPage > 0)) shipPage--;
            if (ui.button({x0 + cw * 4 + gap * 3 + 16, y + ch / 2 - 30, 48, 60}, ">", C_CYAN, 28, shipPage < pages - 1)) shipPage++;
            text("page " + std::to_string(shipPage + 1) + " of " + std::to_string(pages), VW / 2.f, y + ch + 8, 16, fadeC(C_WHITE, 0.6f), 1);
        }
        for (int s = shipPage * 4; s < std::min(numShips(), shipPage * 4 + 4); s++) {
            const ShipInfo &si = SHIPS[s];
            bool open = g.prof.shipOpen(s), sel = g.prof.ship == s;
            float x = x0 + (s - shipPage * 4) * (cw + gap);
            Color dim = fadeC(C_WHITE, 0.28f);
            panel({x, y, cw, ch}, open ? si.col : C_CYAN);
            if (sel) DrawRectangleLinesEx({x, y, cw, ch}, 2.5f, si.col);
            float tilt = sel ? sinf(g.t * 2.2f) * 0.12f : 0;
            neonShape(V(x + cw / 2, y + 84), si.shape, si.n, -PI / 2 + tilt, 2.5f, open ? si.col : dim, 3);
            text(si.name, x + cw / 2, y + 140, 30, open ? si.col : fadeC(C_WHITE, 0.45f), 1);
            text(si.role, x + cw / 2, y + 176, 18, fadeC(C_WHITE, open ? 0.7f : 0.4f), 1);
            wrapText(si.desc, x + 18, y + 208, 16, cw - 36, fadeC(C_WHITE, open ? 0.78f : 0.4f), 21);
            for (int k = 0; k < 4; k++) {
                float by = y + 284 + k * 23;
                text(bars[k], x + 18, by, 15, fadeC(C_WHITE, 0.55f));
                for (int j = 0; j < 5; j++) {
                    Rectangle q = {x + 92 + j * 19.f, by + 3, 14, 10};
                    if (j < si.bars[k]) DrawRectangleRec(q, open ? si.col : dim);
                    else DrawRectangleLinesEx(q, 1, fadeC(C_WHITE, 0.22f));
                }
            }
            Rectangle br = {x + 18, y + ch - 60, cw - 36, 44};
            if (open) {
                if (ui.button(br, sel ? "SELECTED" : "SELECT", sel ? si.col : C_CYAN, 20) && !sel) {
                    g.prof.ship = s;
                    g.prof.save();
                    snd.select.play(0.8f);
                }
            } else {
                text(std::string("Medal: ") + MEDALS[si.unlockMedal].name, x + cw / 2, y + ch - 88, 16, C_GOLD, 1);
                ui.button(br, "LOCKED", fadeC(C_WHITE, 0.4f), 20, false);
            }
        }
    } else if (hangarTab == 2) {
        pluginsTab(g);
    } else {
        text(std::to_string(g.prof.medalCount()) + " of " + std::to_string(M_COUNT) + " medals", VW / 2.f, 160, 22, C_GOLD, 1);
        float gap = 14, cw = std::min(400.f, (VW - 80 - gap * 2) / 3.f), ch = 72, x0 = VW / 2.f - (cw * 3 + gap * 2) / 2, y0 = 194;
        for (int m = 0; m < M_COUNT; m++) {
            float x = x0 + (m % 3) * (cw + gap), y = y0 + (m / 3) * (ch + 8);
            bool got = g.prof.has(m);
            panel({x, y, cw, ch}, got ? C_GOLD : C_CYAN);
            neonShape(V(x + 34, y + ch / 2), HEX, 6, got ? g.t * 0.8f : 0, 16, got ? C_GOLD : fadeC(C_WHITE, 0.2f), 2);
            text(MEDALS[m].name, x + 62, y + 12, 20, got ? C_WHITE : fadeC(C_WHITE, 0.45f));
            text(MEDALS[m].desc, x + 62, y + 41, 14, fadeC(C_WHITE, got ? 0.65f : 0.38f));
            for (int s = 0; s < numShips(); s++)
                if (SHIPS[s].unlockMedal == m) text(SHIPS[s].name, x + cw - 12, y + 13, 15, fadeC(SHIPS[s].col, got ? 1.f : 0.5f), 2);
        }
    }
    if (ui.button({VW / 2.f - 140, VH - 74.f, 280, 52}, "BACK", C_CYAN) || ui.in.back) go(SC_MAIN);
    return MA_NONE;
}

// ------------------------------------------------------------------ plugins
// Every plugin folder found: switch it on or off (applies on the next start), see what it added and
// the first problem the loader found. The format is in docs/MODDING.md.
void Menu::pluginsTab(Game &g) {
    (void)g;
    auto &pl = plugins();
    float w = std::min(980.f, VW - 120.f), x = VW / 2.f - w / 2, y = 164;
    if (pl.empty()) {
        text("No plugins yet.", VW / 2.f, y + 20, 26, C_CYAN, 1);
        text("Put plugin folders here, then restart the game:", VW / 2.f, y + 70, 20, fadeC(C_WHITE, 0.75f), 1);
        float ly = y + 104;
        for (auto &d : pluginDirs()) { text(d, VW / 2.f, ly, 17, C_YELLOW, 1); ly += 26; }
        text("How to make one: docs/MODDING.md (you can hand it to an AI).", VW / 2.f, ly + 20, 18, fadeC(C_WHITE, 0.6f), 1);
        return;
    }
    plugSel = std::clamp(plugSel, 0, (int)pl.size() - 1);
    const int show = 5;
    int first = std::clamp(plugSel - show / 2, 0, std::max(0, (int)pl.size() - show));
    for (int i = first; i < std::min((int)pl.size(), first + show); i++) {
        PluginInfo &pi = pl[i];
        float ry = y + (i - first) * 62;
        std::string state = !pi.loaded ? "BROKEN" : pi.enabled ? "ON" : "OFF";
        Color c = !pi.loaded || !pi.errors.empty() ? C_PINK : pi.enabled ? C_GREEN : fadeC(C_WHITE, 0.5f);
        if (ui.button({x, ry, w - 150, 52}, pi.name + "  v" + pi.version + "   by " + pi.author, i == plugSel ? C_YELLOW : C_CYAN, 20)) plugSel = i;
        if (ui.button({x + w - 140, ry, 140, 52}, state, c, 20, pi.loaded)) { plugSel = i; setPluginEnabled(pi.id, !pi.enabled); }
    }
    const PluginInfo &pi = pl[plugSel];
    float iy = y + show * 62 + 6;
    std::string adds = std::to_string(pi.ships) + " ships, " + std::to_string(pi.diffs) + " difficulty tiers.  " + pi.description;
    wrapText(adds, x, iy, 18, w, fadeC(C_WHITE, 0.85f), 23);
    std::string note = !pi.errors.empty() ? "Skipped: " + pi.errors[0] : !pi.warnings.empty() ? "Note: " + pi.warnings[0]
                                                                                                 : "Switching a plugin on or off takes effect the next time you start the game.";
    wrapText(note, x, iy + 54, 16, w, !pi.errors.empty() ? C_PINK : fadeC(C_WHITE, 0.6f), 21);
}

// --------------------------------------------------------------- daily rift
MenuAct Menu::dailyScreen(Game &g) {
    int today = todayKey();
    DailyRules r = dailyRules(today);
    heading("DAILY RIFT", 36);
    text(dateLabel(today) + "   -   new rules every day, the same for everyone", VW / 2.f, 110, 22, C_GOLD, 1);
    float cw = std::min(520.f, VW / 2.f - 70), y = 156, ch = 150;
    for (int i = 0; i < 2; i++) {
        float x = i == 0 ? VW / 2.f - cw - 15 : VW / 2.f + 15;
        const MutInfo &m = MUTS[r.mut[i]];
        panel({x, y, cw, ch}, m.col);
        text("RULE " + std::to_string(i + 1), x + 24, y + 16, 16, fadeC(m.col, 0.8f));
        text(m.name, x + 24, y + 38, 34, m.col);
        wrapText(m.desc, x + 24, y + 86, 20, cw - 48, fadeC(C_WHITE, 0.85f), 26);
    }
    const Profile::Day *d = g.prof.day(today);
    float iy = y + ch + 28;
    text(d ? "Today's best   " + withCommas(d->score) + "   (wave " + std::to_string(d->wave) + ")" : "No run yet today", VW / 2.f, iy, 28,
         d ? C_WHITE : fadeC(C_WHITE, 0.6f), 1);
    int st = g.prof.streak(today);
    if (st > 1) text(std::to_string(st) + " days in a row", VW / 2.f, iy + 40, 20, C_GOLD, 1);
    text(std::string("Normal difficulty. You fly ") + SHIPS[g.prof.ship].name + ": change ships in the hangar.", VW / 2.f, iy + 74, 18,
         fadeC(C_WHITE, 0.55f), 1);
    // the last few days, newest first
    float ly = iy + 116;
    int shown = 0;
    for (int i = (int)g.prof.days.size() - 1; i >= 0 && shown < 4; i--) {
        const auto &e = g.prof.days[i];
        if (e.date == today) continue;
        text(dateLabel(e.date), VW / 2.f - 170, ly, 18, fadeC(C_WHITE, 0.5f));
        text(withCommas(e.score), VW / 2.f + 70, ly, 18, fadeC(C_WHITE, 0.8f), 2);
        text("wave " + std::to_string(e.wave), VW / 2.f + 170, ly, 18, fadeC(C_CYAN, 0.7f), 2);
        ly += 26;
        shown++;
    }
    MenuAct act = MA_NONE;
    if (ui.button({VW / 2.f - 300, VH - 92.f, 280, 56}, "START", C_GOLD)) act = MA_DAILY;
    if (ui.button({VW / 2.f + 20, VH - 92.f, 280, 56}, "BACK", C_CYAN) || ui.in.back) go(SC_MAIN);
    return act;
}

// ------------------------------------------------------------------ world board (1.5.0)
MenuAct Menu::worldScreen(Game &, Settings &s, bool) {
    const bool desktop = !isAndroid();  // a keyboard to type a name on
    heading("WORLD BOARD", 44);
    float w = std::min(980.f, VW - 120.f), x0 = VW / 2.f - w / 2;
    online::Status st = online::boardStatus();
    std::vector<online::Entry> rows = online::board();
    const char *stTxt = !s.online ? "Online scores are off" : st == online::ST_LOADING ? "Loading..." : st == online::ST_OFFLINE ? "Offline: couldn't reach the board" : "Top 10, live. Also on the website.";
    text(stTxt, VW / 2.f, 104, 18, st == online::ST_OFFLINE ? C_ORANGE : fadeC(C_WHITE, 0.6f), 1);
    panel({x0, 132, w, 412}, C_YELLOW);
    Color hc = fadeC(C_WHITE, 0.5f);
    text("#", x0 + 24, 146, 16, hc);
    text("PILOT", x0 + 64, 146, 16, hc);
    text("SCORE", x0 + 520, 146, 16, hc, 2);
    text("WAVE", x0 + 610, 146, 16, hc, 2);
    text("DIFFICULTY  /  SHIP", x0 + 640, 146, 16, hc);
    const Color rc[3] = {C_YELLOW, C_CYAN, C_PINK};
    if (rows.empty() && st == online::ST_OK) text("NO SCORES YET  -  BE THE FIRST", VW / 2.f, 320, 26, C_YELLOW, 1);
    for (size_t i = 0; i < rows.size() && i < 10; i++) {
        const online::Entry &e = rows[i];
        float y = 176 + i * 36.f;
        bool me = e.name == s.pilot;
        if (me) DrawRectangleRec({x0 + 8, y - 4, w - 16, 32}, fadeC(C_YELLOW, 0.10f));
        text(std::to_string(i + 1), x0 + 24, y, 22, i < 3 ? rc[i] : fadeC(C_WHITE, 0.6f));
        text(e.name, x0 + 64, y, 22, me ? C_YELLOW : C_WHITE);
        text(withCommas(e.score), x0 + 520, y, 22, C_WHITE, 2);
        text(std::to_string(e.wave), x0 + 610, y, 22, C_CYAN, 2);
        text(e.difficulty + "  /  " + e.ship, x0 + 640, y + 3, 16, fadeC(C_WHITE, 0.6f));
    }

    // your pilot name: typed on a keyboard, or a new random one (phones)
    float y = 562;
    if (editingName) {
        int c;
        while ((c = GetCharPressed()) != 0)
            if (nameDraft.size() < 14 && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ')) nameDraft += (char)c;
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !nameDraft.empty()) nameDraft.pop_back();
        std::string clean = online::cleanName(nameDraft);
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
            if (!clean.empty()) { s.pilot = clean; s.save(); }
            editingName = false;
        } else if (IsKeyPressed(KEY_ESCAPE)) editingName = false;
        text("Type your name: " + nameDraft + (fmodf(ui.t, 1.f) < 0.5f ? "_" : " "), VW / 2.f, y, 26, C_YELLOW, 1);
        text(clean.empty() ? "3 to 14 letters or numbers" : "Enter to save, Esc to cancel", VW / 2.f, y + 34, 16, fadeC(C_WHITE, 0.55f), 1);
        return MA_NONE;  // keys go to the name while typing
    }
    text("Your pilot name:  " + s.pilot, VW / 2.f, y, 24, C_YELLOW, 1);
    MenuAct act = MA_NONE;
    float bw = 210, gap = 14, n = desktop ? 5 : 4, bx = VW / 2.f - (n * bw + (n - 1) * gap) / 2, by = VH - 100.f;
    auto btn = [&](const std::string &label, Color c) { bool hit = ui.button({bx, by, bw, 54}, label, c, 20); bx += bw + gap; return hit; };
    if (desktop && btn("TYPE NAME", C_YELLOW)) { editingName = true; nameDraft.clear(); while (GetCharPressed()) {} }
    if (btn("RANDOM NAME", C_YELLOW)) { s.pilot = online::randomPilotName(); s.save(); }
    if (btn(s.online ? "ONLINE: ON" : "ONLINE: OFF", s.online ? C_GREEN : C_ORANGE)) {
        s.online = !s.online; s.save();
        if (s.online) online::refresh();
    }
    if (btn("REFRESH", C_CYAN) && s.online) online::refresh();
    if (btn("BACK", C_CYAN) || ui.in.back) go(SC_MAIN);
    return act;
}

// ------------------------------------------------------------------ settings
MenuAct Menu::settingsScreen(Game &g, Settings &s, bool desktop) {
    heading("SETTINGS", 44);
    float cw = std::min(560.f, VW / 2.f - 60), lx = VW / 2.f - cw - 20, rx = VW / 2.f + 20, h = 52, step = 62;
    auto pct = [](int v, int max) { return std::to_string(v * 100 / max) + "%"; };

    text("SOUND", lx, 128, 20, C_PINK);
    float y = 158;
    ui.slider({lx, y, cw, h}, "Master volume", s.master, 0, 10, pct(s.master, 10)); y += step;
    ui.slider({lx, y, cw, h}, "Music", s.music, 0, 10, pct(s.music, 10)); y += step;
    if (ui.slider({lx, y, cw, h}, "Sound effects", s.sfx, 0, 10, pct(s.sfx, 10))) {
        gSfxVol = s.sfx / 10.f;
        snd.pickup.play(0.8f);  // a sample at the new level
    }
    y += step;
    if (g.touchUI) {
        y += 18;
        text("TOUCH CONTROLS", lx, y, 20, C_PINK);
        y += 30;
        static const char *sizes[] = {"Small", "Medium", "Large"};
        ui.choice({lx, y, cw, h}, "Control size", s.touchSize, sizes, 3); y += step;
        ui.toggle({lx, y, cw, h}, "Left-handed", s.leftHanded); y += step;
    }

    text("DISPLAY", rx, 128, 20, C_PINK);
    y = 158;
    static const char *bloom[] = {"Off", "Low", "High"};
    ui.choice({rx, y, cw, h}, "Glow", s.bloom, bloom, 3); y += step;
    ui.slider({rx, y, cw, h}, "Screen shake", s.shake, 0, 4, pct(s.shake, 4)); y += step;
    ui.toggle({rx, y, cw, h}, "Flashes on big hits", s.flashes); y += step;
    static const char *palettes[PAL_COUNT] = {"Normal", "Red-green", "Blue-yellow"};
    ui.choice({rx, y, cw, h}, "Colours", s.palette, palettes, PAL_COUNT); y += step;
    ui.toggle({rx, y, cw, h}, "Show FPS", s.showFps); y += step;
    if (desktop) { ui.toggle({rx, y, cw, h}, "Fullscreen", s.fullscreen); y += step; }

    // difficulty goes under whichever column is shorter
    float yl = 158 + 3 * step + (g.touchUI ? 48 + 2 * step : 0), yr = y;
    float dx = yl <= yr ? lx : rx;
    y = std::min(yl, yr) + 18;
    text("DIFFICULTY", dx, y, 20, C_PINK);
    y += 30;
    const DiffInfo &di = DIFFS[s.difficulty];
    ui.slider({dx, y, cw, h}, "Level", s.difficulty, 0, numDiffs() - 1, std::to_string(s.difficulty + 1) + "/" + std::to_string(numDiffs()));
    y += h + 10;
    text(di.name, dx + 4, y, 24, di.col);
    text(di.desc, dx + 4, y + 32, 17, fadeC(C_WHITE, 0.7f));
    if (g.state != S_TITLE && s.difficulty != g.diff)
        text("Starts with your next run", dx + cw, y + 4, 17, fadeC(C_YELLOW, 0.85f), 2);

    MenuAct act = MA_NONE;
    if (ui.button({VW / 2.f - 300, VH - 120.f, 280, 56}, "RESET TO DEFAULTS", C_ORANGE, 22)) s.reset();
    if (ui.button({VW / 2.f + 20, VH - 120.f, 280, 56}, "BACK", C_CYAN)) act = MA_SETTINGS_CLOSED;
    if (ui.in.back) act = MA_SETTINGS_CLOSED;
    return act;
}

// ------------------------------------------------------------------- history
MenuAct Menu::historyScreen(Game &, const History &h) {
    heading("HISTORY", 44);
    Lifetime L = lifetime(h);
    float lw = 340, tw = std::min(820.f, VW - 140 - lw), x0 = (VW - lw - 30 - tw) / 2, tx = x0 + lw + 30;

    panel({x0, 130, lw, 440}, C_CYAN);
    text("LIFETIME", x0 + 24, 148, 22, C_CYAN);
    float y = 192;
    auto row = [&](const std::string &k, const std::string &v) { statRow(x0 + 24, lw - 48, y, k, v); y += 36; };
    row("Runs", std::to_string(L.runs));
    row("Time played", clockTime((int)L.seconds));
    row("Enemies destroyed", withCommas(L.kills));
    row("Bosses defeated", std::to_string(L.bosses));
    row("Best score", withCommas(L.bestScore));
    row("Best wave", std::to_string(L.bestWave));
    row("Average score", withCommas(L.runs ? L.totalScore / L.runs : 0));
    if (!h.runs.empty()) {
        long long recent = 0;
        int n = 0;
        for (int i = (int)h.runs.size() - 1; i >= 0 && n < 5; i--, n++) recent += h.runs[i].score;
        row("Last 5, average", withCommas(recent / std::max(1, n)));
    }

    panel({tx, 130, tw, 440}, C_PINK);
    text("RECENT RUNS", tx + 24, 148, 22, C_PINK);
    const int per = 9;
    int pages = std::max(1, ((int)h.runs.size() + per - 1) / per);
    histPage = std::min(histPage, pages - 1);
    // columns, right-aligned numbers
    float cDate = tx + 24, cScore = tx + tw * 0.52f, cWave = tx + tw * 0.64f, cKills = tx + tw * 0.76f, cTime = tx + tw * 0.88f,
          cBoss = tx + tw - 24;
    float hy = 190;
    Color hc = fadeC(C_WHITE, 0.45f);
    text("WHEN", cDate, hy, 16, hc);
    text("SCORE", cScore, hy, 16, hc, 2);
    text("WAVE", cWave, hy, 16, hc, 2);
    text("KILLS", cKills, hy, 16, hc, 2);
    text("TIME", cTime, hy, 16, hc, 2);
    text("BOSSES", cBoss, hy, 16, hc, 2);
    if (h.runs.empty()) text("No runs yet. Your games will be listed here.", tx + tw / 2, 330, 22, fadeC(C_WHITE, 0.5f), 1);
    long long best = L.bestScore;
    for (int i = 0; i < per; i++) {
        int idx = (int)h.runs.size() - 1 - (histPage * per + i);
        if (idx < 0) break;
        const RunRecord &r = h.runs[idx];
        float ry = 222 + i * 37.f;
        if (i % 2 == 0) DrawRectangleRec({tx + 12, ry - 5, tw - 24, 34}, fadeC(C_WHITE, 0.04f));
        DrawRectangleRec({tx + 12, ry - 5, 4, 34}, r.mode == 1 ? C_GOLD : DIFFS[r.diff].col);  // difficulty strip
        Color c = r.score == best && best > 0 ? C_YELLOW : C_WHITE;
        text(shortDate(r.when), cDate, ry, 19, fadeC(C_WHITE, 0.7f));
        int rd = std::clamp(r.diff, 0, numDiffs() - 1);
        text(std::string(r.mode == 1 ? "DAILY" : diffShort(rd)) + (r.quit ? " (quit)" : ""), cDate + 132, ry + 3, 14,
             r.mode == 1 ? C_GOLD : DIFFS[rd].col);
        text(withCommas(r.score), cScore, ry, 19, c, 2);
        text(std::to_string(r.wave), cWave, ry, 19, C_CYAN, 2);
        text(std::to_string(r.kills), cKills, ry, 19, C_WHITE, 2);
        text(clockTime(r.seconds), cTime, ry, 19, C_WHITE, 2);
        text(std::to_string(r.bosses), cBoss, ry, 19, r.bosses ? C_PINK : fadeC(C_WHITE, 0.4f), 2);
    }
    MenuAct act = MA_NONE;
    float by = VH - 120.f;
    if (ui.button({VW / 2.f - 440, by, 240, 56}, "< NEWER", C_CYAN, 22, histPage > 0)) histPage--;
    if (ui.button({VW / 2.f - 120, by, 240, 56}, "BACK", C_CYAN)) { go(SC_MAIN); return act; }
    if (ui.button({VW / 2.f + 200, by, 240, 56}, "OLDER >", C_CYAN, 22, histPage < pages - 1)) histPage++;
    text("Colour = difficulty, gold = Daily Rift", tx + 200, 150, 16, fadeC(C_WHITE, 0.5f));
    text("page " + std::to_string(histPage + 1) + " of " + std::to_string(pages), tx + tw - 24, 148, 18, fadeC(C_WHITE, 0.5f), 2);
    if (ui.in.back) go(SC_MAIN);
    return act;
}

// ---------------------------------------------------------------- how to play
MenuAct Menu::helpScreen(Game &g) {
    heading("HOW TO PLAY", 30);
    static const char *tabs[] = {"CONTROLS", "ENEMIES", "BOSSES", "SCORING"};
    float tw = 220, tx = VW / 2.f - 2 * tw - 15;
    for (int i = 0; i < 4; i++) {
        Rectangle r = {tx + i * (tw + 10), 104, tw, 48};
        if (ui.button(r, tabs[i], i == helpTab ? C_YELLOW : C_CYAN, 20)) helpTab = i;
        if (i == helpTab) DrawRectangleRec({r.x + 10, r.y + r.height - 4, r.width - 20, 3}, C_YELLOW);
    }
    float cx = VW / 2.f, top = 180;
    Rectangle area = {cx - 600, top, 1200, 400};
    if (VW < 1300) area = {40, top, VW - 80.f, 400};
    panel(area, C_CYAN);

    auto list = [&](float x, float y, float keyW, const std::vector<std::pair<std::string, std::string>> &rows, float step = 34) {
        for (size_t i = 0; i < rows.size(); i++) {
            text(rows[i].first, x + keyW, y + i * step, 20, C_CYAN, 2);
            text(rows[i].second, x + keyW + 20, y + i * step, 20, fadeC(C_WHITE, 0.85f));
        }
    };
    switch (helpTab) {
        case 0:
            if (g.touchUI) {
                text("TOUCH", area.x + 40, area.y + 24, 22, C_PINK);
                list(area.x + 40, area.y + 66, 200,
                     {{"Left thumb", "Move: touch anywhere on the left and drag"},
                      {"Right thumb", "Aim: drag on the right, fires while you push"},
                      {"DASH", "Dash, brief invulnerability"},
                      {"BOMB", "Clears every enemy bullet"},
                      {"OVER", "Overdrive, when the meter is full"},
                      {"Pause / Back", "Pause menu"}});
                text("Left-handed layout and control size are in Settings.", area.x + 40, area.y + 300, 18, fadeC(C_WHITE, 0.5f));
                text("A gamepad works too.", area.x + 40, area.y + 330, 18, fadeC(C_WHITE, 0.5f));
            } else {
                text("KEYBOARD AND MOUSE", area.x + 40, area.y + 24, 22, C_PINK);
                list(area.x + 40, area.y + 66, 200,
                     {{"WASD / arrows", "Move"}, {"Mouse", "Aim"}, {"Left click / Space", "Fire"},
                      {"Shift / right click", "Dash"}, {"E", "Bomb"}, {"F / middle click", "Overdrive"},
                      {"P / Esc", "Pause"}, {"F11", "Fullscreen"}, {"M", "Mute"}});
                float gx = area.x + area.width / 2 + 60;
                text("GAMEPAD", gx, area.y + 24, 22, C_PINK);
                list(gx, area.y + 66, 160,
                     {{"Left stick", "Move"}, {"Right stick", "Aim and fire"}, {"Right trigger", "Fire"},
                      {"A / LB", "Dash"}, {"B", "Bomb"}, {"Y", "Overdrive"}, {"Start", "Pause"}});
            }
            break;
        case 1: {
            static const struct { int type; const char *name, *desc; } E[] = {
                {E_ROCK, "Rock", "Drifts and splits into smaller rocks"},
                {E_SEEKER, "Seeker", "Homes straight in on you"},
                {E_WEAVER, "Weaver", "Sidesteps your shots, then needs a moment"},
                {E_GUNNER, "Gunner", "Stops, charges, and fires a burst"},
                {E_SPLITTER, "Splitter", "Bursts into a swarm of minis"},
                {E_MINI, "Mini", "Small, fast and fragile"},
                {E_WELL, "Gravity well", "Pulls you, your bullets and the grid"},
            };
            if (samples.empty())
                for (auto &e : E) {
                    Enemy x = g.makeEnemy(e.type, V(0, 0), 0, e.type == E_ROCK ? 2 : 3);
                    x.spawn = 0;
                    samples.push_back(x);
                }
            for (int i = 0; i < 7; i++) {
                int col = i < 4 ? 0 : 1, rowi = i < 4 ? i : i - 4;
                float x = area.x + 60 + col * area.width / 2, y = area.y + 50 + rowi * 88.f;
                Enemy &s = samples[i];
                s.p = V(x + 10, y + 16);
                s.ang += GetFrameTime() * 0.8f;
                if (s.type == E_WELL) {  // in play its pull rings are wide: draw a compact icon here
                    neonCircle(s.p, 16, s.col, 2.5f);
                    for (int k = 0; k < 4; k++) DrawRing(s.p, 25, 28, g.t * -90 + k * 90, g.t * -90 + k * 90 + 50, 10, fadeC(C_PURPLE, 0.7f));
                } else g.drawEnemy(s);
                text(E[i].name, x + 70, y - 2, 24, s.col);
                text(E[i].desc, x + 70, y + 28, 18, fadeC(C_WHITE, 0.75f));
            }
        } break;
        case 2:
            for (int i = 0; i < B_COUNT; i++) {
                float y = area.y + 30 + i * 92.f, x = area.x + 50;
                const Vector2 *shape = i == B_COIL ? TRI : i == B_PRISM ? TRI : HEX;
                int n = (i == B_COIL || i == B_PRISM) ? 3 : 6;
                neonShape(V(x + 20, y + 26), shape, n, g.t * (i % 2 ? -0.8f : 0.8f), 26, BOSSES[i].col, 2.5f);
                text(BOSSES[i].name, x + 80, y + 2, 26, BOSSES[i].col);
                text("wave " + std::to_string(5 * (i + 1)) + ", then every 20 waves", x + 360, y + 8, 18, fadeC(C_WHITE, 0.5f));
                text(BOSSES[i].style, x + 80, y + 38, 19, fadeC(C_WHITE, 0.85f));
            }
            break;
        case 3:
            list(area.x + 40, area.y + 30, 230,
                 {{"Multiplier", "Kills in quick succession raise it, up to x20. Getting hit resets it."},
                  {"Green shards", "Dropped by enemies. They fill the overdrive meter."},
                  {"Overdrive", "Golden piercing fire and double points for a few seconds."},
                  {"W pickup", "Weapon level up, to 5"},
                  {"S pickup", "Shield that absorbs one hit"},
                  {"B pickup", "One more bomb"},
                  {"+ pickup", "Extra life"},
                  {"Upgrades", "Pick one of three cards after waves 2, 5, 7, 10 and so on"},
                  {"Bosses", "Every 5th wave. Worth 5,000 points or more."},
                  {"Medals", "15 goals to chase. Some open new ships in the hangar."},
                  {"Daily Rift", "Two new rules every day, the same for everyone."}},
                 34);
            break;
    }
    MenuAct act = MA_NONE;
    if (ui.button({VW / 2.f - 140, VH - 112.f, 280, 56}, "BACK", C_CYAN)) {
        if (pauseSub == SC_HELP) { pauseSub = SC_NONE; ui.reset(); }
        else go(SC_MAIN);
    } else if (ui.in.back) {
        if (pauseSub == SC_HELP) { pauseSub = SC_NONE; ui.reset(); }
        else go(SC_MAIN);
    }
    if (ui.keyMode && (ui.in.left || ui.in.right)) helpTab = (helpTab + (ui.in.right ? 1 : 3)) % 4;
    return act;
}

// ----------------------------------------------------------------- benchmark
void Bench::start(double now) {
    running = true;
    hasResult = false;
    frame = 0;
    last = now;
    ft.clear();
    ft.reserve(FRAMES);
    peakEnemies = peakBullets = peakParticles = 0;
}

void Bench::finish(int width, int height, int bloom, bool capped) {
    running = false;
    hasResult = !ft.empty();
    if (ft.empty()) return;
    double sum = 0;
    float worst = 0;
    for (float f : ft) { sum += f; worst = std::max(worst, f); }
    std::vector<float> sorted = ft;
    std::sort(sorted.begin(), sorted.end());
    // "1% low": the frame rate of the slowest 1% of frames (average of that tail)
    size_t tail = std::max<size_t>(1, sorted.size() / 100);
    double tailSum = 0;
    for (size_t i = sorted.size() - tail; i < sorted.size(); i++) tailSum += sorted[i];
    res = BenchRecord();
    res.when = (long long)time(nullptr);
    res.avgMs = (float)(sum / ft.size() * 1000);
    res.avgFps = (float)(ft.size() / sum);
    res.lowFps = (float)(tail / tailSum);
    res.worstMs = worst * 1000;
    res.width = width;
    res.height = height;
    res.bloom = bloom;
    res.capped = capped;
}

static const char *BLOOM_NAMES[] = {"Off", "Low", "High"};

MenuAct Menu::benchScreen(Game &g, const BenchLog &bl, Bench &bench) {
    (void)g;
    heading("BENCHMARK", 44);
    MenuAct act = MA_NONE;
    float w = std::min(1100.f, VW - 120.f), x = (VW - w) / 2;
    if (bench.hasResult) {
        const BenchRecord &r = bench.res;
        panel({x, 130, w, 300}, C_YELLOW);
        char buf[64];
        snprintf(buf, sizeof buf, "%.0f", r.avgFps);
        text(buf, x + 220, 150, 120, C_YELLOW, 1);
        text("average FPS", x + 220, 282, 22, fadeC(C_WHITE, 0.6f), 1);
        float sx = x + 440, sw = w - 480;
        float y = 160;
        auto row = [&](const std::string &k, const std::string &v) { statRow(sx, sw, y, k, v, 22); y += 38; };
        snprintf(buf, sizeof buf, "%.0f FPS", r.lowFps); row("1% low", buf);
        snprintf(buf, sizeof buf, "%.2f ms", r.avgMs); row("Average frame time", buf);
        snprintf(buf, sizeof buf, "%.1f ms", r.worstMs); row("Slowest frame", buf);
        row("Resolution", std::to_string(r.width) + " x " + std::to_string(r.height));
        row("Glow", BLOOM_NAMES[r.bloom]);
        row("Peak load", std::to_string(bench.peakEnemies) + " enemies, " + std::to_string(bench.peakBullets) + " bullets, " +
                             std::to_string(bench.peakParticles) + " particles");
        if (r.capped)
            text("This screen limits the frame rate to its refresh rate, so a steady result at that limit means it has room to spare.",
                 VW / 2.f, 445, 17, fadeC(C_WHITE, 0.55f), 1);
    } else {
        panel({x, 130, w, 300}, C_CYAN);
        text("Plays the same heavy 30-second fight every time: wave 14, a crowd of enemies, a bot at the controls,", VW / 2.f, 160, 20,
             fadeC(C_WHITE, 0.85f), 1);
        text("and every effect switched on. The game runs as fast as your device can draw it, then reports", VW / 2.f, 190, 20,
             fadeC(C_WHITE, 0.85f), 1);
        text("the average frame rate and the slowest moments. Your glow setting is used, so you can compare settings.", VW / 2.f, 220,
             20, fadeC(C_WHITE, 0.85f), 1);
        text("Results are kept on this device only.", VW / 2.f, 268, 18, fadeC(C_WHITE, 0.5f), 1);
        text("Esc or Back stops a run early.", VW / 2.f, 296, 18, fadeC(C_WHITE, 0.5f), 1);
        float ty = 340;
        text("PREVIOUS RESULTS", x + 30, ty, 18, C_PINK);
        if (bl.runs.empty()) text("none yet", x + 230, ty, 18, fadeC(C_WHITE, 0.4f));
        else {
            const BenchRecord &r = bl.runs.back();
            char buf[128];
            snprintf(buf, sizeof buf, "last: %.0f FPS average, %.0f FPS 1%% low   (%dx%d, glow %s, %s)", r.avgFps, r.lowFps, r.width, r.height,
                     BLOOM_NAMES[r.bloom], shortDate(r.when).c_str());
            text(buf, x + 230, ty, 18, fadeC(C_WHITE, 0.75f));
            float best = 0;
            for (auto &b : bl.runs) best = std::max(best, b.avgFps);
            snprintf(buf, sizeof buf, "best: %.0f FPS average over %d runs", best, (int)bl.runs.size());
            text(buf, x + 230, ty + 30, 18, fadeC(C_WHITE, 0.55f));
        }
    }
    // recent results table
    if (bench.hasResult && bl.runs.size() > 1) {
        text("EARLIER RUNS", x + 30, 470, 18, C_PINK);
        int shown = 0;
        for (int i = (int)bl.runs.size() - 2; i >= 0 && shown < 2; i--, shown++) {
            const BenchRecord &r = bl.runs[i];
            char buf[128];
            snprintf(buf, sizeof buf, "%s     %.0f FPS average     %.0f FPS 1%% low     glow %s", shortDate(r.when).c_str(), r.avgFps, r.lowFps,
                     BLOOM_NAMES[r.bloom]);
            text(buf, x + 200, 470 + shown * 28.f, 18, fadeC(C_WHITE, 0.7f));
        }
    }
    if (ui.button({VW / 2.f - 300, VH - 120.f, 280, 56}, bench.hasResult ? "RUN AGAIN" : "START", C_YELLOW)) act = MA_BENCH_START;
    if (ui.button({VW / 2.f + 20, VH - 120.f, 280, 56}, "BACK", C_CYAN) || ui.in.back) {
        bench.hasResult = false;
        go(SC_MAIN);
    }
    return act;
}

void Menu::benchOverlay(const Game &g, const Bench &b) {
    (void)g;
    float w = 520, x = VW / 2.f - w / 2, y = VH - 64;
    DrawRectangleRec({x - 10, y - 34, w + 20, 62}, fadeC(C_BG, 0.75f));
    float k = b.frame / (float)Bench::FRAMES;
    float fps = 0;
    int n = 0;
    double s = 0;
    for (int i = (int)b.ft.size() - 1; i >= 0 && n < 30; i--, n++) s += b.ft[i];
    if (n > 0 && s > 0) fps = (float)(n / s);
    char buf[96];
    snprintf(buf, sizeof buf, "BENCHMARK  %.0f%%   %.0f FPS", k * 100, fps);
    text(buf, VW / 2.f, y - 28, 20, C_YELLOW, 1);
    DrawRectangleLinesEx({x, y, w, 12}, 1.5f, fadeC(C_YELLOW, 0.7f));
    DrawRectangleRec({x + 2, y + 2, (w - 4) * k, 8}, C_YELLOW);
}

// --------------------------------------------------------------------- pause
MenuAct Menu::pause(Game &g, Settings &s, bool desktop) {
    g.dim(0.7f);
    if (pauseSub == SC_SETTINGS) {
        if (settingsScreen(g, s, desktop) == MA_SETTINGS_CLOSED) {
            pauseSub = SC_NONE;
            ui.reset();
            return MA_SETTINGS_CLOSED;
        }
        return MA_NONE;
    }
    if (pauseSub == SC_HELP) return helpScreen(g);
    heading("PAUSED", 120);
    MenuAct act = MA_NONE;
    Rectangle b = {VW / 2.f - 180, 250, 360, 58};
    if (ui.button(b, "RESUME", C_YELLOW)) act = MA_RESUME;
    b.y += 70;
    if (ui.button(b, "SETTINGS", C_CYAN)) { pauseSub = SC_SETTINGS; ui.reset(); }
    b.y += 70;
    if (ui.button(b, "HOW TO PLAY", C_CYAN)) { pauseSub = SC_HELP; ui.reset(); }
    b.y += 70;
    if (ui.button(b, "QUIT TO MENU", C_PINK)) act = MA_TO_TITLE;
    if (ui.in.back) act = MA_RESUME;
    char buf[64];
    snprintf(buf, sizeof buf, "Wave %d     Score %s     %s", g.wave, withCommas(g.score).c_str(), clockTime((int)g.playTime).c_str());
    text(buf, VW / 2.f, 560, 20, fadeC(C_WHITE, 0.6f), 1);
    return act;
}

// ----------------------------------------------------------------- game over
MenuAct Menu::over(Game &g) {
    g.dim(0.62f);
    text("GAME OVER", VW / 2.f, 50, 92, C_PINK, 1);
    text(withCommas(g.score), VW / 2.f, 158, 64, C_WHITE, 1);
    if (g.daily) {
        const Profile::Day *d = g.prof.day(g.rules.date);
        if (g.dailyBest) text("NEW BEST TODAY  -  DAILY RIFT " + dateLabel(g.rules.date), VW / 2.f, 232, 26, fmodf(g.t * 3, 1.f) < 0.5f ? C_GOLD : C_YELLOW, 1);
        else text("DAILY RIFT " + dateLabel(g.rules.date) + "  -  today's best " + withCommas(d ? d->score : 0), VW / 2.f, 232, 24, C_GOLD, 1);
    } else if (g.rank == 0) text("NEW HIGH SCORE", VW / 2.f, 232, 28, fmodf(g.t * 3, 1.f) < 0.5f ? C_YELLOW : C_GOLD, 1);
    else if (g.rank > 0) text("#" + std::to_string(g.rank + 1) + " on the board", VW / 2.f, 232, 24, C_YELLOW, 1);
    if (!g.daily && g.startWave0 == 1 && !g.god) {  // the world board: sending, rank, or why not
        online::Status st = online::submitStatus();
        std::string w;
        Color wc = fadeC(C_WHITE, 0.55f);
        if (st == online::ST_LOADING) w = "Sending to the world board...";
        else if (st == online::ST_OK && online::lastRank() > 0) { w = "WORLD RANK #" + std::to_string(online::lastRank()); wc = C_CYAN; }
        else if (st == online::ST_OFFLINE) w = online::lastReason().empty() ? "World board: offline, not sent" : "World board refused: " + online::lastReason();
        if (!w.empty()) text(w, VW / 2.f, 258, 19, wc, 1);
    }
    float acc = g.shotsFired ? 100.f * std::min(1.f, g.shotsHit / (float)(g.shotsFired * std::max(1, g.pl.wlevel))) : 0;
    std::pair<std::string, std::string> stats[] = {{"Wave reached", std::to_string(g.wave)},
                                                   {"Kills", withCommas(g.kills)},
                                                   {"Bosses defeated", std::to_string(g.bossKills)},
                                                   {"Best multiplier", "x" + std::to_string(g.maxMult)},
                                                   {"Hit rate", std::to_string((int)acc) + "%"},
                                                   {"Time survived", clockTime((int)g.playTime)},
                                                   {"Difficulty", g.D().name}};
    for (int i = 0; i < 7; i++) {
        text(stats[i].first, VW / 2.f - 20, 280 + i * 31.f, 22, fadeC(C_WHITE, 0.6f), 2);
        text(stats[i].second, VW / 2.f + 20, 280 + i * 31.f, 22, i == 6 ? g.D().col : C_CYAN);
    }
    if (!g.runMedals.empty()) {
        std::string names;
        for (int m : g.runMedals) names += (names.empty() ? "" : ",  ") + std::string(MEDALS[m].name);
        text((g.runMedals.size() == 1 ? "New medal:  " : "New medals:  ") + names, VW / 2.f, 506, 20, C_GOLD, 1);
    }
    bool ready = g.overScreenT > 1.0f;  // a stray tap from the fight can't skip this screen
    MenuAct act = MA_NONE;
    if (ui.button({VW / 2.f - 300, 546, 280, 58}, g.daily ? "DAILY AGAIN" : "PLAY AGAIN", C_YELLOW, 26, ready)) act = MA_RETRY;
    if (ui.button({VW / 2.f + 20, 546, 280, 58}, "MAIN MENU", C_CYAN, 26, ready)) act = MA_TO_TITLE;
    if (ready && ui.in.back) act = MA_TO_TITLE;
    return act;
}
