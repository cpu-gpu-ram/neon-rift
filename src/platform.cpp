#include "platform.hpp"

#if defined(PLATFORM_ANDROID)
#include <android/native_activity.h>
#include <android/window.h>
#include <android_native_app_glue.h>

extern "C" struct android_app *GetAndroidApp(void);  // provided by raylib's Android backend

static void (*rlOnAppCmd)(struct android_app *, int32_t) = nullptr;
static AudioStream *gMusic = nullptr;

// Chain onto raylib's lifecycle handler so the music stops while the app is in the background.
static void onAppCmd(struct android_app *app, int32_t cmd) {
    if (rlOnAppCmd) rlOnAppCmd(app, cmd);
    if (!gMusic || !IsAudioDeviceReady()) return;
    if (cmd == APP_CMD_PAUSE || cmd == APP_CMD_LOST_FOCUS || cmd == APP_CMD_STOP) PauseAudioStream(*gMusic);
    else if (cmd == APP_CMD_GAINED_FOCUS) ResumeAudioStream(*gMusic);
}

bool isAndroid() { return true; }
std::string dataDir() {
    struct android_app *app = GetAndroidApp();
    if (app && app->activity && app->activity->internalDataPath) return std::string(app->activity->internalDataPath) + "/";
    return "";
}
std::string assetPath(const char *rel) { return rel; }
void platformInit(AudioStream *music) {
    struct android_app *app = GetAndroidApp();
    if (!app) return;
    gMusic = music;
    ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON | AWINDOW_FLAG_FULLSCREEN, 0);
    if (app->onAppCmd != onAppCmd) {
        rlOnAppCmd = app->onAppCmd;
        app->onAppCmd = onAppCmd;
    }
}

#else

bool isAndroid() { return false; }
std::string dataDir() { return GetApplicationDirectory(); }
std::string assetPath(const char *rel) {
    std::string p = std::string(GetApplicationDirectory()) + "assets/" + rel;
    if (FileExists(p.c_str())) return p;
    return std::string("assets/") + rel;  // fall back to the working directory
}
void platformInit(AudioStream *) {}

#endif
