// Neon Rift: entry point and platform loop (desktop Linux and Android).
//
//   ./neon_rift                          play
//   ./neon_rift --touch                  desktop with the phone's on-screen controls (mouse = one finger)
//   ./neon_rift --autotest 240 [--god] [--touch] [--wave N] [--shots DIR] [--seed N]
//   ./neon_rift --make-icons DIR         render the app icon at every Android size
//
#include <ctime>

#include "audio.hpp"
#include "bot.hpp"
#include "game.hpp"
#include "platform.hpp"
#include "touch.hpp"

struct Options {
    float autotest = 0;
    bool god = false, touch = false;
    int startWave = 1;
    std::string shots, iconDir;
    unsigned seed = 0;
};

static Options parseArgs(int argc, char **argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        bool more = i + 1 < argc;
        if (a == "--autotest" && more) o.autotest = (float)atof(argv[++i]);
        else if (a == "--god") o.god = true;
        else if (a == "--touch") o.touch = true;
        else if (a == "--wave" && more) o.startWave = std::max(1, atoi(argv[++i]));
        else if (a == "--shots" && more) o.shots = argv[++i];
        else if (a == "--seed" && more) o.seed = (unsigned)atoi(argv[++i]);
        else if (a == "--make-icons" && more) o.iconDir = argv[++i];
        else if (a == "--help" || a == "-h") {
            printf("neon_rift [--touch] [--autotest SECONDS] [--god] [--wave N] [--shots DIR] [--seed N] [--make-icons DIR]\n");
            exit(0);
        }
    }
    return o;
}

// The launcher icon: the player's ship on the neon grid, rendered through the same bloom as the game.
static void makeIcons(PostFX &fx, const std::string &dir) {
    Game g;
    g.grid.init();
    for (int i = 0; i < 40; i++) g.grid.update(1 / 60.f);
    fx.beginScene();
    BeginBlendMode(BLEND_ADDITIVE);
    g.grid.draw(C_GRID);
    EndBlendMode();
    Vector2 c = V(VW / 2.f, VH / 2.f);
    DrawCircleV(c, 300, fadeC(C_BG, 0.7f));
    neonShape(c, HEX, 6, 0, 300, C_PINK, 14);
    neonShape(c + V(0, 44), SHIP, 4, -PI / 2, 11, C_CYAN, 13);  // +44: the ship outline spans -22..14 along its nose axis
    fx.endScene(0.004f, 0);
    Image img = LoadImageFromTexture(fx.out.texture);
    ImageFlipVertical(&img);
    ImageCrop(&img, {VW / 2.f - VH / 2.f, 0, (float)VH, (float)VH});
    MakeDirectory(dir.c_str());
    const struct { const char *name; int px; } sizes[] = {{"mdpi", 48}, {"hdpi", 72}, {"xhdpi", 96}, {"xxhdpi", 144}, {"xxxhdpi", 192}, {"512", 512}};
    for (auto &s : sizes) {
        Image copy = ImageCopy(img);
        ImageResize(&copy, s.px, s.px);
        std::string path = dir + "/icon_" + s.name + ".png";
        ExportImage(copy, path.c_str());
        printf("icon: %s\n", path.c_str());
        UnloadImage(copy);
    }
    UnloadImage(img);
}

int main(int argc, char **argv) {
    Options opt = parseArgs(argc, argv);
    const bool test = opt.autotest > 0;
    rng.seed(opt.seed ? opt.seed : (test ? 42u : (unsigned)time(nullptr)));

    // No MSAA on Android: GPUs without a multisampled EGL config fail to create a surface at all (black screen).
    // The bloom pass already softens edges there.
    unsigned flags = 0;
    if (!isAndroid()) flags |= FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    if (!test) flags |= FLAG_VSYNC_HINT;
    SetConfigFlags(flags);
    SetTraceLogLevel(LOG_WARNING);
    if (isAndroid()) InitWindow(0, 0, "Neon Rift");  // 0,0 = the whole screen
    else InitWindow(1280, 720, "Neon Rift");
    SetWindowMinSize(640, 360);
    SetExitKey(KEY_NULL);
    if (!test) SetTargetFPS(isAndroid() ? 60 : 144);

    InitAudioDevice();
    gAudio = IsAudioDeviceReady();
    AudioStream music{};
    if (gAudio) {
        buildSfx();
        buildMusic();
        SetAudioStreamBufferSizeDefault(4096);
        music = LoadAudioStream(SR, 16, 1);
        SetAudioStreamCallback(music, musicCallback);
        PlayAudioStream(music);
    }
    if (test) { gSfxVol = 0; gMusicVol = 0; }
    platformInit(gAudio ? &music : nullptr);

    loadFont();
    PostFX fx;
    fx.init();
    if (!opt.iconDir.empty()) {
        makeIcons(fx, opt.iconDir);
        fx.unload();
        CloseWindow();
        return 0;
    }

    static Game g;
    g.god = opt.god;
    g.touchUI = opt.touch || isAndroid();
    if (!g.touchUI) HideCursor();
    g.scorePath = dataDir() + (test ? "neon_rift_scores_test.txt" : "neon_rift_scores.txt");
    g.loadScores();
    g.grid.init();
    TouchControls tc;
    BotFingers fingers;

    bool muted = false, quit = false, fullscreenToggled = false, wasFocused = true;
    // autotest bookkeeping
    float simT = 0, botDash = 0, nextShot = 0, shotEvery = opt.autotest / 6, titleT = 0;
    int titleShots = 0, frames = 0, bossShots = 0, deaths = 0, games = 1, maxWave = 0, maxEnemies = 0, maxParts = 0, maxEB = 0;
    int touchFireFrames = 0, touchMoveFrames = 0, touchDashes = 0;
    bool upgradeShot = false, overShot = false, nanFail = false, wasAlive = true;
    double frameAccum = 0, prevTime = GetTime();
    if (!opt.shots.empty()) MakeDirectory(opt.shots.c_str());
    if (test) printf("autotest: %.0f s simulated, god=%d, touch=%d, start wave %d\n", opt.autotest, opt.god, g.touchUI, opt.startWave);

    while (!quit && !WindowShouldClose()) {
        float rdt = test ? 1 / 60.f : std::min(GetFrameTime(), 1 / 20.f);
        g.t += rdt;
        frames++;

        float scale = std::min(GetScreenWidth() / (float)VW, GetScreenHeight() / (float)VH);
        Vector2 offs = V((GetScreenWidth() - VW * scale) / 2, (GetScreenHeight() - VH * scale) / 2);
        Vector2 m = (GetMousePosition() - offs) * (1 / scale);
        g.mouse = V(clampf(m.x, 0, VW), clampf(m.y, 0, VH));

        if (IsKeyPressed(KEY_F11) || ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER))) {
            ToggleBorderlessWindowed();
            fullscreenToggled = !fullscreenToggled;
        }
        if (IsKeyPressed(KEY_M)) { muted = !muted; SetMasterVolume(muted ? 0 : 1); }

        // pause only on the moment focus is lost, so a compositor that misreports focus can't lock the game
        bool focused = IsWindowFocused();
        bool focusLost = wasFocused && !focused && !fullscreenToggled;
        wasFocused = focused;
        bool gp = IsGamepadAvailable(0);
        auto gpPressed = [&](int b) { return gp && IsGamepadButtonPressed(0, b); };
        bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || gpPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) ||
                       gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        bool tap = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);  // a finger tap on Android arrives as a left click
        bool back = IsKeyPressed(KEY_BACK);                  // Android back gesture / button

        // music layering follows the game state
        if (g.state == S_TITLE) { gDr = 0; gBa = 0.7f; gAr = 1; }
        else if (g.state == S_PLAY && !g.paused) { gDr = 1; gBa = 1; gAr = g.boss.active ? 1.f : 0.85f; }
        else if (g.state == S_UPGRADE) { gDr = 0.25f; gBa = 0.8f; gAr = 1; }
        else { gDr = 0; gBa = 0.5f; gAr = 0.6f; }

        switch (g.state) {
            case S_TITLE: {
                g.updateFx(rdt);
                g.titleT -= rdt;
                if (g.titleT <= 0) {
                    g.titleT = frand(0.5f, 1.3f);
                    Vector2 q = V(frand(100, VW - 100), frand(100, VH - 100));
                    Color c = chance(0.5f) ? C_PINK : (chance(0.5f) ? C_CYAN : C_YELLOW);
                    g.explode(q, c, 50, 350, 1.0f);
                    g.ring(q, 5, 150, 0.6f, c, 3);
                    g.grid.impulse(q, 900, 300);
                }
                bool start = confirm || tap;
                if (test) { titleT += rdt; start = titleT > 1.0f; }
                if (start) { g.newGame(opt.startWave); tc.reset(); }
                if (IsKeyPressed(KEY_ESCAPE) || back) quit = true;
            } break;
            case S_PLAY: {
                if (g.paused) {
                    g.updateFx(rdt * 0.2f);
                    if (back || IsKeyPressed(KEY_Q)) { g.paused = false; g.state = S_TITLE; g.clearWorld(); break; }
                    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) || gpPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) || (g.touchUI && tap)) {
                        g.paused = false;
                        tc.reset();
                    }
                    break;
                }
                Input in;
                if (g.touchUI) {
                    std::vector<TouchPt> pts;
                    if (test) pts = fingers.make(botInput(g, botDash), tc);
                    else pts = readTouches(scale, offs);
                    tc.update(pts);
                    in = tc.input();
                    if (test) {
                        touchFireFrames += in.fire;
                        touchMoveFrames += len2(in.move) > 0.01f;
                        touchDashes += in.dash;
                    }
                } else if (test) in = botInput(g, botDash);
                else {
                    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) in.move.y -= 1;
                    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) in.move.y += 1;
                    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) in.move.x -= 1;
                    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) in.move.x += 1;
                    in.aim = g.mouse - g.pl.p;
                    in.fire = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_SPACE);
                    in.dash = IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
                    in.bomb = IsKeyPressed(KEY_E);
                    in.over = IsKeyPressed(KEY_F) || IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE);
                    if (gp) {
                        Vector2 ls = V(GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X), GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y));
                        Vector2 rs = V(GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X), GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y));
                        if (len(ls) > 0.2f) in.move = ls;
                        if (len(rs) > 0.3f) { in.aim = rs; in.fire = true; g.mouse = g.pl.p + norm(rs) * 120; }
                        if (GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.3f) in.fire = true;
                        in.dash |= gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || gpPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
                        in.bomb |= gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
                        in.over |= gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
                    }
                }
                bool wantPause = IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) || back || gpPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) ||
                                 focusLost || (g.touchUI && tc.pause.pressed);
                if (!test && wantPause) { g.paused = true; break; }
                g.timeScale += (1 - g.timeScale) * std::min(1.f, rdt * 2.2f);
                if (g.freezeT > 0) g.freezeT -= rdt;
                else {
                    float dt = rdt * g.timeScale;
                    g.update(dt, in);
                    g.updateFx(dt);
                }
            } break;
            case S_UPGRADE: {
                g.updateFx(rdt);
                g.upgT += rdt;
                for (int i = 0; i < 3; i++)
                    if (CheckCollisionPointRec(g.mouse, g.cardRect(i)) && len2(GetMouseDelta()) > 0) g.cardSel = i;
                if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)) g.cardSel = (g.cardSel + 2) % 3;
                if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) g.cardSel = (g.cardSel + 1) % 3;
                int pick = -1;
                if (g.upgT > 0.6f) {
                    for (int i = 0; i < 3; i++)
                        if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) pick = i;
                    if (confirm) pick = g.cardSel;
                    if (tap)
                        for (int i = 0; i < 3; i++) if (CheckCollisionPointRec(g.mouse, g.cardRect(i))) pick = i;
                    if (test && g.upgT > 1.0f) pick = irand(0, 2);
                }
                if (pick >= 0) { g.applyUpgrade(g.cards[pick]); tc.reset(); }
            } break;
            case S_OVER: {
                g.updateFx(rdt);
                g.overScreenT += rdt;
                if (confirm || (g.touchUI && tap && g.overScreenT > 1.0f)) { g.newGame(1); tc.reset(); }
                else if (IsKeyPressed(KEY_ESCAPE) || back) { g.state = S_TITLE; g.clearWorld(); }
            } break;
        }

        // ---------------- render
        Camera2D cam{};
        cam.zoom = 1;
        if (g.shake > 0) { cam.offset = V(frand(-g.shake, g.shake), frand(-g.shake, g.shake)) * 0.6f; cam.rotation = frand(-g.shake, g.shake) * 0.02f; }
        fx.beginScene();
        BeginMode2D(cam);
        g.drawWorld();
        EndMode2D();
        if (g.state == S_PLAY || g.state == S_UPGRADE) g.drawHUD();
        if (g.state == S_PLAY && g.touchUI && !g.paused) tc.draw(g);
        if (g.state == S_TITLE) g.drawTitle();
        if (g.state == S_UPGRADE) g.drawUpgrade();
        if (g.state == S_OVER) g.drawOver();
        if (g.state == S_PLAY && g.paused) g.drawPause();
        if (!g.touchUI && (!test || g.state == S_PLAY)) g.drawCrosshair();
        fx.endScene(g.aberr, g.flash);
        BeginDrawing();
        fx.present(scale, offs);
        EndDrawing();

        // ---------------- autotest bookkeeping
        if (test) {
            double now = GetTime();
            if (frames > 5) frameAccum += now - prevTime;
            prevTime = now;
            if (!finite2(g.pl.p)) nanFail = true;
            for (auto &e : g.enemies) if (!finite2(e.p)) nanFail = true;
            for (auto &b : g.ebullets) if (!finite2(b.p)) nanFail = true;
            maxEnemies = std::max(maxEnemies, (int)g.enemies.size());
            maxParts = std::max(maxParts, (int)g.parts.size());
            maxEB = std::max(maxEB, (int)g.ebullets.size());
            maxWave = std::max(maxWave, g.wave);
            if (g.state == S_PLAY && wasAlive && !g.pl.alive) deaths++;
            wasAlive = g.pl.alive || g.state != S_PLAY;
            if (!opt.shots.empty()) {
                auto shot = [&](const std::string &name) {
                    fx.saveShot(opt.shots + "/" + name);
                    printf("  screenshot: %s/%s\n", opt.shots.c_str(), name.c_str());
                };
                if (g.state == S_TITLE && titleT > 0.8f && titleShots == 0) { shot("0_title.png"); titleShots++; }
                if (g.state == S_PLAY && simT >= nextShot && simT > 3) {
                    shot("play_" + std::to_string((int)simT) + "s_wave" + std::to_string(g.wave) + ".png");
                    nextShot = simT + shotEvery;
                }
                if (g.boss.active && g.boss.enter <= 0 && !g.boss.dying && bossShots < 2 && fmodf(g.boss.t, 4.f) < rdt && g.boss.t > 4) {
                    shot("boss_" + std::to_string(bossShots) + ".png");
                    bossShots++;
                }
                if (g.state == S_UPGRADE && !upgradeShot && g.upgT > 0.8f) { shot("upgrade.png"); upgradeShot = true; }
                if (g.state == S_OVER && !overShot) { shot("gameover.png"); overShot = true; }
            }
            if (g.state == S_OVER) { games++; g.newGame(1); tc.reset(); }
            if (g.state != S_TITLE) simT += rdt;
            if (simT >= opt.autotest || nanFail) quit = true;
        }
    }

    if (test) {
        double avg = frameAccum / std::max(1, frames - 5);
        bool touchFail = g.touchUI && (touchFireFrames == 0 || touchMoveFrames == 0);
        printf("autotest result: %s\n", nanFail ? "FAIL (non-finite position)" : touchFail ? "FAIL (touch controls produced no input)" : "PASS");
        printf("  simulated %.0f s over %d frames, avg frame %.2f ms (%.0f fps uncapped)\n", simT, frames, avg * 1000, avg > 0 ? 1 / avg : 0);
        printf("  furthest wave %d, current score %lld, kills %d, deaths %d, runs %d\n", maxWave, g.score, g.kills, deaths, games);
        printf("  peaks: enemies %d, enemy bullets %d, particles %d\n", maxEnemies, maxEB, maxParts);
        if (g.touchUI) printf("  touch input: %d frames firing, %d frames moving, %d dashes\n", touchFireFrames, touchMoveFrames, touchDashes);
        printf("  upgrades taken:");
        for (int i = 0; i < U_COUNT; i++) if (g.upgLv[i]) printf(" %s x%d,", UPG[i].name, g.upgLv[i]);
        printf("\n  audio device: %s\n", gAudio ? "ok" : "none");
        nanFail |= touchFail;
    }

    fx.unload();
    if (gFontOwned) UnloadFont(gFont);
    if (gAudio) {
        StopAudioStream(music);
        UnloadAudioStream(music);
        unloadSfx();
        CloseAudioDevice();
    }
    CloseWindow();
    return nanFail ? 2 : 0;
}
