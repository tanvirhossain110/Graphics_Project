#include "common.h"

Environment env = { 1.0f, 1.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.012f };

float frand() { return rand() / (float)RAND_MAX; }
float rangef(float a, float b) { return a + (b - a) * frand(); }
float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float smooth01(float t) { t = clampf(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }

float wrapX(float x, float period, float left) {
    float t = fmodf(x - left, period);
    if (t < 0) t += period;
    return t + left;
}

float darkness() {
    float n = 1.0f - env.day;
    float s = env.cover * 0.55f;
    return clampf(n > s ? n : s, 0.0f, 1.0f);
}

float ambient() {
    float a = 0.36f + 0.64f * env.day;
    return a * (1.0f - 0.22f * env.cover);
}

void setColorA(float r, float g, float b, float a) {
    float k = ambient();
    float night = 1.0f - env.day;
    glColor4f(clampf(r * k * (1.0f - 0.12f * night), 0, 1),
              clampf(g * k * (1.0f - 0.05f * night), 0, 1),
              clampf(b * k, 0, 1), a);
}
void setColor(float r, float g, float b) { setColorA(r, g, b, 1.0f); }

void drawCircle(float cx, float cy, float r, int seg) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= seg; i++) {
        float a = i * 2.0f * PI_F / seg;
        glVertex2f(cx + r * cosf(a), cy + r * sinf(a));
    }
    glEnd();
}

void drawEllipse(float cx, float cy, float rx, float ry, int seg) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= seg; i++) {
        float a = i * 2.0f * PI_F / seg;
        glVertex2f(cx + rx * cosf(a), cy + ry * sinf(a));
    }
    glEnd();
}

void drawRect(float x0, float y0, float x1, float y1) {
    glBegin(GL_QUADS);
    glVertex2f(x0, y0); glVertex2f(x1, y0);
    glVertex2f(x1, y1); glVertex2f(x0, y1);
    glEnd();
}

void drawText(float x, float y, const char *s, void *font) {
    glRasterPos2f(x, y);
    for (; *s; ++s) glutBitmapCharacter(font, *s);
}

float textWidth(const char *s, void *font) {
    int px = glutBitmapLength(font, (const unsigned char *)s);
    return px * 2.0f / (float)glutGet(GLUT_WINDOW_WIDTH);
}

void drawTextCentered(float cx, float y, const char *s, void *font) {
    drawText(cx - textWidth(s, font) * 0.5f, y, s, font);
}

void drawBigTextCentered(float cx, float y, const char *s, float height) {
    float sc = height / 119.05f;
    float wpx = (float)glutGet(GLUT_WINDOW_WIDTH);
    float hpx = (float)glutGet(GLUT_WINDOW_HEIGHT);
    float xs = sc * (hpx / wpx);
    float len = 0;
    for (const char *p = s; *p; ++p) len += (float)glutStrokeWidth(GLUT_STROKE_ROMAN, *p);
    glPushMatrix();
    glTranslatef(cx - len * xs * 0.5f, y, 0);
    glScalef(xs, sc, 1.0f);
    glLineWidth(3.0f);
    for (const char *p = s; *p; ++p) glutStrokeCharacter(GLUT_STROKE_ROMAN, *p);
    glLineWidth(1.0f);
    glPopMatrix();
}
