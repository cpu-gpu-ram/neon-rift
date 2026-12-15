// Shared math, colours, random numbers and screen constants.
#pragma once
#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <utility>
#include <vector>

// ------------------------------------------------------------------ math ---
static inline Vector2 V(float x, float y) { return {x, y}; }
static inline Vector2 operator+(Vector2 a, Vector2 b) { return {a.x + b.x, a.y + b.y}; }
static inline Vector2 operator-(Vector2 a, Vector2 b) { return {a.x - b.x, a.y - b.y}; }
static inline Vector2 operator*(Vector2 a, float s) { return {a.x * s, a.y * s}; }
static inline Vector2 &operator+=(Vector2 &a, Vector2 b) { a.x += b.x; a.y += b.y; return a; }
static inline Vector2 &operator-=(Vector2 &a, Vector2 b) { a.x -= b.x; a.y -= b.y; return a; }
static inline Vector2 &operator*=(Vector2 &a, float s) { a.x *= s; a.y *= s; return a; }
static inline float len2(Vector2 a) { return a.x * a.x + a.y * a.y; }
static inline float len(Vector2 a) { return sqrtf(len2(a)); }
static inline Vector2 norm(Vector2 a) { float l = len(a); return l > 1e-6f ? a * (1.0f / l) : V(0, 0); }
static inline Vector2 dirv(float a) { return {cosf(a), sinf(a)}; }
static inline float dist(Vector2 a, Vector2 b) { return len(a - b); }
static inline float dist2(Vector2 a, Vector2 b) { return len2(a - b); }
static inline float angOf(Vector2 a) { return atan2f(a.y, a.x); }
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float angDiff(float from, float to) { return remainderf(to - from, 2 * PI); }
static inline bool finite2(Vector2 a) { return std::isfinite(a.x) && std::isfinite(a.y); }

// Local time from a unix time. localtime_r doesn't exist on Windows, which has localtime_s with the
// arguments swapped.
#include <ctime>
inline void localTimeOf(const time_t *t, std::tm *out) {
#ifdef _WIN32
    localtime_s(out, t);
#else
    localtime_r(t, out);
#endif
}

extern std::mt19937 rng;
inline float frand(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
inline int irand(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }
inline bool chance(float p) { return frand(0, 1) < p; }

// --------------------------------------------------------------- colours ---
static const Color C_BG = {5, 6, 16, 255};
// The game colours are variables so the colour-blind palettes (Settings > Colours) can swap them.
// Keep reading them at draw time; a copy taken once at start-up won't follow a palette change.
inline Color C_CYAN = {70, 235, 255, 255};
inline Color C_PINK = {255, 60, 170, 255};
inline Color C_YELLOW = {255, 215, 70, 255};
inline Color C_GREEN = {90, 255, 140, 255};
inline Color C_ORANGE = {255, 115, 50, 255};
inline Color C_PURPLE = {175, 100, 255, 255};
inline Color C_MINI = {255, 120, 235, 255};
inline Color C_BLUE = {110, 150, 255, 255};
static const Color C_WHITE = {240, 245, 255, 255};
inline Color C_GOLD = {255, 190, 40, 255};
static const Color C_GRID = {30, 50, 130, 255};

enum Palette { PAL_NORMAL, PAL_RED_GREEN, PAL_BLUE_YELLOW, PAL_COUNT };
const char *paletteName(int p);
void applyPalette(int p);  // sets the C_ colours above

// Settings > "Flashes on big hits" off also calms the boss death strobe.
inline bool g_calmFlashes = false;
// 0..1 flicker used for dying bosses; a steady 0.5 when flashes are turned off.
inline float strobe(float t) { return g_calmFlashes ? 0.5f : fmodf(t * 8, 1.f); }

inline Color fadeC(Color c, float a) { c.a = (unsigned char)(clampf(a, 0, 1) * 255); return c; }
inline Color mixC(Color a, Color b, float t) {
    t = clampf(t, 0, 1);
    return {(unsigned char)lerpf(a.r, b.r, t), (unsigned char)lerpf(a.g, b.g, t),
            (unsigned char)lerpf(a.b, b.b, t), (unsigned char)lerpf(a.a, b.a, t)};
}

// ---------------------------------------------------------------- screen ---
// The game is drawn in a virtual space 720 units tall. Its width follows the screen's shape
// (1280 on 16:9, about 1600 on a 20:9 phone) so the playfield fills the display with no black bars.
constexpr int VH = 720;
extern int VW;
extern float AR;  // right arena bound, VW - 22
static const float AL = 22, AT = 22, AB = VH - 22;  // arena bounds
// Width for a screen of the given pixel size: matches its aspect ratio, kept between 16:9 and 22:9.
int virtualWidthFor(int screenW, int screenH);
void setVirtualWidth(int w);
