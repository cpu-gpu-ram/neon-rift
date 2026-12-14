#include "record.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <vector>

#include "raylib.h"
#include "rlgl.h"

namespace {

std::mutex gTapM;
std::vector<float> gTap;  // stereo float samples, as raylib mixes them
std::atomic<bool> gCapture{false};

// Runs on the audio thread after the mix (and the game's limiter) but before the master volume,
// so the speakers can stay silent while the video gets the full sound.
void audioTap(void *buffer, unsigned int frames) {
    if (!gCapture.load()) return;
    const float *f = (const float *)buffer;
    std::lock_guard<std::mutex> lk(gTapM);
    gTap.insert(gTap.end(), f, f + frames * 2);
}

bool writeWav(const std::string &path, const std::vector<float> &s, int rate) {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;
    auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    uint32_t bytes = (uint32_t)(s.size() * 2);
    fwrite("RIFF", 1, 4, f); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32((uint32_t)rate); u32((uint32_t)rate * 4); u16(4); u16(16);
    fwrite("data", 1, 4, f); u32(bytes);
    std::vector<int16_t> pcm(s.size());
    for (size_t i = 0; i < s.size(); i++) pcm[i] = (int16_t)(tanhf(s[i] * 1.1f) * 30000.f);  // soft limit
    fwrite(pcm.data(), 2, pcm.size(), f);
    fclose(f);
    return true;
}

}  // namespace

bool Recorder::open(const std::string &outPath) {
    out = outPath;
    dir = outPath + ".parts";
    MakeDirectory(dir.c_str());
    w = GetRenderWidth();
    h = GetRenderHeight();
    char cmd[1024];
    snprintf(cmd, sizeof cmd,
             "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - -c:v libx264 -preset ultrafast -crf 14 "
             "-pix_fmt yuv420p '%s/video.mkv'",
             w, h, fps, dir.c_str());
    pipe = popen(cmd, "w");
    if (pipe) AttachAudioMixedProcessor(audioTap);
    return pipe != nullptr;
}

void Recorder::resume() {
    if (on) return;
    on = true;
    segStart = GetTime();
    gCapture = true;
}

void Recorder::pause() {
    if (!on) return;
    base += GetTime() - segStart;
    on = false;
    gCapture = false;
}

double Recorder::seconds() const { return base + (on ? GetTime() - segStart : 0); }

// Video frames sit on a fixed 30 fps timeline of recorded wall-clock time: a slow frame is written twice and
// a fast one skipped, so picture and sound stay in step.
void Recorder::tick() {
    if (!on || !pipe) return;
    long long due = (long long)(seconds() * fps) + 1 - written;
    if (due <= 0) return;
    rlDrawRenderBatchActive();
    unsigned char *px = rlReadScreenPixels(w, h);
    for (long long i = 0; i < due; i++) fwrite(px, 1, (size_t)w * h * 4, (FILE *)pipe);
    RL_FREE(px);
    written += due;
    unique++;
}

bool Recorder::finish() {
    pause();
    double secs = seconds();
    if (pipe) pclose((FILE *)pipe);
    pipe = nullptr;
    DetachAudioMixedProcessor(audioTap);
    // the device's sample rate is not exposed: measure it, then snap to the usual rates
    std::vector<float> samples;
    {
        std::lock_guard<std::mutex> lk(gTapM);
        samples.swap(gTap);
    }
    size_t frames = samples.size() / 2;
    double measured = frames / std::max(1.0, secs);
    int rate = fabs(measured - 48000) < fabs(measured - 44100) ? 48000 : 44100;
    printf("record: %.1f s of video, %zu audio frames (%.0f Hz measured, using %d), %lld of %lld frames unique\n", secs, frames, measured,
           rate, unique, written);
    writeWav(dir + "/audio.wav", samples, rate);
    char cmd[2048];
    snprintf(cmd, sizeof cmd,
             "nice -n 10 ffmpeg -loglevel error -y -i '%s/video.mkv' -i '%s/audio.wav' -vf scale=1920:1080:flags=lanczos -c:v libx264 "
             "-preset medium -crf 18 -pix_fmt yuv420p -threads 4 -c:a aac -b:a 192k -shortest -movflags +faststart '%s'",
             dir.c_str(), dir.c_str(), out.c_str());
    printf("record: encoding the final video...\n");
    int rc = system(cmd);
    printf("record: %s (%s)\n", out.c_str(), rc == 0 ? "ok" : "ffmpeg failed");
    return rc == 0;
}
