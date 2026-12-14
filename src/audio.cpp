#include "audio.hpp"

#include <functional>
#include <thread>

float gSfxVol = 0.8f;
bool gAudio = false;


static Sfx makeSfx(const std::vector<float> &buf, int voices) {
    Sfx s;
    if (!gAudio || buf.empty()) return s;
    Wave w{};
    w.frameCount = (unsigned int)buf.size();
    w.sampleRate = SR;
    w.sampleSize = 16;
    w.channels = 1;
    short *d = (short *)MemAlloc((unsigned int)(buf.size() * sizeof(short)));
    for (size_t i = 0; i < buf.size(); i++) d[i] = (short)(clampf(buf[i], -1, 1) * 32000);
    w.data = d;
    Sound base = LoadSoundFromWave(w);
    UnloadWave(w);
    s.pool.push_back(base);
    for (int i = 1; i < voices; i++) s.pool.push_back(LoadSoundAlias(base));
    return s;
}

static std::vector<float> synth(float dur, const std::function<float(float t, float u)> &f) {
    int n = (int)(dur * SR);
    std::vector<float> b(n);
    for (int i = 0; i < n; i++) {
        float t = i / (float)SR;
        b[i] = f(t, t / dur);
    }
    // tiny fade-in/out so nothing clicks
    int e = std::min(n / 2, 64);
    for (int i = 0; i < e; i++) { b[i] *= i / (float)e; b[n - 1 - i] *= i / (float)e; }
    return b;
}

Sounds snd;

void buildSfx() {
    float ph = 0, y = 0;
    snd.shoot = makeSfx(synth(0.07f, [&](float, float u) {
        ph += (1500 - 1000 * u) / SR;
        float sq = fmodf(ph, 1.f) < 0.5f ? 1.f : -1.f;
        return sq * 0.22f * (1 - u) * (1 - u);
    }), 8);
    ph = 0;
    snd.hit = makeSfx(synth(0.05f, [&](float t, float u) {
        return frand(-1, 1) * 0.3f * powf(1 - u, 3) + sinf(2 * PI * 520 * t) * 0.25f * (1 - u);
    }), 6);
    y = 0;
    snd.explode = makeSfx(synth(0.55f, [&](float t, float u) {
        float k = lerpf(0.5f, 0.03f, u);
        y += (frand(-1, 1) - y) * k;
        return y * 0.9f * (1 - u) * (1 - u) + sinf(2 * PI * (70 - 30 * u) * t) * 0.5f * (1 - u);
    }), 8);
    y = 0;
    snd.bigboom = makeSfx(synth(1.6f, [&](float t, float u) {
        float k = lerpf(0.35f, 0.015f, u);
        y += (frand(-1, 1) - y) * k;
        float sub = sinf(2 * PI * (90 * t - 25 * t * t)) * (1 - u);
        return y * 1.0f * powf(1 - u, 1.6f) + sub * 0.7f;
    }), 3);
    snd.pickup = makeSfx(synth(0.28f, [&](float t, float u) {
        float f = u < 0.33f ? 660 : (u < 0.66f ? 880 : 1320);
        return sinf(2 * PI * f * t) * 0.35f * (1 - u * 0.6f);
    }), 3);
    ph = 0;
    snd.power = makeSfx(synth(0.5f, [&](float t, float u) {
        ph += (400 + 1300 * u + sinf(t * 60) * 40) / SR;
        return (fmodf(ph, 1.f) < 0.5f ? 1.f : -1.f) * 0.16f * (1 - u) + sinf(2 * PI * ph) * 0.2f;
    }), 2);
    y = 0;
    snd.dash = makeSfx(synth(0.24f, [&](float, float u) {
        float k = 0.05f + 0.4f * sinf(PI * u);
        y += (frand(-1, 1) - y) * k;
        return y * 0.6f * sinf(PI * u);
    }), 3);
    ph = 0; y = 0;
    snd.hurt = makeSfx(synth(0.8f, [&](float, float u) {
        ph += (420 - 360 * u) / SR;
        float saw = 2 * fmodf(ph, 1.f) - 1;
        y += (frand(-1, 1) - y) * 0.2f;
        return (saw * 0.35f + y * 0.4f) * (1 - u);
    }), 2);
    y = 0;
    snd.bomb = makeSfx(synth(1.5f, [&](float t, float u) {
        y += (frand(-1, 1) - y) * lerpf(0.6f, 0.02f, u);
        return y * 0.8f * powf(1 - u, 1.4f) + sinf(2 * PI * (200 * t - 55 * t * t)) * 0.6f * (1 - u);
    }), 2);
    ph = 0;
    snd.alarm = makeSfx(synth(1.6f, [&](float t, float u) {
        float f = fmodf(t, 0.3f) < 0.15f ? 880 : 620;
        ph += f / SR;
        return (fmodf(ph, 1.f) < 0.5f ? 1.f : -1.f) * 0.15f * (1 - u * 0.5f);
    }), 1);
    snd.shard = makeSfx(synth(0.05f, [&](float t, float u) { return sinf(2 * PI * 1900 * t) * 0.18f * (1 - u); }), 6);
    ph = 0;
    snd.spawn = makeSfx(synth(0.35f, [&](float, float u) {
        ph += (180 + 500 * u) / SR;
        return sinf(2 * PI * ph) * 0.14f * sinf(PI * u);
    }), 4);
    ph = 0;
    snd.eshot = makeSfx(synth(0.11f, [&](float, float u) {
        ph += (520 - 260 * u) / SR;
        return (fmodf(ph, 1.f) < 0.5f ? 1.f : -1.f) * 0.15f * (1 - u);
    }), 6);
    snd.select = makeSfx(synth(0.6f, [&](float t, float u) {
        float s = sinf(2 * PI * 523 * t) + sinf(2 * PI * 659 * t) + sinf(2 * PI * 784 * t) + sinf(2 * PI * 1046 * t) * (u > 0.15f);
        return s * 0.09f * (1 - u);
    }), 2);
    snd.shield = makeSfx(synth(0.45f, [&](float t, float u) {
        return (sinf(2 * PI * (900 - 600 * u) * t) * 0.3f + frand(-1, 1) * 0.2f) * (1 - u);
    }), 2);
    snd.deflect = makeSfx(synth(0.05f, [&](float t, float u) { return sinf(2 * PI * 2600 * t) * 0.12f * (1 - u); }), 4);
    // arcade "credit" blip: a short low note jumping up a fourth
    snd.coin = makeSfx(synth(0.34f, [&](float t, float) {
        float f = t < 0.07f ? 988.f : 1319.f;
        float env = t < 0.07f ? 1.f : expf(-(t - 0.07f) * 9);
        return (fmodf(t * f, 1.f) < 0.5f ? 1.f : -1.f) * 0.16f * env;
    }), 2);
}

// ---------------------------------------------------------------- music
// Eight pre-rendered tracks: four for normal play (the game moves to another one every couple of loops)
// and one theme per boss. Each track has three layers (drums, bass, lead) that the game mixes by state.
// The audio callback plays one track and crossfades to another when the mood changes (a boss arrives
// or dies). Track 0 is rendered at startup; the rest render on a background thread.

namespace {

struct Style {
    int step;       // samples per 16th note (sets the tempo)
    int roots[8];   // bass note of each bar (MIDI)
    int third[8];   // 3 minor, 4 major, 5 suspended
    int drums;      // 0 four-on-the-floor, 1 breakbeat, 2 half-time, 3 driving with toms
    int bass;       // 0 octave eighths, 1 offbeat, 2 rolling sixteenths, 3 long notes with slides
    int lead;       // 0 rising arpeggio, 1 down-up pluck, 2 sparse bells, 3 saw riff
    int octave;     // lead octave above the root
    int riff[16];   // semitones above the root for lead style 3, -1 rests
};

// 44100 / (bpm / 60 * 4)
const Style STYLES[MUSIC_TRACKS] = {
    // normal play
    {5168, {45, 41, 48, 43, 45, 41, 43, 40}, {3, 4, 4, 4, 3, 4, 4, 4}, 0, 0, 0, 24, {}},  // Am F C G, the original
    {5168, {38, 46, 41, 48, 38, 46, 43, 45}, {3, 4, 4, 4, 3, 4, 3, 4}, 1, 1, 1, 24, {}},  // Dm Bb F C, breakbeat
    {5168, {40, 48, 43, 38, 40, 48, 43, 47}, {3, 4, 4, 4, 3, 4, 4, 3}, 0, 2, 0, 31, {}},  // Em C G D, rolling bass
    {5168, {41, 43, 45, 45, 41, 43, 40, 40}, {4, 4, 3, 3, 4, 4, 4, 4}, 2, 3, 2, 24, {}},  // half-time breakdown
    // boss themes
    {4725, {45, 46, 45, 43, 45, 46, 48, 46}, {3, 3, 3, 3, 3, 3, 3, 3}, 3, 2, 3, 12,  // Warden, 140 bpm phrygian
     {0, -1, 0, 1, -1, 0, 7, -1, 6, -1, 5, -1, 3, -1, 1, -1}},
    {4410, {40, 40, 43, 41, 40, 40, 38, 39}, {3, 3, 4, 3, 3, 3, 4, 5}, 1, 3, 3, 12,  // Coil, 150 bpm slithering
     {0, 3, -1, 5, 6, -1, 7, -1, 10, -1, 7, 6, -1, 5, 3, -1}},
    {5512, {44, 47, 44, 49, 44, 47, 42, 41}, {4, 4, 4, 4, 4, 4, 4, 4}, 2, 3, 2, 31, {}},  // Prism, 120 bpm eerie
    {4134, {42, 42, 45, 44, 42, 42, 47, 46}, {3, 3, 3, 4, 3, 3, 4, 3}, 3, 2, 0, 24, {}},  // Hive, 160 bpm frantic
};

struct Track {
    std::vector<short> dr, ba, le;
    std::atomic<bool> ready{false};
};
Track tracks[MUSIC_TRACKS];
std::thread renderThread;

float mtof(float m) { return 440.f * powf(2.f, (m - 69.f) / 12.f); }

// Band-limited step correction for saw and square waves, so high notes don't alias into a buzz.
float polyblep(float ph, float dt) {
    if (ph < dt) { ph /= dt; return ph + ph - ph * ph - 1; }
    if (ph > 1 - dt) { ph = (ph - 1) / dt; return ph * ph + ph + ph + 1; }
    return 0;
}
float saw(float ph, float dt) { return 2 * ph - 1 - polyblep(ph, dt); }
float square(float ph, float dt, float pw) {
    float ph2 = fmodf(ph + 1 - pw, 1.f);
    return (ph < pw ? 1.f : -1.f) + polyblep(ph, dt) - polyblep(ph2, dt);
}

void renderTrack(int idx) {
    const Style &S = STYLES[idx];
    const int STEPS = 128;  // 8 bars of 16ths
    const size_t N = (size_t)S.step * STEPS;
    std::vector<float> dr(N, 0), ba(N, 0), le(N, 0);
    std::mt19937 r(1000u + idx);  // own generator: never touches the game's random sequence
    auto noise = [&]() { return std::uniform_real_distribution<float>(-1, 1)(r); };
    const float stepSec = S.step / (float)SR;
    // Every note fades out over its last 4 ms, so no note ends on a jump (that was the clicking).
    auto add = [&](std::vector<float> &b, size_t st, float dur, const std::function<float(float)> &f) {
        int n = (int)(dur * SR), fade = SR / 250;
        for (int i = 0; i < n; i++) {
            float g = i > n - fade ? (n - i) / (float)fade : 1.f;
            b[(st + i) % N] += f(i / (float)SR) * g;
        }
    };
    auto kick = [&](size_t st, float amp) {
        add(dr, st, 0.35f, [amp](float t) {
            float p = 45 * t + 110.f / 30.f * (1 - expf(-30 * t));
            return sinf(2 * PI * p) * expf(-t * 7) * 0.95f * amp;
        });
    };
    auto snare = [&](size_t st, float amp) {
        add(dr, st, 0.22f, [&, amp](float t) { return (noise() * expf(-t * 20) * 0.32f + sinf(2 * PI * 185 * t) * expf(-t * 28) * 0.25f) * amp; });
    };
    auto hat = [&](size_t st, float amp, float decay) {
        add(dr, st, 0.06f, [&, amp, decay](float t) { return noise() * expf(-t * decay) * amp; });
    };
    auto tom = [&](size_t st, float f0) {
        add(dr, st, 0.3f, [f0](float t) { return sinf(2 * PI * f0 * t * (1 - t)) * expf(-t * 9) * 0.5f; });
    };

    for (int bar = 0; bar < 8; bar++) {
        int root = S.roots[bar], th = S.third[bar];
        int tones[8] = {0, th, 7, 12, 12 + th, 19, 24, 19};
        int nextRoot = S.roots[(bar + 1) % 8];
        for (int s = 0; s < 16; s++) {
            size_t st = (size_t)(bar * 16 + s) * S.step;
            // ----- drums
            switch (S.drums) {
                case 0:
                    if (s % 4 == 0 || (bar % 4 == 3 && s == 14)) kick(st, 1);
                    if (s == 4 || s == 12) snare(st, 1);
                    if (s % 2 == 0 && s % 4 != 0) hat(st, 0.15f, 80);
                    else if (s % 2 == 1) hat(st, 0.06f, 120);
                    break;
                case 1:
                    if (s == 0 || s == 10 || (s == 7 && bar % 2 == 1)) kick(st, 1);
                    if (s == 4 || s == 12 || (s == 15 && bar % 2 == 1)) snare(st, s == 15 ? 0.5f : 1);
                    hat(st, s % 2 ? 0.05f : 0.12f, 100);
                    break;
                case 2:
                    if (s == 0 || (s == 11 && bar % 2 == 0)) kick(st, 0.9f);
                    if (s == 8) snare(st, 1);
                    if (s % 4 == 2) hat(st, 0.1f, 60);
                    break;
                case 3:
                    if (s % 4 == 0 || s == 14) kick(st, 1);
                    if (s == 4 || s == 12) snare(st, 1);
                    hat(st, s % 4 == 2 ? 0.16f : 0.07f, 110);
                    if (bar % 2 == 1 && s >= 12) tom(st, 180.f - (s - 12) * 25);
                    break;
            }
            // ----- bass
            auto bassNote = [&](float midi, float dur, float slideTo) {
                float y = 0, ph = 0;
                add(ba, st, dur, [=](float t) mutable {
                    float f = mtof(slideTo > 0 && t > dur * 0.7f ? lerpf(midi, slideTo, (t - dur * 0.7f) / (dur * 0.3f)) : midi);
                    float dt = f / SR;
                    ph = fmodf(ph + dt, 1.f);
                    float k = 0.05f + 0.3f * expf(-t * 20);
                    y += (saw(ph, dt) - y) * k;
                    return y * 0.45f * expf(-t * 3) * std::min(1.f, t * 400);
                });
            };
            switch (S.bass) {
                case 0: if (s % 2 == 0) bassNote((float)(root + ((s / 2) % 2 ? 12 : 0)), stepSec * 1.9f, 0); break;
                case 1: if (s % 4 == 2) bassNote((float)root, stepSec * 1.8f, 0); else if (s == 15) bassNote((float)(root + 12), stepSec * 0.9f, 0); break;
                case 2: bassNote((float)(root + (s % 4 == 3 ? 12 : 0)), stepSec * 0.95f, 0); break;
                case 3:
                    if (s == 0) bassNote((float)root, stepSec * 7.8f, 0);
                    if (s == 8) bassNote((float)(root + 7), stepSec * 7.8f, (float)nextRoot);
                    break;
            }
            // ----- lead
            auto pluck = [&](float midi, float dur, float amp, int wave) {
                float f = mtof(midi), dt = f / SR, ph = 0, y = 0;
                add(le, st, dur, [=](float t) mutable {
                    ph = fmodf(ph + dt, 1.f);
                    float v;
                    if (wave == 0) v = square(ph, dt, 0.25f);
                    else if (wave == 1) v = sinf(2 * PI * ph) + 0.4f * sinf(2 * PI * 3.01f * f * t) * expf(-t * 6);  // bell
                    else { y += (saw(ph, dt) - y) * 0.25f; v = y; }
                    return v * amp * std::min(1.f, t * 300);
                });
            };
            switch (S.lead) {
                case 0: {
                    float m = (float)(root + S.octave + tones[s % 8]);
                    add(le, st, 0.18f, [&, m](float t) {
                        float f = mtof(m), dt = f / SR;
                        return square(fmodf(t * f, 1.f), dt, 0.25f) * 0.1f * expf(-t * 16) * std::min(1.f, t * 300);
                    });
                } break;
                case 1: {
                    static const int ord[8] = {6, 4, 3, 1, 0, 2, 3, 5};
                    float m = (float)(root + S.octave + tones[ord[s % 8]]);
                    add(le, st, 0.2f, [&, m](float t) {
                        float f = mtof(m), dt = f / SR;
                        return square(fmodf(t * f, 1.f), dt, 0.5f) * 0.09f * expf(-t * 14) * std::min(1.f, t * 300);
                    });
                } break;
                case 2:
                    if (s % 3 == 0) pluck((float)(root + S.octave + tones[(s / 3 + bar) % 8]), 0.9f, 0.09f * 1.0f, 1);
                    // the decay is part of the bell shape
                    break;
                case 3:
                    if (S.riff[s] >= 0) pluck((float)(root + S.octave + 12 + S.riff[s]), stepSec * 1.6f, 0.11f, 2);
                    break;
            }
        }
    }
    // dotted-eighth echo on the lead (two passes so the loop seam echoes too)
    size_t D = (size_t)S.step * 3;
    std::vector<float> wet = le;
    for (size_t k = 0; k < 2 * N; k++) {
        size_t i = k % N;
        wet[i] = le[i] + wet[(i + N - D) % N] * 0.38f;
    }
    le.swap(wet);
    float peak = 0.001f;
    for (size_t i = 0; i < N; i++) peak = std::max(peak, fabsf(dr[i] + ba[i] + le[i]));
    float g = 0.9f / peak * 32767.f;
    Track &T = tracks[idx];
    T.dr.resize(N); T.ba.resize(N); T.le.resize(N);
    for (size_t i = 0; i < N; i++) {
        T.dr[i] = (short)clampf(dr[i] * g, -32767, 32767);
        T.ba[i] = (short)clampf(ba[i] * g, -32767, 32767);
        T.le[i] = (short)clampf(le[i] * g, -32767, 32767);
    }
    T.ready.store(true, std::memory_order_release);
}

// ---- space ambience: one long loop (32 s) layered under the music outside boss fights and on the menus.
// A low drone on A with a slowly breathing fifth, a soft detuned pad drifting through four chords,
// filtered "solar wind" noise that swells and fades, and now and then a distant twinkle with a long echo.
std::vector<short> amb;
std::atomic<bool> ambReady{false};

void renderAmbience() {
    const int N = SR * 32;
    std::vector<float> o(N, 0);
    std::mt19937 r(777u);
    auto noise = [&]() { return std::uniform_real_distribution<float>(-1, 1)(r); };
    // chords (MIDI), 8 s each: Am9, Fmaj7, Cmaj7, Em7 - all sharing A/E so the drone never clashes
    static const int CH[4][4] = {{57, 60, 64, 71}, {53, 57, 60, 64}, {55, 60, 64, 71}, {52, 55, 59, 62}};
    float ph[4][3] = {}, lp[4] = {}, dph = 0, dph2 = 0, wind = 0, wind2 = 0;
    for (int i = 0; i < N; i++) {
        float t = i / (float)SR;
        // drone: A1 + E2, a slow swell (period 16 s fits the loop twice)
        dph += 55.f / SR; dph2 += 82.41f / SR;
        float sw = 0.6f + 0.4f * sinf(2 * PI * t / 16);
        float s = (sinf(2 * PI * dph) * 0.55f + sinf(2 * PI * dph2) * 0.25f * sw) * 0.5f;
        // pad: three detuned saws per note through a gentle one-pole low-pass, crossfading between chords
        float cpos = t / 8, cf = cpos - floorf(cpos);
        int c0 = (int)cpos % 4, c1 = (c0 + 1) % 4;
        float x = clampf((cf - 0.75f) / 0.25f, 0, 1);  // last 2 s of each chord blend into the next
        float g0 = cosf(x * PI / 2), g1 = sinf(x * PI / 2);
        float cut = 0.035f + 0.02f * sinf(2 * PI * t / 32);
        for (int n = 0; n < 4; n++) {
            float m = CH[c0][n] * g0 * g0 + CH[c1][n] * g1 * g1;  // notes glide during the blend
            float f = 440.f * powf(2.f, (m - 69.f) / 12.f);
            float v = 0;
            static const float det[3] = {-0.006f, 0.f, 0.0065f};
            for (int k = 0; k < 3; k++) {
                ph[n][k] += f * (1 + det[k]) / SR;
                ph[n][k] -= floorf(ph[n][k]);
                v += ph[n][k] * 2 - 1;
            }
            lp[n] += (v - lp[n]) * cut;
            s += lp[n] * 0.07f;
        }
        // solar wind: noise through two low-passes, swelling on a 32 s cycle
        float nz = noise();
        wind += (nz - wind) * 0.02f;
        wind2 += (wind - wind2) * 0.05f;
        s += wind2 * 0.9f * (0.35f + 0.65f * powf(0.5f + 0.5f * sinf(2 * PI * t / 32 - 1.2f), 2));
        o[i] = s;
    }
    // twinkles: soft sine pings from the chord, high up, scattered
    for (int k = 0; k < 22; k++) {
        int st = (int)(std::uniform_real_distribution<float>(0, 31.f)(r) * SR);
        int chord = (st / (SR * 8)) % 4;
        float m = CH[chord][std::uniform_int_distribution<int>(0, 3)(r)] + 24;
        float f = 440.f * powf(2.f, (m - 69.f) / 12.f), amp = std::uniform_real_distribution<float>(0.03f, 0.07f)(r);
        int n = SR * 2;
        for (int i = 0; i < n; i++) {
            float t = i / (float)SR;
            o[(st + i) % N] += (sinf(2 * PI * f * t) + 0.3f * sinf(2 * PI * f * 2.01f * t)) * amp * expf(-t * 2.5f) * std::min(1.f, t * 200);
        }
    }
    // long echo, wrapped so the loop seam is seamless
    int D = (int)(SR * 0.62f);
    std::vector<float> w = o;
    for (int pass = 0; pass < 2 * N; pass++) {
        int i = pass % N;
        w[i] = o[i] + w[(i + N - D) % N] * 0.45f;
    }
    float peak = 0.001f;
    for (float v : w) peak = std::max(peak, fabsf(v));
    float g = 0.9f / peak * 32767.f;
    amb.resize(N);
    for (int i = 0; i < N; i++) amb[i] = (short)clampf(w[i] * g, -32767, 32767);
    ambReady.store(true, std::memory_order_release);
}
size_t ambPos = 0;
float cAm = 0;

// ---- playback (audio thread)
struct Deck {
    int track = 0;
    size_t pos = 0;
    int loops = 0;
};
Deck deckA, deckB;
int curMood = -1;  // -1 normal, otherwise the boss kind
bool fading = false;
float fadeK = 0;
float cDr = 0, cBa = 0, cAr = 0;
unsigned musicRng = 12345;

int pickNormal(int avoid) {
    int ready[4], n = 0;
    for (int i = 0; i < 4; i++)
        if (i != avoid && tracks[i].ready.load(std::memory_order_acquire)) ready[n++] = i;
    if (n == 0) return avoid >= 0 ? avoid : 0;
    musicRng = musicRng * 1664525u + 1013904223u;
    return ready[(musicRng >> 16) % n];
}

float deckSample(Deck &d, int mood) {
    Track &T = tracks[d.track];
    size_t N = T.ba.size();
    if (N == 0) return 0;
    float s = (T.dr[d.pos] * cDr + T.ba[d.pos] * cBa + T.le[d.pos] * cAr) * (1 / 32767.f);
    if (++d.pos >= N) {
        d.pos = 0;
        d.loops++;
        // normal play: move on to another track every two loops (8 bars each, about 30 s at 128 bpm)
        if (mood < 0 && d.loops >= 2) {
            d.track = pickNormal(d.track);
            d.loops = 0;
        }
    }
    return s;
}

}  // namespace

std::atomic<float> gDr{0.f}, gBa{0.8f}, gAr{1.f}, gMusicVol{0.5f};
std::atomic<int> gMood{-1};
std::atomic<float> gAm{1.f};

void musicCallback(void *buffer, unsigned int frames) {
    short *out = (short *)buffer;
    if (!tracks[0].ready.load(std::memory_order_acquire)) { memset(buffer, 0, frames * sizeof(short)); return; }
    float td = gDr.load(std::memory_order_relaxed), tb = gBa.load(std::memory_order_relaxed);
    float ta = gAr.load(std::memory_order_relaxed), mv = gMusicVol.load(std::memory_order_relaxed);
    int want = gMood.load(std::memory_order_relaxed);
    // ambience: off while a boss is on screen, back once it is gone
    float tam = want >= 0 ? 0.f : gAm.load(std::memory_order_relaxed);
    bool hasAmb = ambReady.load(std::memory_order_acquire);
    if (want != curMood && !fading) {
        int t = want < 0 ? pickNormal(-1) : 4 + want;
        if (tracks[t].ready.load(std::memory_order_acquire)) {
            deckB = Deck{t, 0, 0};
            fading = true;
            fadeK = 0;
            curMood = want;
        }
    }
    const float fadeStep = 1.f / (1.5f * SR);  // 1.5 s crossfade
    for (unsigned int i = 0; i < frames; i++) {
        cDr += (td - cDr) * 0.0004f;
        cBa += (tb - cBa) * 0.0004f;
        cAr += (ta - cAr) * 0.0004f;
        float s = deckSample(deckA, fading ? -2 : curMood);
        if (fading) {
            float k = fadeK;
            s = s * cosf(k * PI / 2) + deckSample(deckB, curMood) * sinf(k * PI / 2);  // equal-power crossfade
            fadeK += fadeStep;
            if (fadeK >= 1) { deckA = deckB; fading = false; }
        }
        if (hasAmb) {
            cAm += (tam - cAm) * 0.00003f;  // about a second and a half to settle
            s += amb[ambPos] * (1 / 32767.f) * cAm * 0.42f;
            if (++ambPos >= amb.size()) ambPos = 0;
        }
        out[i] = (short)(clampf(s * mv, -1, 1) * 30000);
    }
}

void buildMusic() {
    renderTrack(0);  // the title track, needed right away
    renderThread = std::thread([] {
        // boss themes before the extra normal tracks: wave 5 can come within a minute
        renderAmbience();  // the menu is the first thing heard
        for (int i : {4, 5, 6, 7, 1, 2, 3}) renderTrack(i);
    });
}

void unloadMusic() {
    if (renderThread.joinable()) renderThread.join();
}

// Soft limiter on the final mix (music + every sound effect): when a lot happens at once the sum would
// clip and crackle. Fast attack, slow release, plus a gentle saturation curve for whatever still peaks.
static float limGain = 1;
static void limiter(void *buffer, unsigned int frames) {
    float *s = (float *)buffer;
    const float release = 1.f / (0.15f * SR);
    for (unsigned int i = 0; i < frames; i++) {
        float l = s[2 * i], r = s[2 * i + 1];
        float peak = std::max(fabsf(l), fabsf(r));
        float want = peak > 0.9f ? 0.9f / peak : 1.f;
        limGain = want < limGain ? want : std::min(1.f, limGain + release);
        l *= limGain;
        r *= limGain;
        s[2 * i] = tanhf(l * 1.1f) / tanhf(1.1f);
        s[2 * i + 1] = tanhf(r * 1.1f) / tanhf(1.1f);
    }
}

void attachLimiter() { AttachAudioMixedProcessor(limiter); }
void detachLimiter() { DetachAudioMixedProcessor(limiter); }

void unloadSfx() {
    for (Sfx *s : {&snd.shoot, &snd.hit, &snd.explode, &snd.bigboom, &snd.pickup, &snd.power, &snd.dash, &snd.hurt, &snd.bomb,
                   &snd.alarm, &snd.shard, &snd.spawn, &snd.eshot, &snd.select, &snd.shield, &snd.deflect, &snd.coin})
        s->unload();
}
