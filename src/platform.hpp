// The few things that differ between desktop Linux and Android.
#pragma once
#include <string>

#include "raylib.h"

bool isAndroid();
// Writable folder for save data, with a trailing slash. Desktop: next to the binary. Android: app-private storage.
std::string dataDir();
// Path of a bundled asset. Desktop: <binary dir>/assets/<rel>. Android: <rel>, read from inside the APK.
std::string assetPath(const char *rel);
// Call once after InitWindow. On Android: keep the screen on, pause music when the app goes to the background.
void platformInit(AudioStream *music);
