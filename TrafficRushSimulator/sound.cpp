#include "sound.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>   // link with: winmm

// MCI is used so background, rain and crash can play AT THE SAME TIME.
static bool loaded[3] = { false, false, false };
static const char *ALIAS[3] = { "trs_bg", "trs_rain", "trs_crash" };
static const char *FILES[3] = { "background.wav", "rain.wav", "crash.wav" };
static bool muted = false, bgWanted = false, rainWanted = false;
static int tick = 0;

static bool findFile(const char *name, char *out) {
    const char *dirs[] = { "assets/", "../assets/", "../../assets/", "../../../assets/", "bin/Debug/assets/" };
    char rel[260];
    for (int i = 0; i < 5; i++) {
        sprintf(rel, "%s%s", dirs[i], name);
        FILE *f = fopen(rel, "rb");
        if (f) { fclose(f); GetFullPathNameA(rel, 260, out, NULL); return true; }
    }
    return false;
}

static void mci(const char *cmd) { mciSendStringA(cmd, NULL, 0, NULL); }

static void playFromStart(int i) {
    if (!loaded[i] || muted) return;
    char c[100]; sprintf(c, "play %s from 0", ALIAS[i]); mci(c);
}
static void stopSound(int i) {
    if (!loaded[i]) return;
    char c[100]; sprintf(c, "stop %s", ALIAS[i]); mci(c);
}

void soundInit() {
    int vol[3] = { 450, 700, 900 };
    for (int i = 0; i < 3; i++) {
        char full[260], cmd[400];
        if (!findFile(FILES[i], full)) { printf("[sound] %s not found in assets folder\n", FILES[i]); continue; }
        sprintf(cmd, "open \"%s\" type waveaudio alias %s", full, ALIAS[i]);
        loaded[i] = (mciSendStringA(cmd, NULL, 0, NULL) == 0);
        if (loaded[i]) { sprintf(cmd, "setaudio %s volume to %d", ALIAS[i], vol[i]); mci(cmd); }
    }
}
void soundShutdown() {
    for (int i = 0; i < 3; i++) if (loaded[i]) { char c[100]; sprintf(c, "close %s", ALIAS[i]); mci(c); loaded[i] = false; }
}
void soundPlayBackground() { bgWanted = true;  playFromStart(0); }
void soundStopBackground() { bgWanted = false; stopSound(0); }
void soundStartRain()      { if (!rainWanted) { rainWanted = true; playFromStart(1); } }
void soundStopRain()       { rainWanted = false; stopSound(1); }
void soundPlayCrash()      { playFromStart(2); }
bool soundMuted()          { return muted; }

void soundToggleMute() {
    muted = !muted;
    if (muted) { stopSound(0); stopSound(1); stopSound(2); }
    else { if (bgWanted) playFromStart(0); if (rainWanted) playFromStart(1); }
}

void soundUpdate() {
    if (muted || ++tick < 30) return;
    tick = 0;
    char buf[64];
    for (int i = 0; i < 2; i++) {             // loop background and rain
        bool wanted = (i == 0) ? bgWanted : rainWanted;
        if (!wanted || !loaded[i]) continue;
        char c[100]; sprintf(c, "status %s mode", ALIAS[i]);
        buf[0] = 0;
        mciSendStringA(c, buf, 64, NULL);
        if (strcmp(buf, "stopped") == 0) playFromStart(i);
    }
}

#else   // non-Windows: silent stubs (only so the code can be compiled/tested elsewhere)
void soundInit() {}
void soundShutdown() {}
void soundPlayBackground() {}
void soundStopBackground() {}
void soundStartRain() {}
void soundStopRain() {}
void soundPlayCrash() {}
void soundToggleMute() {}
bool soundMuted() { return false; }
void soundUpdate() {}
#endif
