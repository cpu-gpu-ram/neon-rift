#include "common.hpp"

std::mt19937 rng(1234567u);
int VW = 1280;
float AR = 1280 - 22;

int virtualWidthFor(int screenW, int screenH) {
    if (screenW <= 0 || screenH <= 0) return 1280;
    int w = (int)lroundf(VH * (float)screenW / (float)screenH / 16.f) * 16;  // multiple of 16
    return std::max(1280, std::min(1760, w));  // 1760 = 22:9
}

void setVirtualWidth(int w) {
    VW = w;
    AR = VW - 22.f;
}

// Colour-blind palettes. Each was picked by simulating that kind of colour blindness (Machado et al. 2009) and
// pushing apart the two colours hardest to tell apart. Normal: the worst pair under red-green blindness is
// 7 apart (CIELAB delta E, about "the same colour"); the red-green palette makes it 41. Blue-yellow: 10 to 41.
// Every colour keeps a channel at 200+ so it still glows on the dark background.
const char *paletteName(int p) {
    static const char *names[PAL_COUNT] = {"Normal", "Red-green", "Blue-yellow"};
    return names[p >= 0 && p < PAL_COUNT ? p : 0];
}

void applyPalette(int p) {
    struct Pal { Color cyan, pink, yellow, green, orange, purple, mini, blue, gold; };
    static const Pal pals[PAL_COUNT] = {
        {{70, 235, 255, 255}, {255, 60, 170, 255}, {255, 215, 70, 255}, {90, 255, 140, 255}, {255, 115, 50, 255},
         {175, 100, 255, 255}, {255, 120, 235, 255}, {110, 150, 255, 255}, {255, 190, 40, 255}},
        {{139, 201, 255, 255}, {210, 44, 106, 255}, {255, 255, 34, 255}, {229, 255, 151, 255}, {221, 93, 0, 255},
         {97, 0, 255, 255}, {192, 255, 231, 255}, {72, 103, 208, 255}, {252, 255, 0, 255}},
        {{221, 253, 255, 255}, {249, 0, 32, 255}, {248, 212, 36, 255}, {38, 255, 32, 255}, {232, 125, 41, 255},
         {117, 12, 211, 255}, {203, 22, 255, 255}, {106, 115, 255, 255}, {255, 208, 83, 255}},
    };
    const Pal &q = pals[p >= 0 && p < PAL_COUNT ? p : 0];
    C_CYAN = q.cyan; C_PINK = q.pink; C_YELLOW = q.yellow; C_GREEN = q.green; C_ORANGE = q.orange;
    C_PURPLE = q.purple; C_MINI = q.mini; C_BLUE = q.blue; C_GOLD = q.gold;
}
