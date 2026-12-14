// Synthesised sound effects and the layered music loop. No audio files are used.
#pragma once
#include "common.hpp"
#include <atomic>

constexpr int SR = 44100;
extern float gSfxVol;
extern bool gAudio;
extern std::atomic<float> gDr, gBa, gAr, gMusicVol;  // music layer targets: drums, bass, lead, master
extern std::atomic<int> gMood;                       // -1 normal play, 0..3 the boss on screen (its theme plays)
extern std::atomic<float> gAm;                       // space ambience level (silenced by the callback during boss fights)
constexpr int MUSIC_TRACKS = 8;

struct Sfx {
    std::vector<Sound> pool;
    int idx = 0;
    void play(float vol = 1, float pitch = 1) {
        if (pool.empty()) return;
        // prefer a voice that has finished: restarting one mid-sound cuts its wave off with a click
        int pick = idx;
        for (int k = 0; k < (int)pool.size(); k++) {
            int j = (idx + k) % (int)pool.size();
            if (!IsSoundPlaying(pool[j])) { pick = j; break; }
        }
        Sound &s = pool[pick];
        idx = (pick + 1) % (int)pool.size();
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
    Sfx shoot, hit, explode, bigboom, pickup, power, dash, hurt, bomb, alarm, shard, spawn, eshot, select, shield, deflect, coin;
};
extern Sounds snd;

void buildSfx();
void unloadSfx();
void buildMusic();
void unloadMusic();   // waits for the background renderer
void attachLimiter(); // soft limiter on the final mix
void detachLimiter();
void musicCallback(void *buffer, unsigned int frames);
