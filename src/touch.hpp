// On-screen twin-stick controls for touch screens (Android, or desktop with --touch).
// Left side of the screen: a floating move stick. Right side: a floating aim stick that fires while pushed.
#pragma once
#include "game.hpp"

struct TouchPt {
    int id;
    Vector2 p;  // in game units (VW x 720)
};

struct TouchControls {
    struct Btn {
        Vector2 c;
        float r;
        const char *label;
        int id = -1;          // finger holding it, -1 if none
        bool pressed = false; // true only on the frame it was touched
    };
    float R = 80;  // stick throw radius
    Btn dash{{0, 0}, 60, "DASH"};
    Btn over{{0, 0}, 46, "OVER"};
    Btn bomb{{0, 0}, 52, "BOMB"};
    Btn pause{{318.f, 56.f}, 28, ""};
    Vector2 moveHome{0, 0}, aimHome{0, 0};  // where the idle sticks are drawn
    bool leftHanded = false;
    TouchControls() { layout(1, false); }
    // Places everything for the current screen width. size scales the sticks and buttons;
    // leftHanded mirrors the layout so the move stick is on the right.
    void layout(float size, bool leftHanded);
    int moveId = -1, aimId = -1;
    Vector2 moveO{0, 0}, moveC{0, 0}, aimO{0, 0}, aimC{0, 0}, lastAim{0, -1};

    void reset();
    void update(const std::vector<TouchPt> &pts);  // once per frame, with every finger currently down
    Input input() const;
    void draw(const Game &g) const;
};

// Current fingers from the OS, mapped from window pixels into game coordinates.
std::vector<TouchPt> readTouches(float scale, Vector2 offs);

// Turns the test bot's intent into finger positions, so autotest exercises the real touch path.
struct BotFingers {
    bool moving = false, aiming = false;
    std::vector<TouchPt> make(const Input &in, const TouchControls &tc);
};
