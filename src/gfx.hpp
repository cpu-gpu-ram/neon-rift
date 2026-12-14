// Text, neon line drawing, the ripple grid and the bloom post-processing chain.
#pragma once
#include "common.hpp"

extern Font gFont, gFontBig;  // the same face at two atlas sizes: small text stays sharp, titles stay crisp
extern bool gFontOwned;
extern float gTextScale;       // screen pixels per game unit in the scene buffer, picks the atlas
void loadFont();
void unloadFont();
// align: 0 left, 1 centre, 2 right
void text(const std::string &s, float x, float y, float size, Color c, int align = 0);
void neonLine(Vector2 a, Vector2 b, Color c, float w);
void neonShape(Vector2 c, const Vector2 *pts, int n, float ang, float sc, Color col, float w);
void neonCircle(Vector2 c, float r, Color col, float w);

// a spring-mass background grid that ripples from explosions and bends around wells
struct Grid {
    static const int SP = 32;
    int cols = VW / SP + 1, rows = VH / SP + 1;
    std::vector<Vector2> p, v, a;
    void init() {
        cols = (VW + SP - 1) / SP + 1;  // the screen width can change, so size the grid on every init
        rows = VH / SP + 1;
        p.clear(); v.clear(); a.clear();
        for (int y = 0; y < rows; y++)
            for (int x = 0; x < cols; x++) {
                Vector2 q = V((float)x * SP, (float)y * SP);
                p.push_back(q); a.push_back(q); v.push_back(V(0, 0));
            }
    }
    void impulse(Vector2 c, float force, float radius) {
        float r2 = radius * radius;
        for (size_t i = 0; i < p.size(); i++) {
            Vector2 d = p[i] - c;
            float l2 = len2(d);
            if (l2 < r2 && l2 > 1) {
                float l = sqrtf(l2);
                v[i] += d * (force * (1 - l / radius) / l);
            }
        }
    }
    void update(float dt) {
        for (int y = 0; y < rows; y++)
            for (int x = 0; x < cols; x++) {
                int i = y * cols + x;
                if (x == 0 || y == 0 || x == cols - 1 || y == rows - 1) { p[i] = a[i]; v[i] = V(0, 0); continue; }
                Vector2 nb = (p[i - 1] + p[i + 1] + p[i - cols] + p[i + cols]) * 0.25f;
                Vector2 acc = (a[i] - p[i]) * 38.f + (nb - p[i]) * 60.f - v[i] * 5.5f;
                v[i] += acc * dt;
            }
        for (size_t i = 0; i < p.size(); i++) {
            p[i] += v[i] * dt;
            Vector2 off = p[i] - a[i];
            float l = len(off);
            if (l > 26) p[i] = a[i] + off * (26 / l);
        }
    }
    void draw(Color base) {
        for (int y = 0; y < rows; y++)
            for (int x = 0; x < cols; x++) {
                int i = y * cols + x;
                float disp = len(p[i] - a[i]);
                Color c = mixC(base, C_CYAN, disp / 22.f);
                bool major = (x % 4 == 0);
                bool majorY = (y % 4 == 0);
                if (x + 1 < cols) DrawLineEx(p[i], p[i + 1], majorY ? 1.6f : 1.0f, fadeC(c, majorY ? 0.55f : 0.32f));
                if (y + 1 < rows) DrawLineEx(p[i], p[i + cols], major ? 1.6f : 1.0f, fadeC(c, major ? 0.55f : 0.32f));
            }
    }
};

static const Vector2 SHIP[4] = {{22, 0}, {-14, -13}, {-7, 0}, {-14, 13}};
static const Vector2 DIAMOND[4] = {{1, 0}, {0, 0.62f}, {-1, 0}, {0, -0.62f}};
static const Vector2 SQUARE[4] = {{0.75f, 0.75f}, {-0.75f, 0.75f}, {-0.75f, -0.75f}, {0.75f, -0.75f}};
static const Vector2 TRI[3] = {{1.1f, 0}, {-0.7f, 0.8f}, {-0.7f, -0.8f}};
static const Vector2 HEX[6] = {{1, 0}, {0.5f, 0.866f}, {-0.5f, 0.866f}, {-1, 0}, {-0.5f, -0.866f}, {0.5f, -0.866f}};

// Renders the game into a buffer at the screen's own resolution (capped at 1.5x the 720-unit game space),
// adds bloom + chromatic aberration, then fits it to the window. Draw inside beginScene/endScene with
// a camera from camera(), so game units map to buffer pixels.
struct PostFX {
    float rs = 1;      // buffer pixels per game unit
    int pw = 0, ph = 0;  // buffer size in pixels
    Camera2D camera(Vector2 shake = {0, 0}, float rot = 0) const;
    Shader bright{}, blur{}, comp{};
    int locDir = -1, locBloom = -1, locAberr = -1, locFlash = -1, locBloomStr = -1;
    RenderTexture2D scene{}, bloomA{}, bloomB{}, out{};
    void init(float renderScale = 1);
    void unload();
    void beginScene();                    // everything drawn until endScene() lands in the scene buffer
    void endScene(float aberr, float flash, int bloomLevel = 2);  // bloomLevel: 0 off, 1 low, 2 high
    void present(float scale, Vector2 offs);  // call between BeginDrawing/EndDrawing
    void saveShot(const std::string &path);
};
