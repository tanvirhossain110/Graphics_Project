#include "scene.h"
#include "common.h"
#include <time.h>

#define ENV_PERIOD 8.0f      // trees / lamps / pedestrians repeat every 8 units
#define RAIN_N     320
#define RIPPLE_N   48
#define MAX_B      48
#define MAX_TREE   40
#define MAX_BUSH   40
#define PED_N      30
#define LAMP_N     8

// =====================================================================
//  DATA
// =====================================================================
struct Cloud  { float x, y, s, v; };
struct Star   { float x, y, ph; };
struct Drop   { float x, y, len, spd, z; };
struct Ripple { float x, y, r, life; };
struct Puff   { float x, y, r, shade; };

enum { B_GENERIC = 0, B_HOSPITAL, B_SCHOOL, B_FIRE, B_POLICE };
struct Building { float x, w, h, r, g, b; int type, roof, cols, rows; unsigned seed; };

struct Tree { float x, y, s, ph; int kind; };
struct Bush { float x, r, shade; };
struct Ped  {
    float wx, speed, phase, h;
    int dir, row, shirt, pants, skin, hair, acc, umb;
};

static Cloud  clouds[9];
static Star   stars[100];
static Drop   drops[RAIN_N];
static Ripple ripples[RIPPLE_N];
static Puff   storm[48];  static int stormCount = 0;
static Building farB[MAX_B], nearB[MAX_B];
static int   farCount = 0, nearCount = 0;
static float farPeriod = 8.0f, nearPeriod = 8.0f;
static Tree  trees[MAX_TREE]; static int treeCount = 0;
static Bush  bushes[MAX_BUSH]; static int bushCount = 0;
static Ped   peds[PED_N];
static float birdX = -1.4f, planeX = 1.5f;
static float lightning = 0.0f, boltX[9], boltY[9];

static const float PAL[][3] = {
    {0.78f,0.30f,0.26f},{0.90f,0.82f,0.62f},{0.35f,0.50f,0.70f},{0.30f,0.62f,0.58f},
    {0.92f,0.72f,0.30f},{0.62f,0.42f,0.34f},{0.55f,0.45f,0.68f},{0.70f,0.72f,0.76f},{0.28f,0.36f,0.50f}
};
static const float SHIRT[][3] = { {0.90f,0.20f,0.20f},{0.20f,0.50f,0.90f},{0.95f,0.75f,0.15f},{0.20f,0.70f,0.40f},{0.85f,0.40f,0.75f},{0.95f,0.95f,0.95f},{0.95f,0.50f,0.15f},{0.30f,0.30f,0.35f} };
static const float PANTS[][3] = { {0.15f,0.20f,0.40f},{0.20f,0.20f,0.22f},{0.45f,0.32f,0.20f},{0.30f,0.35f,0.50f},{0.60f,0.15f,0.25f} };
static const float SKIN[][3]  = { {0.98f,0.80f,0.66f},{0.85f,0.62f,0.45f},{0.62f,0.42f,0.30f},{0.45f,0.30f,0.22f} };
static const float HAIR[][3]  = { {0.08f,0.06f,0.05f},{0.30f,0.18f,0.08f},{0.70f,0.55f,0.20f},{0.40f,0.40f,0.42f} };

static unsigned hash3(unsigned a, unsigned b, unsigned c) {
    unsigned h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6)) ^ (c * 40503u);
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    return h;
}

static float lampIntensity() { return clampf((0.45f - env.day) / 0.20f, 0.0f, 1.0f); }   // lamps ON only at night

// =====================================================================
//  INIT
// =====================================================================
static void addBuilding(Building *arr, int &n, float &x, float w, float h, int type, bool isFar) {
    Building &b = arr[n++];
    b.x = x; b.w = w; b.h = h; b.type = type;
    const float *c = PAL[rand() % 9];
    b.r = c[0]; b.g = c[1]; b.b = c[2];
    if (type == B_HOSPITAL) { b.r = 0.94f; b.g = 0.95f; b.b = 0.97f; }
    if (type == B_SCHOOL)   { b.r = 0.90f; b.g = 0.64f; b.b = 0.30f; }
    if (type == B_FIRE)     { b.r = 0.82f; b.g = 0.16f; b.b = 0.14f; }
    if (type == B_POLICE)   { b.r = 0.20f; b.g = 0.34f; b.b = 0.66f; }
    b.roof = isFar ? ((rand() % 3 == 0) ? 0 : 2) : rand() % 3;
    if (type != B_GENERIC) b.roof = 0;
    b.cols = (int)((w - 0.06f) / (isFar ? 0.060f : 0.075f)); if (b.cols < 2) b.cols = 2;
    b.rows = (int)((h - (isFar ? 0.08f : 0.16f)) / (isFar ? 0.070f : 0.085f)); if (b.rows < 2) b.rows = 2;
    b.seed = (unsigned)rand();
    x += w;
}

void initScene() {
    srand(7);                          // fixed seed -> same city every run
    for (int i = 0; i < 9; i++) { clouds[i].x = rangef(-1.6f, 1.6f); clouds[i].y = rangef(0.45f, 0.92f); clouds[i].s = rangef(0.8f, 1.6f); clouds[i].v = rangef(0.0002f, 0.0007f); }
    for (int i = 0; i < 100; i++) { stars[i].x = rangef(-1, 1); stars[i].y = rangef(0.15f, 1.0f); stars[i].ph = rangef(0, 6.28f); }

    // storm cloud bank (slides in over the sun when rain starts)
    for (float x = -1.4f; x <= 1.45f; x += 0.20f) { Puff &p = storm[stormCount++]; p.x = x; p.y = 0.93f + rangef(-0.02f, 0.02f); p.r = 0.17f + rangef(-0.02f, 0.03f); p.shade = rangef(0.85f, 1.0f); }
    for (float x = -1.3f; x <= 1.45f; x += 0.23f) { Puff &p = storm[stormCount++]; p.x = x; p.y = 0.77f + rangef(-0.03f, 0.03f); p.r = 0.15f + rangef(-0.02f, 0.02f); p.shade = rangef(0.9f, 1.1f); }
    for (int i = 0; i < 11 && stormCount < 48; i++) { Puff &p = storm[stormCount++]; p.x = -1.3f + i * 0.26f + rangef(-0.05f, 0.05f); p.y = rangef(0.60f, 0.68f); p.r = rangef(0.09f, 0.12f); p.shade = rangef(0.95f, 1.15f); }

    // isFar skyline
    { float x = 0; int pat = 0;
      while (farCount < 30 && x < 9.0f) { addBuilding(farB, farCount, x, rangef(0.20f, 0.40f), rangef(0.35f, 0.80f), B_GENERIC, true); pat++; if (pat >= 22) break; }
      farPeriod = x; }
    // isNear city (hospital, school, fire station, police station + normal buildings)
    { static const int pat[16] = { 0,0,B_HOSPITAL,0,B_SCHOOL,0,0,B_FIRE,0,B_POLICE,0,0,0,0,0,0 };
      float x = 0;
      for (int i = 0; i < 16; i++) {
          if (pat[i] == 0) addBuilding(nearB, nearCount, x, rangef(0.28f, 0.40f), rangef(0.22f, 0.46f), B_GENERIC, false);
          else {
              float h = (pat[i] == B_HOSPITAL) ? 0.40f : (pat[i] == B_SCHOOL ? 0.36f : (pat[i] == B_FIRE ? 0.32f : 0.34f));
              addBuilding(nearB, nearCount, x, 0.46f, h, pat[i], false);
              nearB[nearCount - 1].cols = (pat[i] == B_FIRE) ? 4 : 4;
              nearB[nearCount - 1].rows = (pat[i] == B_FIRE) ? 1 : 2;
          }
      }
      nearPeriod = x; }

    // trees & bushes
    for (float x = 0.15f; x < ENV_PERIOD - 0.2f && treeCount < MAX_TREE; x += rangef(0.28f, 0.60f)) {
        Tree &t = trees[treeCount++]; t.x = x; t.y = rangef(-0.155f, -0.125f); t.s = rangef(0.85f, 1.25f); t.ph = rangef(0, 6.28f); t.kind = (rand() % 10 < 7) ? 0 : 1;
    }
    for (float x = 0.05f; x < ENV_PERIOD - 0.1f && bushCount < MAX_BUSH; x += rangef(0.2f, 0.5f)) {
        Bush &b = bushes[bushCount++]; b.x = x; b.r = rangef(0.022f, 0.04f); b.shade = rangef(0.8f, 1.1f);
    }

    // pedestrians
    for (int i = 0; i < PED_N; i++) {
        Ped &p = peds[i];
        p.wx = rangef(0, ENV_PERIOD); p.dir = (rand() % 2) ? 1 : -1; p.speed = rangef(0.0012f, 0.0028f);
        p.phase = rangef(0, 6.28f); p.row = rand() % 2; p.h = (rand() % 6 == 0) ? 0.095f : rangef(0.125f, 0.145f);
        p.shirt = rand() % 8; p.pants = rand() % 5; p.skin = rand() % 4; p.hair = rand() % 4; p.acc = rand() % 3; p.umb = rand() % 8;
    }
    for (int i = 0; i < RAIN_N; i++) { drops[i].x = rangef(-1.0f, 1.5f); drops[i].y = rangef(-1.0f, 1.2f); drops[i].len = rangef(0.04f, 0.10f); drops[i].spd = rangef(0.025f, 0.045f); drops[i].z = rangef(0.4f, 1.0f); }
    for (int i = 0; i < RIPPLE_N; i++) ripples[i].life = 0;

    srand((unsigned)time(NULL));
}

// =====================================================================
//  UPDATE
// =====================================================================
static void makeBolt() {
    float x = rangef(-0.8f, 0.8f), y = 0.95f;
    for (int i = 0; i < 9; i++) { boltX[i] = x; boltY[i] = y; x += rangef(-0.06f, 0.06f); y -= 0.07f; }
}

void updateScene() {
    // day <-> night
    if (env.day < env.targetDay) { env.day += 0.004f; if (env.day > env.targetDay) env.day = env.targetDay; }
    else if (env.day > env.targetDay) { env.day -= 0.004f; if (env.day < env.targetDay) env.day = env.targetDay; }
    // storm clouds arrive first, then the rain starts
    if (env.rainOn) env.cover = clampf(env.cover + 0.007f, 0, 1); else env.cover = clampf(env.cover - 0.008f, 0, 1);
    bool raining = env.rainOn && env.cover > 0.55f;
    env.rain = clampf(env.rain + (raining ? 0.012f : -0.012f), 0, 1);

    for (int i = 0; i < 9; i++) {
        clouds[i].x += clouds[i].v - env.speed * 0.08f;
        if (clouds[i].x < -1.8f) clouds[i].x = 1.8f;
        if (clouds[i].x >  1.8f) clouds[i].x = -1.8f;
    }
    birdX += 0.0030f; if (birdX > 1.6f) birdX = -1.6f;
    planeX -= 0.0026f; if (planeX < -1.5f) planeX = 1.5f;

    if (env.rain > 0.01f) {
        float slant = 0.22f + env.speed * 8.0f;
        for (int i = 0; i < RAIN_N; i++) {
            drops[i].y -= drops[i].spd * (0.6f + 0.4f * drops[i].z) * 1.3f;
            drops[i].x -= drops[i].spd * slant * 0.6f;
            if (drops[i].y < -1.05f || drops[i].x < -1.3f) { drops[i].y = rangef(1.0f, 1.3f); drops[i].x = rangef(-1.0f, 1.6f); }
        }
        if (frand() < 0.45f * env.rain) {
            for (int i = 0; i < RIPPLE_N; i++) if (ripples[i].life <= 0) {
                ripples[i].x = rangef(-1.0f, 1.0f);
                ripples[i].y = (frand() < 0.75f) ? rangef(-0.98f, -0.32f) : rangef(-0.27f, -0.19f);
                ripples[i].r = 0.004f; ripples[i].life = 1.0f; break;
            }
        }
    }
    for (int i = 0; i < RIPPLE_N; i++) if (ripples[i].life > 0) { ripples[i].r += 0.0011f; ripples[i].life -= 0.03f; ripples[i].x -= env.speed; }

    if (lightning > 0) { lightning *= 0.90f; if (lightning < 0.03f) lightning = 0; }
    if (env.rain > 0.7f && lightning == 0 && rand() % 450 == 0) { lightning = 1.0f; makeBolt(); }

    for (int i = 0; i < PED_N; i++) {
        peds[i].wx += peds[i].dir * peds[i].speed * (1.0f + 0.6f * env.rain);
        peds[i].phase += peds[i].speed * 60.0f * (1.0f + 0.6f * env.rain);
        if (peds[i].wx < 0) peds[i].wx += ENV_PERIOD;
        if (peds[i].wx > ENV_PERIOD) peds[i].wx -= ENV_PERIOD;
    }
}

// =====================================================================
//  SKY
// =====================================================================
static void mix3(const float *a, const float *b, float t, float *o) { for (int i = 0; i < 3; i++) o[i] = lerpf(a[i], b[i], t); }

static void drawSky() {
    float d = env.day;
    const float topD[3] = { 0.20f, 0.50f, 0.92f }, horD[3] = { 0.62f, 0.84f, 1.00f };
    const float topN[3] = { 0.02f, 0.03f, 0.12f }, horN[3] = { 0.10f, 0.12f, 0.28f };
    float top[3], hor[3], t2[3], h2[3];
    mix3(topN, topD, d, top); mix3(horN, horD, d, hor);
    float tint = 4.0f * d * (1.0f - d);                      // sunrise / sunset glow
    hor[0] = clampf(hor[0] + 0.40f * tint, 0, 1); hor[1] = clampf(hor[1] + 0.14f * tint, 0, 1); hor[2] = clampf(hor[2] - 0.12f * tint, 0, 1);
    float k = 0.35f + 0.65f * d;
    const float topS[3] = { 0.22f * k, 0.25f * k, 0.30f * k }, horS[3] = { 0.42f * k, 0.45f * k, 0.50f * k };
    mix3(top, topS, env.cover, t2); mix3(hor, horS, env.cover, h2);
    glBegin(GL_QUADS);
    glColor3f(h2[0], h2[1], h2[2]); glVertex2f(-1, GROUND_Y); glVertex2f(1, GROUND_Y);
    glColor3f(t2[0], t2[1], t2[2]); glVertex2f(1, 1); glVertex2f(-1, 1);
    glEnd();
}

static void drawStars() {
    float a = (1.0f - env.day) * (1.0f - env.cover);
    if (a < 0.05f) return;
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 100; i++) {
        float tw = 0.55f + 0.45f * sinf(env.time * 0.05f + stars[i].ph);
        glColor4f(1.0f, 1.0f, 0.92f, a * tw);
        glVertex2f(stars[i].x, stars[i].y);
    }
    glEnd();
    glPointSize(1.0f);
}

static void drawSunMoon() {
    float d = env.day, vis = 1.0f - env.cover;
    if (vis < 0.02f) return;
    // SUN : sinks behind the skyline when it gets dark
    if (d > 0.02f) {
        float sx = 0.70f - 0.15f * (1.0f - d), sy = -0.15f + 0.95f * d;
        float cr = 1.0f, cg = 0.55f + 0.40f * d, cb = 0.15f + 0.30f * d;
        for (int k = 3; k >= 0; k--) { glColor4f(cr, cg, cb, 0.09f * vis); drawCircle(sx, sy, 0.10f + 0.045f * k, 36); }
        glColor4f(cr, cg * 0.95f, cb * 0.7f, vis);  drawCircle(sx, sy, 0.085f, 36);
        glColor4f(1.0f, 0.97f, 0.65f, vis);          drawCircle(sx, sy, 0.055f, 36);
        glColor4f(1.0f, 0.88f, 0.30f, 0.9f * vis);
        glLineWidth(2.5f);
        glBegin(GL_LINES);
        for (int i = 0; i < 12; i++) {
            float a = env.time * 0.005f + i * PI_F / 6.0f;
            float r1 = 0.150f + 0.020f * sinf(env.time * 0.05f + i);
            glVertex2f(sx + 0.105f * cosf(a), sy + 0.105f * sinf(a));
            glVertex2f(sx + r1 * cosf(a),     sy + r1 * sinf(a));
        }
        glEnd();
        glLineWidth(1.0f);
    }
    // MOON : rises as it gets dark
    if (d < 0.9f) {
        float mx = -0.62f + 0.10f * d, my = -0.15f + 0.95f * (1.0f - d);
        float a = vis * clampf((0.9f - d) * 3.0f, 0, 1);
        for (int k = 3; k >= 0; k--) { glColor4f(0.8f, 0.85f, 1.0f, 0.07f * a); drawCircle(mx, my, 0.07f + 0.035f * k, 32); }
        glColor4f(0.96f, 0.96f, 0.86f, a);  drawCircle(mx, my, 0.062f, 36);
        glColor4f(0.80f, 0.80f, 0.72f, a);
        drawCircle(mx - 0.02f, my + 0.015f, 0.012f, 14); drawCircle(mx + 0.02f, my - 0.018f, 0.016f, 14); drawCircle(mx + 0.012f, my + 0.030f, 0.008f, 12);
    }
}

static void cloudPuff(float x, float y, float s) {
    drawCircle(x, y, 0.050f * s, 20);
    drawCircle(x + 0.060f * s, y + 0.025f * s, 0.065f * s, 20);
    drawCircle(x + 0.125f * s, y, 0.050f * s, 20);
    drawCircle(x - 0.055f * s, y - 0.005f * s, 0.040f * s, 20);
    drawCircle(x + 0.030f * s, y + 0.045f * s, 0.045f * s, 20);
    drawEllipse(x + 0.035f * s, y - 0.020f * s, 0.100f * s, 0.030f * s, 20);
}
static void drawClouds() {
    float c = lerpf(1.0f, 0.55f, env.cover);
    setColor(c, c, c * 1.02f);
    for (int i = 0; i < 9; i++) cloudPuff(clouds[i].x, clouds[i].y, clouds[i].s);
}

static void drawStorm() {
    float t = smooth01(env.cover);
    if (t < 0.002f) return;
    float off = (1.0f - t) * 2.7f;                   // slides in from the right
    float c0 = 0.20f + 0.12f * env.day + lightning * 0.35f;
    for (int i = 0; i < stormCount; i++) {
        float c = c0 * storm[i].shade;
        glColor3f(c, c * 1.03f, c * 1.12f);
        drawCircle(storm[i].x + off, storm[i].y, storm[i].r, 28);
    }
}

static void drawBolt() {
    if (lightning < 0.35f) return;
    glColor4f(1, 1, 1, lightning);
    glLineWidth(3.0f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i < 9; i++) glVertex2f(boltX[i], boltY[i]);
    glEnd();
    glLineWidth(1.5f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(boltX[4], boltY[4]); glVertex2f(boltX[4] + 0.07f, boltY[4] - 0.06f); glVertex2f(boltX[4] + 0.05f, boltY[4] - 0.14f);
    glEnd();
    glLineWidth(1.0f);
}

static void drawBirds() {
    if (env.day < 0.55f || env.cover > 0.5f) return;
    float a = clampf((env.day - 0.55f) * 3.0f, 0, 1) * (1.0f - env.cover * 2.0f);
    static const float off[5][2] = { {0,0},{-0.12f,0.07f},{-0.24f,-0.04f},{-0.34f,0.10f},{-0.46f,0.02f} };
    glColor4f(0.08f, 0.08f, 0.10f, a);
    glLineWidth(2.0f);
    for (int i = 0; i < 5; i++) {
        float bx = birdX + off[i][0], by = 0.72f + off[i][1] + 0.015f * sinf(env.time * 0.04f + i);
        float w = 0.020f * sinf(env.time * 0.28f + i * 1.3f);
        glBegin(GL_LINE_STRIP);
        glVertex2f(bx - 0.028f, by + w); glVertex2f(bx - 0.010f, by + 0.006f + w * 0.3f);
        glVertex2f(bx, by); glVertex2f(bx + 0.010f, by + 0.006f + w * 0.3f); glVertex2f(bx + 0.028f, by + w);
        glEnd();
    }
    glLineWidth(1.0f);
}

static void drawPlane() {
    if (env.cover > 0.7f) return;
    glPushMatrix();
    glTranslatef(planeX, 0.60f, 0);
    glScalef(-0.9f, 0.9f, 1);                        // flies right -> left
    setColor(0.95f, 0.96f, 0.98f); drawEllipse(0, 0, 0.100f, 0.016f, 24);
    setColor(0.85f, 0.88f, 0.92f);
    glBegin(GL_TRIANGLES); glVertex2f(0.095f, 0.012f); glVertex2f(0.125f, 0); glVertex2f(0.095f, -0.012f); glEnd();
    setColor(0.90f, 0.15f, 0.20f);
    glBegin(GL_POLYGON); glVertex2f(-0.095f, 0.010f); glVertex2f(-0.120f, 0.055f); glVertex2f(-0.080f, 0.055f); glVertex2f(-0.050f, 0.012f); glEnd();
    setColor(0.78f, 0.82f, 0.88f);
    glBegin(GL_POLYGON); glVertex2f(-0.020f, -0.004f); glVertex2f(0.030f, -0.004f); glVertex2f(-0.020f, -0.055f); glVertex2f(-0.050f, -0.055f); glEnd();
    setColor(0.40f, 0.42f, 0.46f); drawEllipse(0.005f, -0.022f, 0.020f, 0.008f, 12);
    glColor3f(0.25f, 0.45f, 0.65f);
    for (int i = 0; i < 8; i++) drawCircle(-0.06f + i * 0.015f, 0.004f, 0.003f, 6);
    if (darkness() > 0.4f) {
        glColor4f(1, 0.1f, 0.1f, 1); drawCircle(-0.03f, -0.054f, 0.004f, 8);
        if (sinf(env.time * 0.3f) > 0.6f) { glColor4f(1, 1, 1, 0.9f); drawCircle(-0.118f, 0.056f, 0.006f, 8); glColor4f(1, 1, 1, 0.3f); drawCircle(-0.118f, 0.056f, 0.016f, 12); }
    }
    glPopMatrix();
}

// =====================================================================
//  BUILDINGS
// =====================================================================
static void drawWindows(const Building &b, float x0, float y0, float y1, bool isFar, float bottomRes) {
    float mx = 0.03f * (isFar ? 0.7f : 1.0f);
    float cw = (b.w - 2 * mx) / b.cols;
    float rh = ((y1 - 0.05f) - (y0 + bottomRes)) / b.rows;
    float ww = cw * 0.58f, wh = rh * 0.56f;
    float nf = clampf((darkness() - 0.30f) / 0.40f, 0, 1);
    float amb = ambient();
    glBegin(GL_QUADS);
    for (int r = 0; r < b.rows; r++) for (int c = 0; c < b.cols; c++) {
        unsigned h = hash3(b.seed, c, r);
        bool lit = (h % 100) < 58;
        float v = ((h >> 8) % 100) / 100.0f * 0.08f;
        float dr = (0.55f + v) * amb, dg = (0.78f + v) * amb, db = 0.92f * amb;
        if (lit) glColor3f(lerpf(dr, 1.00f, nf), lerpf(dg, 0.84f - v, nf), lerpf(db, 0.40f + v, nf));
        else     glColor3f(dr * (1 - 0.55f * nf), dg * (1 - 0.55f * nf), db * (1 - 0.45f * nf));
        float wx = x0 + mx + c * cw + (cw - ww) * 0.5f;
        float wy = y0 + bottomRes + r * rh + (rh - wh) * 0.5f;
        glVertex2f(wx, wy); glVertex2f(wx + ww, wy); glVertex2f(wx + ww, wy + wh); glVertex2f(wx, wy + wh);
    }
    glEnd();
}

static void drawSign(float cx, float y, float w, const char *txt, float r, float g, float b) {
    setColor(r, g, b); drawRect(cx - w * 0.5f, y, cx + w * 0.5f, y + 0.030f);
    glColor3f(1, 1, 1);
    if (cx > -1.0f && cx < 1.0f) drawTextCentered(cx, y + 0.009f, txt, GLUT_BITMAP_HELVETICA_12);
}

static void drawBuilding(const Building &b, float sx, bool isFar) {
    float haze = isFar ? 0.55f : 0.0f;
    float cr = lerpf(b.r, 0.60f, haze), cg = lerpf(b.g, 0.72f, haze), cb = lerpf(b.b, 0.88f, haze);
    float x0 = sx, x1 = sx + b.w, y0 = GROUND_Y, y1 = GROUND_Y + b.h;
    float nf = clampf((darkness() - 0.30f) / 0.40f, 0, 1);

    setColor(cr, cg, cb);               drawRect(x0, y0, x1, y1);
    setColor(cr * 0.80f, cg * 0.80f, cb * 0.80f); drawRect(x1 - b.w * 0.10f, y0, x1, y1);   // shaded side

    // roofs
    if (b.roof == 0 || b.type != B_GENERIC) {
        setColor(cr * 0.62f, cg * 0.62f, cb * 0.62f); drawRect(x0 - 0.008f, y1, x1 + 0.008f, y1 + 0.014f);
        if (b.type == B_GENERIC) {
            setColor(0.52f, 0.53f, 0.56f); drawRect(x0 + b.w * 0.15f, y1 + 0.014f, x0 + b.w * 0.15f + 0.05f, y1 + 0.036f);
            if (b.seed % 2) { setColor(0.45f, 0.30f, 0.22f); drawRect(x1 - 0.09f, y1 + 0.014f, x1 - 0.045f, y1 + 0.05f);
                              glBegin(GL_TRIANGLES); glVertex2f(x1 - 0.095f, y1 + 0.05f); glVertex2f(x1 - 0.04f, y1 + 0.05f); glVertex2f(x1 - 0.0675f, y1 + 0.068f); glEnd(); }
        }
    } else if (b.roof == 1) {
        setColor(0.55f, 0.20f, 0.18f);
        glBegin(GL_TRIANGLES); glVertex2f(x0 - 0.01f, y1); glVertex2f(x1 + 0.01f, y1); glVertex2f(x0 + b.w * 0.5f, y1 + 0.085f); glEnd();
    } else {                                       // tower + antenna + blinking beacon
        setColor(cr * 0.9f, cg * 0.9f, cb * 0.9f); drawRect(x0 + b.w * 0.25f, y1, x0 + b.w * 0.75f, y1 + 0.055f);
        float ax = x0 + b.w * 0.5f;
        setColor(0.3f, 0.3f, 0.34f); glLineWidth(2); glBegin(GL_LINES); glVertex2f(ax, y1 + 0.055f); glVertex2f(ax, y1 + 0.13f); glEnd(); glLineWidth(1);
        if (sinf(env.time * 0.08f + b.seed) > 0.0f) { glColor4f(1, 0.1f, 0.1f, 1); drawCircle(ax, y1 + 0.132f, 0.006f, 8); if (nf > 0.3f) { glColor4f(1, 0.1f, 0.1f, 0.3f); drawCircle(ax, y1 + 0.132f, 0.022f, 12); } }
    }

    float res = isFar ? 0.02f : 0.11f;
    if (b.type == B_SCHOOL) res = 0.17f;
    if (b.type == B_FIRE)   res = 0.16f;
    if (b.type == B_HOSPITAL || b.type == B_POLICE) res = 0.15f;
    drawWindows(b, x0, y0, y1, isFar, res);
    if (isFar) return;

    float cx = x0 + b.w * 0.5f;
    // door
    if (b.type != B_FIRE) {
        setColor(0.30f, 0.20f, 0.15f); drawRect(cx - 0.022f, y0, cx + 0.022f, y0 + 0.075f);
        glColor4f(1.0f, 0.82f, 0.4f, 0.55f * nf); drawRect(cx - 0.016f, y0 + 0.004f, cx + 0.016f, y0 + 0.070f);
        setColor(cr * 0.55f + 0.1f, cg * 0.35f, cb * 0.35f);
        glBegin(GL_QUADS); glVertex2f(cx - 0.034f, y0 + 0.075f); glVertex2f(cx + 0.034f, y0 + 0.075f); glVertex2f(cx + 0.026f, y0 + 0.092f); glVertex2f(cx - 0.026f, y0 + 0.092f); glEnd();
    }
    switch (b.type) {
    case B_HOSPITAL:
        drawSign(cx, y1 - 0.065f, b.w * 0.8f, "HOSPITAL", 0.12f, 0.30f, 0.75f);
        setColor(0.12f, 0.30f, 0.75f); drawRect(x0 - 0.008f, y1 + 0.014f, x1 + 0.008f, y1 + 0.028f);
        if (nf > 0.2f) { glColor4f(1, 0.1f, 0.1f, 0.30f * nf); drawCircle(cx, y1 - 0.12f, 0.055f, 20); }
        glColor3f(0.95f, 0.10f, 0.10f);
        drawRect(cx - 0.007f, y1 - 0.150f, cx + 0.007f, y1 - 0.092f); drawRect(cx - 0.029f, y1 - 0.128f, cx + 0.029f, y1 - 0.114f);
        break;
    case B_SCHOOL: {
        drawSign(cx, y0 + 0.105f, b.w * 0.6f, "SCHOOL", 0.15f, 0.30f, 0.65f);
        // clock
        float ky = y1 - 0.06f;
        glColor3f(1, 1, 0.95f); drawCircle(cx, ky, 0.028f, 24);
        glColor3f(0.1f, 0.1f, 0.1f); glLineWidth(2);
        float am = env.time * 0.006f, ah = env.time * 0.0005f;
        glBegin(GL_LINES); glVertex2f(cx, ky); glVertex2f(cx + 0.022f * sinf(am), ky + 0.022f * cosf(am)); glVertex2f(cx, ky); glVertex2f(cx + 0.014f * sinf(ah), ky + 0.014f * cosf(ah)); glEnd(); glLineWidth(1);
        // flag
        float px = x0 + b.w * 0.82f, py = y1 + 0.014f;
        setColor(0.7f, 0.72f, 0.75f); drawRect(px - 0.003f, py, px + 0.003f, py + 0.12f);
        setColor(0.0f, 0.48f, 0.22f);
        glBegin(GL_QUAD_STRIP);
        for (int i = 0; i <= 12; i++) { float u = i / 12.0f; float w = sinf(env.time * 0.15f - u * 4.0f) * 0.010f * u; glVertex2f(px + 0.003f + u * 0.075f, py + 0.12f + w); glVertex2f(px + 0.003f + u * 0.075f, py + 0.075f + w); }
        glEnd();
        glColor3f(0.9f, 0.1f, 0.1f); drawCircle(px + 0.035f, py + 0.097f + sinf(env.time * 0.15f - 1.6f) * 0.004f, 0.012f, 12);
        break; }
    case B_FIRE: {
        setColor(0.55f, 0.56f, 0.60f); drawRect(cx - 0.12f, y0, cx + 0.12f, y0 + 0.125f);
        setColor(0.38f, 0.39f, 0.43f); glBegin(GL_LINES); for (int i = 1; i < 8; i++) { glVertex2f(cx - 0.12f, y0 + i * 0.0155f); glVertex2f(cx + 0.12f, y0 + i * 0.0155f); } glEnd();
        drawSign(cx, y0 + 0.14f, b.w * 0.8f, "FIRE STATION", 0.10f, 0.10f, 0.12f);
        bool red = sinf(env.time * 0.2f) > 0;
        glColor3f(red ? 1.0f : 1.0f, red ? 0.1f : 0.6f, red ? 0.1f : 0.0f); drawCircle(cx, y1 + 0.026f, 0.010f, 10);
        glColor4f(red ? 1.0f : 1.0f, red ? 0.1f : 0.6f, 0.0f, 0.25f + 0.2f * nf); drawCircle(cx, y1 + 0.026f, 0.034f, 14);
        break; }
    case B_POLICE: {
        drawSign(cx, y0 + 0.105f, b.w * 0.6f, "POLICE", 0.08f, 0.12f, 0.35f);
        bool red = sinf(env.time * 0.22f) > 0;
        glColor3f(0.95f, 0.1f, 0.1f); drawCircle(cx - 0.05f, y1 + 0.026f, 0.010f, 10);
        glColor3f(0.1f, 0.3f, 1.0f);  drawCircle(cx + 0.05f, y1 + 0.026f, 0.010f, 10);
        if (red) glColor4f(1, 0.1f, 0.1f, 0.30f + 0.2f * nf); else glColor4f(0.1f, 0.3f, 1, 0.30f + 0.2f * nf);
        drawCircle(red ? cx - 0.05f : cx + 0.05f, y1 + 0.026f, 0.034f, 14);
        break; }
    default: break;
    }
}

static void drawBuildingLayer(Building *arr, int n, float period, float parallax, bool isFar) {
    float off = env.scroll * parallax;
    for (int i = 0; i < n; i++) {
        float sx = wrapX(arr[i].x - off, period, -1.6f);
        if (sx > 1.05f || sx + arr[i].w < -1.05f) continue;
        drawBuilding(arr[i], sx, isFar);
    }
}

// =====================================================================
//  GROUND, TREES, SIDEWALK, LAMPS, PEDESTRIANS
// =====================================================================
static void drawGrass() {
    glBegin(GL_QUADS);
    setColor(0.10f, 0.58f, 0.20f); glVertex2f(-1, GROUND_Y); glVertex2f(1, GROUND_Y);
    setColor(0.06f, 0.44f, 0.14f); glVertex2f(1, SIDEWALK_TOP); glVertex2f(-1, SIDEWALK_TOP);
    glEnd();
}

static void drawBushes() {
    for (int i = 0; i < bushCount; i++) {
        float sx = wrapX(bushes[i].x - env.scroll, ENV_PERIOD, -1.3f);
        if (sx > 1.1f || sx < -1.1f) continue;
        float sw = sinf(env.time * 0.04f + i) * 0.002f * (1 + 2 * env.rain);
        float r = bushes[i].r, y = -0.155f;
        setColor(0.05f * bushes[i].shade, 0.42f * bushes[i].shade, 0.12f * bushes[i].shade);  drawCircle(sx + sw, y + r * 0.6f, r, 16);
        setColor(0.10f * bushes[i].shade, 0.55f * bushes[i].shade, 0.16f * bushes[i].shade);  drawCircle(sx - r * 0.7f + sw, y + r * 0.4f, r * 0.75f, 16); drawCircle(sx + r * 0.7f + sw, y + r * 0.4f, r * 0.7f, 16);
        if (i % 3 == 0) { glColor3f(0.95f, 0.35f, 0.5f); drawCircle(sx + sw, y + r * 1.1f, 0.005f, 8); drawCircle(sx - r * 0.5f + sw, y + r * 0.8f, 0.005f, 8); }
    }
}

static void drawTree(const Tree &t, float sx) {
    // gentle breeze all the time, stronger in rain
    float wind = 1.0f + 2.4f * env.rain;
    float sway = (sinf(env.time * 0.035f + t.ph) * 0.006f + sinf(env.time * 0.011f + t.ph * 2) * 0.003f) * wind;
    float s = t.s, y = t.y;
    glColor4f(0, 0, 0, 0.18f); drawEllipse(sx + 0.02f * s, y - 0.005f, 0.06f * s, 0.010f, 20);
    float tw = 0.014f * s, th = 0.13f * s;
    setColor(0.42f, 0.26f, 0.12f);
    glBegin(GL_QUADS);
    glVertex2f(sx - tw, y); glVertex2f(sx + tw, y);
    glVertex2f(sx + tw * 0.6f + sway * 0.5f, y + th); glVertex2f(sx - tw * 0.6f + sway * 0.5f, y + th);
    glEnd();
    if (t.kind == 0) {                              // broad-leaf tree
        float cy = y + th;
        setColor(0.04f, 0.45f, 0.12f);  drawCircle(sx + sway * 0.8f, cy + 0.03f * s, 0.060f * s, 24);
        setColor(0.07f, 0.55f, 0.15f);  drawCircle(sx - 0.04f * s + sway * 0.6f, cy + 0.005f * s, 0.048f * s, 22);
        setColor(0.05f, 0.50f, 0.13f);  drawCircle(sx + 0.045f * s + sway * 1.0f, cy + 0.005f * s, 0.048f * s, 22);
        setColor(0.14f, 0.68f, 0.22f);  drawCircle(sx - 0.01f * s + sway * 1.3f, cy + 0.06f * s, 0.040f * s, 20);
        setColor(0.25f, 0.78f, 0.30f);  drawCircle(sx - 0.02f * s + sway * 1.4f, cy + 0.07f * s, 0.018f * s, 14);
    } else {                                        // pine
        for (int i = 0; i < 3; i++) {
            float by = y + th * 0.55f + i * 0.055f * s, hw = (0.058f - i * 0.015f) * s, k = (0.4f + i * 0.3f);
            setColor(0.03f, 0.36f + i * 0.05f, 0.14f);
            glBegin(GL_TRIANGLES);
            glVertex2f(sx - hw + sway * k * 0.6f, by); glVertex2f(sx + hw + sway * k * 0.6f, by); glVertex2f(sx + sway * (k + 0.5f), by + 0.085f * s);
            glEnd();
        }
    }
}
static void drawTrees() {
    for (int i = 0; i < treeCount; i++) {
        float sx = wrapX(trees[i].x - env.scroll, ENV_PERIOD, -1.3f);
        if (sx > 1.15f || sx < -1.15f) continue;
        drawTree(trees[i], sx);
    }
}

static void drawSidewalk() {
    setColor(0.74f, 0.74f, 0.76f);  drawRect(-1, SIDEWALK_BOTTOM, 1, SIDEWALK_TOP);
    setColor(0.60f, 0.60f, 0.63f);  drawRect(-1, SIDEWALK_TOP - 0.008f, 1, SIDEWALK_TOP);
    setColor(0.62f, 0.62f, 0.66f);
    glLineWidth(1);
    glBegin(GL_LINES);
    float o = fmodf(env.scroll, 0.25f);
    for (int i = -1; i < 10; i++) { float x = -1.0f + i * 0.25f - o; glVertex2f(x, SIDEWALK_TOP - 0.008f); glVertex2f(x - 0.03f, SIDEWALK_BOTTOM + 0.012f); }
    glEnd();
    // red/white curb
    float co = fmodf(env.scroll, 0.2f);
    glBegin(GL_QUADS);
    for (int i = -1; i < 11; i++) {
        float x = -1.0f + i * 0.1f - co * 0.5f;
        if (i % 2 == 0) setColor(0.85f, 0.15f, 0.15f); else setColor(0.95f, 0.95f, 0.95f);
        glVertex2f(x, SIDEWALK_BOTTOM + 0.010f); glVertex2f(x + 0.1f, SIDEWALK_BOTTOM + 0.010f);
        glVertex2f(x + 0.1f, SIDEWALK_BOTTOM);   glVertex2f(x, SIDEWALK_BOTTOM);
    }
    glEnd();
}

static float lampX(int i) { return wrapX(i * 1.0f + 0.25f - env.scroll, ENV_PERIOD, -1.3f); }

static void drawLamps() {
    float I = lampIntensity();
    for (int i = 0; i < LAMP_N; i++) {
        float px = lampX(i);
        if (px > 1.2f || px < -1.2f) continue;
        float base = -0.205f, top = base + 0.34f;
        setColor(0.22f, 0.24f, 0.28f);
        drawRect(px - 0.005f, base, px + 0.005f, top);
        drawRect(px - 0.013f, base, px + 0.013f, base + 0.018f);
        glLineWidth(3);
        glBegin(GL_LINE_STRIP); glVertex2f(px, top - 0.02f); glVertex2f(px + 0.012f, top + 0.012f); glVertex2f(px + 0.07f, top + 0.012f); glEnd();
        glLineWidth(1);
        float hx = px + 0.07f, hy = top + 0.004f;
        setColor(0.22f, 0.24f, 0.28f);
        glBegin(GL_POLYGON); glVertex2f(hx - 0.022f, hy + 0.008f); glVertex2f(hx + 0.022f, hy + 0.008f); glVertex2f(hx + 0.016f, hy - 0.004f); glVertex2f(hx - 0.016f, hy - 0.004f); glEnd();
        if (I > 0.01f) {
            float fl = 1.0f - 0.04f * sinf(env.time * 0.3f + i * 3);
            glBegin(GL_TRIANGLES);                      // light cone
            glColor4f(1.0f, 0.92f, 0.45f, 0.30f * I * fl); glVertex2f(hx, hy - 0.004f);
            glColor4f(1.0f, 0.88f, 0.30f, 0.02f);          glVertex2f(hx - 0.13f, SIDEWALK_BOTTOM); glVertex2f(hx + 0.13f, SIDEWALK_BOTTOM);
            glEnd();
            glColor4f(1.0f, 0.92f, 0.45f, 0.20f * I); drawEllipse(hx, -0.235f, 0.15f, 0.025f, 24);   // light pool
            glColor4f(1.0f, 0.95f, 0.60f, 0.18f * I); drawCircle(hx, hy - 0.006f, 0.05f, 20);
            glColor4f(1.0f, 0.95f, 0.60f, 0.32f * I); drawCircle(hx, hy - 0.006f, 0.028f, 20);
            glColor4f(1.0f, 1.0f, 0.88f, I);          drawCircle(hx, hy - 0.006f, 0.012f, 16);
        } else {
            setColor(0.85f, 0.85f, 0.70f); drawCircle(hx, hy - 0.006f, 0.008f, 12);
        }
    }
}

static void drawPed(const Ped &p, float sx, float feetY, float scale) {
    float u = p.h * scale, legL = 0.46f * u, torsoH = 0.30f * u, headR = 0.085f * u;
    float hipY = legL, shY = hipY + torsoH, headY = shY + headR * 1.25f;
    float sw = sinf(p.phase);
    const float *sh = SHIRT[p.shirt], *pa = PANTS[p.pants], *sk = SKIN[p.skin], *ha = HAIR[p.hair];
    glPushMatrix();
    glTranslatef(sx, feetY, 0);
    glScalef((float)p.dir, 1, 1);
    glColor4f(0, 0, 0, 0.18f); drawEllipse(0, 0, 0.035f * scale, 0.006f, 12);
    glLineWidth(2.6f);
    for (int i = 0; i < 2; i++) {                      // legs
        float a = sw * 0.55f * (i ? 1.0f : -1.0f);
        float fx = sinf(a) * legL, fy = hipY - cosf(a) * legL;
        setColor(pa[0] * (i ? 1.0f : 0.8f), pa[1] * (i ? 1.0f : 0.8f), pa[2] * (i ? 1.0f : 0.8f));
        glBegin(GL_LINES); glVertex2f(0, hipY); glVertex2f(fx, fy); glEnd();
        setColor(0.08f, 0.08f, 0.09f); drawEllipse(fx + 0.004f, fy + 0.002f, 0.010f * scale, 0.004f, 8);
    }
    if (p.acc == 1) { setColor(0.20f, 0.30f, 0.60f); drawRect(-0.19f * u, shY - 0.22f * u, -0.08f * u, shY - 0.01f * u); }   // backpack
    setColor(sh[0], sh[1], sh[2]);                     // torso
    glBegin(GL_QUADS); glVertex2f(-0.10f * u, hipY); glVertex2f(0.10f * u, hipY); glVertex2f(0.09f * u, shY); glVertex2f(-0.09f * u, shY); glEnd();
    bool umb = (env.rain > 0.35f) && (p.umb < 6);
    for (int i = 0; i < 2; i++) {                      // arms
        float a = -sw * 0.5f * (i ? 1.0f : -1.0f);
        float ex = sinf(a) * 0.30f * u, ey = shY - 0.03f * u - cosf(a) * 0.30f * u;
        if (umb && i == 1) { ex = 0.15f * u; ey = shY + 0.04f * u; }
        setColor(sh[0] * 0.9f, sh[1] * 0.9f, sh[2] * 0.9f);
        glBegin(GL_LINES); glVertex2f(0, shY - 0.03f * u); glVertex2f(ex, ey); glEnd();
        setColor(sk[0], sk[1], sk[2]); drawCircle(ex, ey, 0.025f * u, 8);
        if (p.acc == 2 && i == 1 && !umb) { setColor(0.9f, 0.7f, 0.2f); drawRect(ex - 0.05f * u, ey - 0.12f * u, ex + 0.05f * u, ey - 0.02f * u); }  // shopping bag
    }
    glLineWidth(1);
    setColor(sk[0], sk[1], sk[2]);  drawCircle(0, headY, headR, 14);
    drawCircle(0, shY + 0.02f * u, 0.035f * u, 8);
    glBegin(GL_TRIANGLES); glVertex2f(headR * 0.95f, headY + 0.01f * u); glVertex2f(headR * 1.35f, headY - 0.01f * u); glVertex2f(headR * 0.95f, headY - 0.03f * u); glEnd();
    setColor(ha[0], ha[1], ha[2]);                     // hair
    glBegin(GL_TRIANGLE_FAN); glVertex2f(0, headY);
    for (int i = 0; i <= 10; i++) { float a = (40.0f + i * 18.0f) * PI_F / 180.0f; glVertex2f(headR * 1.04f * cosf(a), headY + headR * 1.04f * sinf(a)); }
    glEnd();
    if (umb) {                                         // umbrella opens when it rains
        float cx = 0.15f * u, cy = headY + headR + 0.10f * u, R = 0.50f * u;
        const float *uc = SHIRT[(p.shirt + 3) % 8];
        glColor3f(0.15f, 0.15f, 0.18f); glLineWidth(1.5f);
        glBegin(GL_LINES); glVertex2f(cx, shY + 0.04f * u); glVertex2f(cx, cy); glEnd();
        for (int s = 0; s < 6; s++) {
            if (s % 2) setColor(uc[0], uc[1], uc[2]); else setColor(uc[0] * 0.65f, uc[1] * 0.65f, uc[2] * 0.65f);
            glBegin(GL_TRIANGLE_FAN); glVertex2f(cx, cy - 0.02f * u);
            for (int k = 0; k <= 4; k++) { float a = PI_F * (s * 4 + k) / 24.0f; glVertex2f(cx + R * cosf(a) , cy + R * 0.45f * sinf(a)); }
            glEnd();
        }
        glLineWidth(1);
    }
    glPopMatrix();
}

static void drawPeds() {
    for (int row = 0; row < 2; row++)                  // isFar row first, then isNear row
        for (int i = 0; i < PED_N; i++) {
            if (peds[i].row != row) continue;
            float sx = wrapX(peds[i].wx - env.scroll, ENV_PERIOD, -1.3f);
            if (sx > 1.1f || sx < -1.1f) continue;
            drawPed(peds[i], sx, row == 0 ? -0.215f : -0.255f, row == 0 ? 0.9f : 1.0f);
        }
}

// =====================================================================
//  ROAD
// =====================================================================
static void drawRoad() {
    float wet = env.rain;
    glBegin(GL_QUADS);
    setColor(0.22f - 0.07f * wet, 0.23f - 0.07f * wet, 0.26f - 0.06f * wet); glVertex2f(-1, ROAD_TOP); glVertex2f(1, ROAD_TOP);
    setColor(0.12f - 0.03f * wet, 0.13f - 0.03f * wet, 0.15f - 0.03f * wet); glVertex2f(1, ROAD_BOTTOM); glVertex2f(-1, ROAD_BOTTOM);
    glEnd();
    // dashed white lane lines (scroll with the world)
    float o = fmodf(env.scroll, 0.30f);
    setColor(0.95f, 0.95f, 0.92f);
    glBegin(GL_QUADS);
    float ly[2] = { -0.535f, -0.87f };
    for (int j = 0; j < 2; j++)
        for (int i = -1; i < 9; i++) { float x = -1.0f + i * 0.30f - o; glVertex2f(x, ly[j]); glVertex2f(x + 0.15f, ly[j]); glVertex2f(x + 0.15f, ly[j] - 0.011f); glVertex2f(x, ly[j] - 0.011f); }
    glEnd();
    setColor(0.98f, 0.82f, 0.10f);                    // double yellow centre line
    drawRect(-1, -0.672f, 1, -0.680f); drawRect(-1, -0.692f, 1, -0.700f);
    setColor(0.92f, 0.92f, 0.92f);                    // edge lines
    drawRect(-1, ROAD_TOP - 0.012f, 1, ROAD_TOP - 0.020f); drawRect(-1, -0.985f, 1, -0.992f);
    if (wet > 0.01f) {                                // wet asphalt sheen + lamp reflections
        glBegin(GL_QUADS);
        glColor4f(0.7f, 0.8f, 1.0f, 0.00f);       glVertex2f(-1, ROAD_TOP); glVertex2f(1, ROAD_TOP);
        glColor4f(0.7f, 0.8f, 1.0f, 0.12f * wet); glVertex2f(1, -0.6f); glVertex2f(-1, -0.6f);
        glEnd();
        float I = lampIntensity();
        if (I > 0.01f) for (int i = 0; i < LAMP_N; i++) {
            float hx = lampX(i) + 0.07f;
            glBegin(GL_TRIANGLES);
            glColor4f(1.0f, 0.9f, 0.5f, 0.20f * I * wet); glVertex2f(hx, ROAD_TOP - 0.02f);
            glColor4f(1.0f, 0.9f, 0.5f, 0.0f); glVertex2f(hx - 0.02f, -0.95f); glVertex2f(hx + 0.02f, -0.95f);
            glEnd();
        }
    }
}

static void drawRipples() {
    glLineWidth(1.2f);
    for (int i = 0; i < RIPPLE_N; i++) if (ripples[i].life > 0) {
        glColor4f(0.85f, 0.92f, 1.0f, ripples[i].life * 0.55f);
        glBegin(GL_LINE_LOOP);
        for (int k = 0; k < 20; k++) { float a = k * 2 * PI_F / 20; glVertex2f(ripples[i].x + ripples[i].r * cosf(a), ripples[i].y + ripples[i].r * 0.32f * sinf(a)); }
        glEnd();
    }
    glLineWidth(1);
}

// =====================================================================
//  PUBLIC DRAW
// =====================================================================
void drawBackground() {
    drawSky(); drawStars(); drawSunMoon(); drawClouds(); drawPlane(); drawBirds(); drawStorm(); drawBolt();
    drawBuildingLayer(farB, farCount, farPeriod, 0.25f, true);
    drawBuildingLayer(nearB, nearCount, nearPeriod, 0.60f, false);
    drawGrass(); drawBushes(); drawTrees();
    drawSidewalk(); drawLamps(); drawPeds();
    drawRoad(); drawRipples();
}

void drawForeground() {
    if (env.rain > 0.01f) {
        int n = (int)(RAIN_N * env.rain);
        float slant = 0.22f + env.speed * 8.0f;
        glLineWidth(1.4f);
        glBegin(GL_LINES);
        for (int i = 0; i < n; i++) {
            float a = 0.25f + 0.35f * drops[i].z;
            glColor4f(0.75f, 0.85f, 1.0f, a);
            glVertex2f(drops[i].x, drops[i].y);
            glVertex2f(drops[i].x - slant * drops[i].len * drops[i].z, drops[i].y - drops[i].len * drops[i].z);
        }
        glEnd();
        glLineWidth(1);
    }
    if (lightning > 0.02f) { glColor4f(1, 1, 1, lightning * 0.45f); drawRect(-1, -1, 1, 1); }
}
