// The trailer recorder: frames go to ffmpeg through a pipe, the game's own audio mix is tapped from raylib
// and saved as a WAV, then ffmpeg joins the two into a 1080p MP4. Desktop only; needs ffmpeg on the PATH.
#pragma once
#include <string>

struct Recorder {
    bool open(const std::string &outPath);  // starts ffmpeg and the audio tap
    void resume();                          // recording: wall-clock time counts and the audio is kept
    void pause();
    void tick();                            // after the frame is presented, before EndDrawing
    bool finish();                          // stops, writes the audio and encodes the final MP4
    double seconds() const;
    std::string out, dir;
    int w = 0, h = 0;

  private:
    void *pipe = nullptr;
    int fps = 30;
    long long written = 0, unique = 0;  // frames sent to ffmpeg; frames that were not repeats
    double base = 0, segStart = 0;  // recorded seconds before this segment; when this segment began
    bool on = false;
};
