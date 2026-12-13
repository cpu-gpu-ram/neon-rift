// Synthesised sound effects and the layered music loop. No audio files are used.
#pragma once
#include "common.hpp"
#include <atomic>

constexpr int SR = 44100;
extern float gSfxVol;
extern bool gAudio;
extern std::atomic<float> gDr, gBa, gAr, gMusicVol;  // music layer targets: drums, bass, arpeggio, master

struct Sfx {
    std::vector<Sound> pool;
    int idx = 0;
    void play(float vol = 1, float pitch = 1) {
        if (pool.empty()) return;
        Sound &s = pool[idx];
        idx = (idx + 1) % (int)pool.size();
        SetSoundVolume(s, clampf(vol * gSfxVol, 0, 1));
        SetSoundPitch(s, pitch);
        PlaySound(s);
    }
    void unload() {
        for (size_t i = 1; i < pool.size(); i++) UnloadSoundAlias(pool[i]);
        if (!pool.empty()) UnloadSound(pool[0]);
        pool.clear();
    }
};

struct Sounds {
    Sfx shoot, hit, explode, bigboom, pickup, power, dash, hurt, bomb, alarm, shard, spawn, eshot, select, shield, deflect;
};
extern Sounds snd;

void buildSfx();
void unloadSfx();
void buildMusic();
void musicCallback(void *buffer, unsigned int frames);
