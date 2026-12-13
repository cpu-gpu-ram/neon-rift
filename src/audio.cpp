#include "audio.hpp"

#include <functional>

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
}

// procedural music: three pre-rendered layers mixed live by an audio callback
static std::vector<float> mDr, mBa, mAr;
static size_t mPos = 0;
std::atomic<float> gDr{0.f}, gBa{0.8f}, gAr{1.f}, gMusicVol{0.5f};
static float cDr = 0, cBa = 0, cAr = 0;

void musicCallback(void *buffer, unsigned int frames) {
    short *out = (short *)buffer;
    size_t N = mBa.size();
    if (N == 0) { memset(buffer, 0, frames * sizeof(short)); return; }
    float td = gDr.load(std::memory_order_relaxed), tb = gBa.load(std::memory_order_relaxed);
    float ta = gAr.load(std::memory_order_relaxed), mv = gMusicVol.load(std::memory_order_relaxed);
    for (unsigned int i = 0; i < frames; i++) {
        cDr += (td - cDr) * 0.0004f;
        cBa += (tb - cBa) * 0.0004f;
        cAr += (ta - cAr) * 0.0004f;
        float s = (mDr[mPos] * cDr + mBa[mPos] * cBa + mAr[mPos] * cAr) * mv;
        out[i] = (short)(clampf(s, -1, 1) * 30000);
        if (++mPos >= N) mPos = 0;
    }
}

void buildMusic() {
    const int STEP = 5168, STEPS = 128;  // 16th notes at ~128 bpm, 8 bars
    const size_t N = (size_t)STEP * STEPS;
    mDr.assign(N, 0); mBa.assign(N, 0); mAr.assign(N, 0);
    auto mtof = [](float m) { return 440.f * powf(2.f, (m - 69.f) / 12.f); };
    const int roots[8] = {45, 41, 48, 43, 45, 41, 43, 40};  // Am F C G Am F G E
    const int third[8] = {3, 4, 4, 4, 3, 4, 4, 4};
    auto add = [&](std::vector<float> &b, size_t st, float dur, const std::function<float(float)> &f) {
        int n = (int)(dur * SR);
        for (int i = 0; i < n; i++) b[(st + i) % N] += f(i / (float)SR);
    };
    for (int bar = 0; bar < 8; bar++) {
        int r = roots[bar];
        int tones[8] = {0, third[bar], 7, 12, 12 + third[bar], 19, 24, 19};
        for (int s = 0; s < 16; s++) {
            size_t st = (size_t)(bar * 16 + s) * STEP;
            if (s % 4 == 0 || (bar % 4 == 3 && s == 14))
                add(mDr, st, 0.35f, [](float t) {
                    float p = 45 * t + 110.f / 30.f * (1 - expf(-30 * t));
                    return sinf(2 * PI * p) * expf(-t * 7) * 0.95f;
                });
            if (s == 4 || s == 12)
                add(mDr, st, 0.2f, [](float t) {
                    return frand(-1, 1) * expf(-t * 20) * 0.32f + sinf(2 * PI * 185 * t) * expf(-t * 28) * 0.25f;
                });
            if (s % 2 == 0 && s % 4 != 0)
                add(mDr, st, 0.06f, [](float t) { return frand(-1, 1) * expf(-t * 80) * 0.15f; });
            else if (s % 2 == 1)
                add(mDr, st, 0.04f, [](float t) { return frand(-1, 1) * expf(-t * 120) * 0.06f; });
            if (s % 2 == 0) {
                float f = mtof((float)(r + ((s / 2) % 2 ? 12 : 0)));
                float y = 0;
                add(mBa, st, 0.22f, [&](float t) {
                    float saw = 2 * fmodf(t * f, 1.f) - 1;
                    float k = 0.05f + 0.3f * expf(-t * 20);
                    y += (saw - y) * k;
                    return y * 0.45f * expf(-t * 4) * std::min(1.f, t * 400);
                });
            }
            {
                float f = mtof((float)(r + 24 + tones[s % 8]));
                add(mAr, st, 0.18f, [&](float t) {
                    float sq = fmodf(t * f, 1.f) < 0.25f ? 1.f : -1.f;
                    return sq * 0.1f * expf(-t * 16) * std::min(1.f, t * 300);
                });
            }
        }
    }
    // dotted-eighth echo on the arpeggio (two passes so the loop seam echoes too)
    size_t D = (size_t)STEP * 3;
    std::vector<float> wet = mAr;
    for (size_t k = 0; k < 2 * N; k++) {
        size_t i = k % N;
        wet[i] = mAr[i] + wet[(i + N - D) % N] * 0.38f;
    }
    mAr.swap(wet);
    float peak = 0.001f;
    for (size_t i = 0; i < N; i++) peak = std::max(peak, fabsf(mDr[i] + mBa[i] + mAr[i]));
    float g = 0.9f / peak;
    for (size_t i = 0; i < N; i++) { mDr[i] *= g; mBa[i] *= g; mAr[i] *= g; }
}

void unloadSfx() {
    for (Sfx *s : {&snd.shoot, &snd.hit, &snd.explode, &snd.bigboom, &snd.pickup, &snd.power, &snd.dash, &snd.hurt, &snd.bomb,
                   &snd.alarm, &snd.shard, &snd.spawn, &snd.eshot, &snd.select, &snd.shield, &snd.deflect})
        s->unload();
}
