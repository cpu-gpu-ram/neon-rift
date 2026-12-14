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
