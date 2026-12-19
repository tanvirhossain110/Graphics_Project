#ifndef COMMON_H
#define COMMON_H

#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/glut.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265f

// ---------- Screen layout (OpenGL coords: x,y in -1..1) ----------
static const float GROUND_Y        = -0.10f;   // buildings stand here, grass starts
static const float SIDEWALK_TOP    = -0.18f;
static const float SIDEWALK_BOTTOM = -0.28f;
static const float ROAD_TOP        = -0.28f;
static const float ROAD_BOTTOM     = -1.00f;
// wheel-centre Y of every lane. 0,1 = right-going lanes | 2,3 = left-going (oncoming)
static const float LANE_Y[4]       = { -0.46f, -0.61f, -0.80f, -0.94f };

// ---------- Shared world/weather state ----------
struct Environment {
    float day, targetDay;   // 1 = full day, 0 = full night
    bool  rainOn;           // R key
    float rain;             // 0..1 rain intensity
    float cover;            // 0..1 storm-cloud coverage (sun hides)
    float scroll;           // how far the world has scrolled
    float time;             // frame counter (animations)
    float speed;            // current player speed (units / frame)
};
extern Environment env;

// ---------- Helpers ----------
float frand();
float rangef(float a, float b);
float clampf(float v, float lo, float hi);
float lerpf(float a, float b, float t);
float smooth01(float t);
float wrapX(float x, float period, float left);
float darkness();     // 0 bright .. 1 dark (night or storm)
float ambient();      // scene brightness multiplier
void  setColor(float r, float g, float b);              // colour affected by day/night
void  setColorA(float r, float g, float b, float a);

void drawCircle(float cx, float cy, float r, int seg = 32);
void drawEllipse(float cx, float cy, float rx, float ry, int seg = 32);
void drawRect(float x0, float y0, float x1, float y1);

void  drawText(float x, float y, const char *s, void *font = GLUT_BITMAP_HELVETICA_18);
float textWidth(const char *s, void *font = GLUT_BITMAP_HELVETICA_18);
void  drawTextCentered(float cx, float y, const char *s, void *font = GLUT_BITMAP_HELVETICA_18);
void  drawBigTextCentered(float cx, float y, const char *s, float height);

#endif
