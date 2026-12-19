#include "vehicles.h"
#include "common.h"

static bool lightsOn() { return darkness() > 0.45f; }

static void wheel(float x, float y, float r, float ang) {
    glColor3f(0.05f, 0.05f, 0.06f);  drawCircle(x, y, r, 24);
    glColor3f(0.62f, 0.65f, 0.70f);  drawCircle(x, y, r * 0.58f, 20);
    glColor3f(0.30f, 0.32f, 0.36f);
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    for (int i = 0; i < 3; i++) {
        float a = ang + i * PI_F / 3.0f;
        glVertex2f(x - r * 0.55f * cosf(a), y - r * 0.55f * sinf(a));
        glVertex2f(x + r * 0.55f * cosf(a), y + r * 0.55f * sinf(a));
    }
    glEnd();
    glLineWidth(1.0f);
    glColor3f(0.12f, 0.12f, 0.14f);  drawCircle(x, y, r * 0.16f, 12);
}

static void shadow(float cx, float y, float rx, float alpha) {
    glColor4f(0, 0, 0, alpha);
    drawEllipse(cx, y, rx, 0.010f, 20);
}

static void beam(float x, float y, float len, float spread) {
    glBegin(GL_TRIANGLES);
    glColor4f(1.0f, 1.0f, 0.75f, 0.38f);  glVertex2f(x, y);
    glColor4f(1.0f, 1.0f, 0.70f, 0.0f);   glVertex2f(x + len, y + spread);
    glVertex2f(x + len, y - spread);
    glEnd();
}

static void glow(float x, float y, float r, float cr, float cg, float cb) {
    glColor4f(cr, cg, cb, 0.30f);  drawCircle(x, y, r, 16);
    glColor4f(cr, cg, cb, 0.18f);  drawCircle(x, y, r * 1.8f, 16);
}

// ---------------------------------------------------------------- CAR
static void carSprite(float r, float g, float b, bool sport, float ang) {
    shadow(0, -0.030f, 0.15f, 0.28f);
    setColor(r, g, b);
    glBegin(GL_POLYGON);
    glVertex2f(-0.130f, 0.000f); glVertex2f(0.130f, 0.000f); glVertex2f(0.136f, 0.050f);
    glVertex2f(0.115f, 0.085f);  glVertex2f(-0.115f, 0.085f); glVertex2f(-0.136f, 0.055f);
    glEnd();
    setColor(r * 0.88f, g * 0.88f, b * 0.88f);
    glBegin(GL_POLYGON);
    glVertex2f(-0.085f, 0.085f); glVertex2f(0.085f, 0.085f);
    glVertex2f(0.045f, 0.150f);  glVertex2f(-0.060f, 0.150f);
    glEnd();
    setColor(0.62f, 0.84f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(-0.072f, 0.092f); glVertex2f(-0.008f, 0.092f); glVertex2f(-0.012f, 0.142f); glVertex2f(-0.050f, 0.142f);
    glVertex2f( 0.004f, 0.092f); glVertex2f( 0.074f, 0.092f); glVertex2f( 0.042f, 0.142f); glVertex2f( 0.000f, 0.142f);
    glEnd();
    setColor(r * 0.65f, g * 0.65f, b * 0.65f);          // door line + handle
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    glVertex2f(-0.005f, 0.090f); glVertex2f(-0.005f, 0.012f);
    glVertex2f(0.010f, 0.058f);  glVertex2f(0.036f, 0.058f);
    glEnd();
    glLineWidth(1.0f);
    glColor3f(0.10f, 0.10f, 0.12f);                     // bumpers
    drawRect(-0.138f, 0.004f, -0.126f, 0.030f);
    drawRect( 0.126f, 0.004f,  0.138f, 0.030f);
    if (sport) {                                        // racing stripe + spoiler
        glColor3f(1, 1, 1);
        drawRect(-0.12f, 0.062f, 0.12f, 0.074f);
        glColor3f(0.12f, 0.12f, 0.14f);
        drawRect(-0.140f, 0.085f, -0.100f, 0.094f);
        drawRect(-0.128f, 0.075f, -0.120f, 0.088f);
    }
    // lights
    glColor3f(1.0f, 1.0f, 0.72f); drawRect(0.124f, 0.034f, 0.138f, 0.066f);
    glColor3f(0.95f, 0.10f, 0.10f); drawRect(-0.138f, 0.034f, -0.124f, 0.066f);
    if (lightsOn()) {
        beam(0.138f, 0.050f, 0.30f, 0.07f);
        glow(0.134f, 0.050f, 0.016f, 1.0f, 1.0f, 0.7f);
        glow(-0.134f, 0.050f, 0.012f, 1.0f, 0.1f, 0.1f);
    }
    float wx[2] = { -0.080f, 0.080f };
    for (int i = 0; i < 2; i++) {
        glColor3f(0.04f, 0.04f, 0.05f); drawCircle(wx[i], 0.0f, 0.037f, 20);
        wheel(wx[i], 0.0f, 0.030f, ang);
    }
}

// ---------------------------------------------------------------- TRUCK
static void truckSprite(float r, float g, float b, float ang) {
    shadow(0, -0.034f, 0.23f, 0.28f);
    setColor(0.20f, 0.21f, 0.24f);                       // chassis
    drawRect(-0.22f, 0.000f, 0.22f, 0.034f);
    setColor(r, g, b);                                   // cargo box
    drawRect(-0.220f, 0.030f, 0.060f, 0.205f);
    setColor(r * 0.78f, g * 0.78f, b * 0.78f);
    drawRect(-0.220f, 0.030f, 0.060f, 0.055f);
    glColor3f(1, 1, 1); glLineWidth(2);                  // stripe + rear door
    setColor(1, 1, 1);
    drawRect(-0.215f, 0.110f, 0.055f, 0.128f);
    setColor(r * 0.6f, g * 0.6f, b * 0.6f);
    glBegin(GL_LINES);
    glVertex2f(-0.218f, 0.205f); glVertex2f(-0.218f, 0.034f);
    glVertex2f(-0.100f, 0.205f); glVertex2f(-0.100f, 0.034f);
    glEnd();
    glLineWidth(1);
    setColor(0.92f, 0.93f, 0.95f);                       // cab
    glBegin(GL_POLYGON);
    glVertex2f(0.070f, 0.030f); glVertex2f(0.225f, 0.030f); glVertex2f(0.225f, 0.110f);
    glVertex2f(0.180f, 0.185f); glVertex2f(0.070f, 0.185f);
    glEnd();
    setColor(0.60f, 0.82f, 0.98f);
    glBegin(GL_POLYGON);
    glVertex2f(0.115f, 0.112f); glVertex2f(0.208f, 0.112f); glVertex2f(0.172f, 0.172f); glVertex2f(0.115f, 0.172f);
    glEnd();
    glColor3f(1.0f, 1.0f, 0.72f); drawRect(0.214f, 0.050f, 0.228f, 0.082f);
    glColor3f(0.95f, 0.10f, 0.10f); drawRect(-0.226f, 0.050f, -0.214f, 0.082f);
    setColor(0.55f, 0.56f, 0.60f);                       // exhaust pipe
    drawRect(0.060f, 0.100f, 0.068f, 0.205f);
    if (lightsOn()) {
        beam(0.228f, 0.066f, 0.32f, 0.08f);
        glow(0.224f, 0.066f, 0.018f, 1.0f, 1.0f, 0.7f);
        glow(-0.220f, 0.066f, 0.014f, 1.0f, 0.1f, 0.1f);
    }
    float wx[3] = { -0.15f, -0.07f, 0.15f };
    for (int i = 0; i < 3; i++) {
        glColor3f(0.04f, 0.04f, 0.05f); drawCircle(wx[i], 0.0f, 0.042f, 20);
        wheel(wx[i], 0.0f, 0.034f, ang);
    }
}

// ---------------------------------------------------------------- MOTORBIKE
static void bikeSprite(float r, float g, float b, float ang) {
    shadow(0, -0.026f, 0.085f, 0.26f);
    glLineWidth(2.5f);
    setColor(0.15f, 0.15f, 0.18f);
    glBegin(GL_LINES);
    glVertex2f(0.052f, 0.0f);  glVertex2f(0.040f, 0.092f);      // fork
    glVertex2f(0.034f, 0.094f); glVertex2f(0.054f, 0.090f);     // handlebar
    glVertex2f(-0.052f, 0.0f); glVertex2f(-0.015f, 0.040f);     // swing arm
    glVertex2f(-0.010f, 0.032f); glVertex2f(-0.065f, 0.026f);   // exhaust
    glEnd();
    setColor(0.45f, 0.46f, 0.50f);  drawRect(-0.012f, 0.018f, 0.028f, 0.052f);   // engine
    setColor(r, g, b);  drawEllipse(0.005f, 0.066f, 0.032f, 0.018f, 16);          // tank
    setColor(0.10f, 0.10f, 0.12f);  drawRect(-0.048f, 0.052f, -0.010f, 0.062f);   // seat
    // rider
    setColor(0.15f, 0.20f, 0.40f);
    glLineWidth(4.0f);
    glBegin(GL_LINES);
    glVertex2f(-0.022f, 0.064f); glVertex2f(0.008f, 0.112f);    // torso
    glEnd();
    glLineWidth(2.5f);
    glBegin(GL_LINES);
    glVertex2f(-0.018f, 0.060f); glVertex2f(0.014f, 0.042f);    // thigh
    glVertex2f(0.014f, 0.042f);  glVertex2f(0.010f, 0.016f);    // shin
    glEnd();
    setColor(r * 0.8f, g * 0.8f, b * 0.8f);
    glBegin(GL_LINES);
    glVertex2f(0.006f, 0.108f); glVertex2f(0.040f, 0.092f);     // arm
    glEnd();
    glLineWidth(1.0f);
    setColor(1.0f, 0.82f, 0.66f);   drawCircle(0.014f, 0.128f, 0.013f, 14);
    setColor(r, g, b);              // helmet
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(0.012f, 0.130f);
    for (int i = 0; i <= 12; i++) { float a = 0.1f + i * (PI_F - 0.1f) / 12.0f; glVertex2f(0.012f + 0.016f * cosf(a), 0.130f + 0.016f * sinf(a)); }
    glEnd();
    glColor3f(1.0f, 1.0f, 0.72f);   drawCircle(0.062f, 0.078f, 0.008f, 10);   // headlight
    glColor3f(0.95f, 0.10f, 0.10f); drawRect(-0.068f, 0.050f, -0.058f, 0.058f);
    if (lightsOn()) {
        beam(0.066f, 0.078f, 0.24f, 0.055f);
        glow(0.062f, 0.078f, 0.012f, 1.0f, 1.0f, 0.7f);
    }
    glColor3f(0.04f, 0.04f, 0.05f); drawCircle(-0.052f, 0, 0.029f, 18); drawCircle(0.052f, 0, 0.029f, 18);
    wheel(-0.052f, 0, 0.024f, ang);
    wheel( 0.052f, 0, 0.024f, ang);
}

// ---------------------------------------------------------------- BICYCLE
static void bicycleSprite(float r, float g, float b, float ang) {
    shadow(0, -0.024f, 0.06f, 0.24f);
    float hub0 = -0.042f, hub1 = 0.042f;
    wheel(hub0, 0, 0.024f, ang);
    wheel(hub1, 0, 0.024f, ang);
    float cr = 0.010f;
    float pedal = ang * 0.8f;
    float hipX = -0.020f, hipY = 0.052f;
    float fx = cr * cosf(pedal), fy = cr * sinf(pedal);
    // far leg
    setColor(0.12f, 0.20f, 0.38f);
    glLineWidth(2.5f);
    glBegin(GL_LINES);
    glVertex2f(hipX, hipY); glVertex2f(hipX + 0.022f - fx * 0.8f, hipY - 0.026f - fy);
    glVertex2f(hipX + 0.022f - fx * 0.8f, hipY - 0.026f - fy); glVertex2f(-fx, -fy);
    glEnd();
    // frame
    setColor(r, g, b);
    glLineWidth(2.2f);
    glBegin(GL_LINES);
    glVertex2f(hub0, 0);  glVertex2f(-0.015f, 0.046f);
    glVertex2f(-0.015f, 0.046f); glVertex2f(0, 0);
    glVertex2f(0, 0); glVertex2f(hub0, 0);
    glVertex2f(0, 0); glVertex2f(0.030f, 0.046f);
    glVertex2f(-0.015f, 0.046f); glVertex2f(0.030f, 0.046f);
    glVertex2f(0.030f, 0.046f); glVertex2f(hub1, 0);
    glVertex2f(0.030f, 0.046f); glVertex2f(0.034f, 0.062f);
    glEnd();
    setColor(0.1f, 0.1f, 0.1f);
    drawRect(-0.030f, 0.046f, -0.006f, 0.051f);                      // saddle
    // rider
    setColor(0.95f, 0.55f, 0.10f);
    glLineWidth(4.0f);
    glBegin(GL_LINES);
    glVertex2f(hipX, hipY); glVertex2f(0.010f, 0.082f);
    glEnd();
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2f(0.010f, 0.082f); glVertex2f(0.034f, 0.062f);
    glEnd();
    setColor(1.0f, 0.82f, 0.66f); drawCircle(0.018f, 0.098f, 0.011f, 12);
    setColor(0.2f, 0.7f, 0.3f);   drawCircle(0.016f, 0.102f, 0.011f, 12);
    // near leg
    setColor(0.20f, 0.35f, 0.65f);
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    glVertex2f(hipX, hipY); glVertex2f(hipX + 0.022f + fx * 0.8f, hipY - 0.026f + fy);
    glVertex2f(hipX + 0.022f + fx * 0.8f, hipY - 0.026f + fy); glVertex2f(fx, fy);
    glEnd();
    glLineWidth(1.0f);
    if (lightsOn()) { glColor3f(1, 1, 0.7f); drawCircle(0.040f, 0.060f, 0.005f, 8); beam(0.042f, 0.060f, 0.14f, 0.035f); }
}

// ---------------------------------------------------------------- public
void setupVehicle(Vehicle &v, int type, int lane) {
    static const float PAL[][3] = {
        {0.88f,0.15f,0.15f},{0.15f,0.45f,0.90f},{0.12f,0.70f,0.35f},{0.98f,0.55f,0.10f},
        {0.62f,0.20f,0.80f},{0.10f,0.72f,0.78f},{0.95f,0.80f,0.12f},{0.92f,0.92f,0.94f},
        {0.62f,0.65f,0.70f},{0.18f,0.18f,0.22f}
    };
    v.active = true; v.type = type; v.lane = lane;
    v.dir = (lane < 2) ? 1 : -1;
    v.scored = false; v.jumped = false;
    v.anim = rangef(0, 6.0f);
    const float *c = PAL[rand() % 10];
    v.r = c[0]; v.g = c[1]; v.b = c[2];
    bool same = (v.dir == 1);
    switch (type) {
    case V_BIKE:    v.w = 0.15f; v.h = 0.14f; v.speed = same ? rangef(0.007f, 0.010f) : rangef(0.010f, 0.014f); break;
    case V_TRUCK:   v.w = 0.45f; v.h = 0.205f; v.speed = same ? rangef(0.004f, 0.006f) : rangef(0.006f, 0.009f);
                    { static const float TP[4][3] = {{0.95f,0.95f,0.97f},{0.20f,0.45f,0.85f},{0.95f,0.55f,0.12f},{0.20f,0.65f,0.35f}};
                      const float *t = TP[rand() % 4]; v.r = t[0]; v.g = t[1]; v.b = t[2]; } break;
    case V_BICYCLE: v.w = 0.11f; v.h = 0.115f; v.speed = rangef(0.003f, 0.005f); break;
    default:        v.w = 0.27f; v.h = 0.15f; v.speed = same ? rangef(0.006f, 0.009f) : rangef(0.008f, 0.012f); break;
    }
    v.vel = 0; v.x = 1.5f;
}

void drawVehicle(const Vehicle &v, float y) {
    glPushMatrix();
    glTranslatef(v.x, y, 0);
    glScalef((float)v.dir, 1.0f, 1.0f);
    switch (v.type) {
    case V_BIKE:    bikeSprite(v.r, v.g, v.b, v.anim);    break;
    case V_TRUCK:   truckSprite(v.r, v.g, v.b, v.anim);   break;
    case V_BICYCLE: bicycleSprite(v.r, v.g, v.b, v.anim); break;
    default:        carSprite(v.r, v.g, v.b, false, v.anim); break;
    }
    glPopMatrix();
}

void drawPlayerCar(float x, float y, float jumpY, float tilt, float wheelAnim, bool crashed) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    shadow(0, -0.030f, 0.15f * (1.0f - jumpY * 0.8f), 0.30f * (1.0f - jumpY));
    glTranslatef(0, jumpY, 0);
    glRotatef(tilt, 0, 0, 1);
    carSprite(0.92f, 0.12f, 0.10f, true, wheelAnim);
    if (crashed) {                       // hazard blink
        if (((int)(env.time / 12)) % 2 == 0) { glow(0.13f, 0.09f, 0.014f, 1.0f, 0.6f, 0.0f); glow(-0.13f, 0.09f, 0.014f, 1.0f, 0.6f, 0.0f); }
    }
    glPopMatrix();
}
