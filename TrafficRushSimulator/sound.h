#ifndef SOUND_H
#define SOUND_H

void soundInit();
void soundShutdown();
void soundPlayBackground();
void soundStopBackground();
void soundStartRain();
void soundStopRain();
void soundPlayCrash();
void soundToggleMute();
bool soundMuted();
void soundUpdate();     // call every frame (restarts looping sounds)

#endif
