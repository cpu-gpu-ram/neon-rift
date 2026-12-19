// Menus: a small immediate-mode widget set (buttons, sliders, toggles, choices) that works the same with
// mouse, touch, keyboard and gamepad, and every menu screen built from it.
#pragma once
#include "game.hpp"
#include "settings.hpp"

extern const char *VERSION;  // "1.5.0", shown on the title and sent with world-board scores

struct UIInput {
    Vector2 pointer{0, 0};      // mouse or finger, in game units
    bool moved = false;         // pointer moved this frame (mouse hover moves the focus)
    bool press = false, held = false, release = false;
    float wheel = 0;
    bool up = false, down = false, left = false, right = false, confirm = false, back = false;
    bool touch = false;         // touch screen: no hover, bigger targets
};

struct UI {
    UIInput in;
    int focus = 0, count = 0, lastCount = 0;
    int pressed = -1;      // widget the pointer went down on
    bool keyMode = false;  // last input came from keys or a gamepad: show the focus highlight
    float t = 0;

    void begin(const UIInput &i, float time);
    void end();
    void reset();  // call when the screen changes, so a press on one screen can't activate the next
    bool button(Rectangle r, const std::string &label, Color c, float size = 26, bool enabled = true);
    bool slider(Rectangle r, const std::string &label, int &v, int lo, int hi, const std::string &valueText);
    bool toggle(Rectangle r, const std::string &label, bool &v);
    bool choice(Rectangle r, const std::string &label, int &v, const char *const *names, int n);

  private:
    int next() { return count++; }
    bool inside(Rectangle r) const { return CheckCollisionPointRec(in.pointer, r); }
    bool track(int id, Rectangle r);  // focus and press bookkeeping; true while highlighted
    void frame(Rectangle r, Color c, bool hl);
};

enum Screen { SC_NONE, SC_MAIN, SC_SETTINGS, SC_HISTORY, SC_HELP, SC_BENCH, SC_HANGAR, SC_DAILY, SC_WORLD };
enum MenuAct { MA_NONE, MA_PLAY, MA_QUIT, MA_RESUME, MA_TO_TITLE, MA_RETRY, MA_BENCH_START, MA_SETTINGS_CLOSED, MA_DAILY };

// The benchmark: a fixed, repeatable heavy fight, simulated at exactly 60 steps per second of game time
// however fast the device draws, so every run does the same work. Real frame times are measured.
struct Bench {
    static constexpr int FRAMES = 1800;  // 30 s of game time
    static constexpr int WARMUP = 30;
    bool running = false, hasResult = false;
    int frame = 0;
    double last = 0;
    std::vector<float> ft;  // real frame times, seconds
    int peakEnemies = 0, peakBullets = 0, peakParticles = 0;
    BenchRecord res;
    void start(double now);
    void finish(int width, int height, int bloom, bool capped);  // fills res from ft
};

struct Menu {
    UI ui;
    Screen screen = SC_MAIN;    // which menu screen shows while the game is on the title
    Screen pauseSub = SC_NONE;  // settings or help opened from the pause menu
    int helpTab = 0, histPage = 0, hangarTab = 0, shipPage = 0, plugSel = 0;
    float idleT = 0;             // seconds on the main menu with no input: the arcade attract loop
    std::vector<Enemy> samples;  // enemies drawn on the help screen

    void go(Screen s);
    // Everything reached from the title. canQuit: show a QUIT button.
    MenuAct title(Game &g, Settings &s, const History &h, const BenchLog &bl, Bench &bench, bool canQuit, bool desktop);
    MenuAct pause(Game &g, Settings &s, bool desktop);
    MenuAct over(Game &g);
    void benchOverlay(const Game &g, const Bench &b);

  private:
    MenuAct mainScreen(Game &g, const History &h, bool canQuit);
    MenuAct settingsScreen(Game &g, Settings &s, bool desktop);
    MenuAct historyScreen(Game &g, const History &h);
    MenuAct helpScreen(Game &g);
    MenuAct benchScreen(Game &g, const BenchLog &bl, Bench &bench);
    MenuAct hangarScreen(Game &g);
    void pluginsTab(Game &g);
    MenuAct dailyScreen(Game &g);
    MenuAct worldScreen(Game &g, Settings &s, bool desktop);
    bool editingName = false;    // world board: typing a pilot name (keyboard)
    std::string nameDraft;
};

// Lifetime totals over every recorded run.
struct Lifetime {
    int runs = 0, kills = 0, bosses = 0, bestWave = 0;
    long long bestScore = 0, totalScore = 0, seconds = 0;
};
Lifetime lifetime(const History &h);
