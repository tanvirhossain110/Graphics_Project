#include "game.h"
#include "common.h"
#include "scene.h"
#include "vehicles.h"
#include "sound.h"
#include "auth.h"
#include "database.h"

#define MAX_VEH  28
#define MAX_PART 140
#define MAX_POP  6

enum GameState { STATE_AUTH, STATE_HOME, STATE_PLAYING, STATE_PAUSED, STATE_OVER };

struct Particle { float x, y, vx, vy, life, maxLife, size; int kind; };   // kind 0 = spark, 1 = smoke
struct Popup    { float x, y, life; char text[24]; };
struct Player   { int lane; float x, y, jumpY, jumpV, wheel; bool air, crashed; };

static const float PLAYER_W = 0.26f;
static const float PLAYER_X = -0.50f;

static GameState state = STATE_AUTH;
static Vehicle   veh[MAX_VEH];
static Particle  parts[MAX_PART];
static Popup     pops[MAX_POP];
static Player    pl;

static float score = 0;
static int   guestBest = 0;          // guest best score: lives only in memory, never saved
static bool  newRecord = false;
static int   level = 1;
static float spawnTimer = 0, adj = 0, shake = 0;
static bool  keyLeft = false, keyRight = false;

// ---------------------------------------------------------------- state / score helpers
static void setState(GameState st) {
    state = st;
    glutIgnoreKeyRepeat(st == STATE_AUTH ? 0 : 1);      // allow key repeat (hold Backspace) while typing
}
static int topScore() { return session.loggedIn ? session.highscore : guestBest; }

// ---------------------------------------------------------------- helpers
static void addPopup(float x, float y, const char *t) {
    for (int i = 0; i < MAX_POP; i++) if (pops[i].life <= 0) { pops[i].x = x; pops[i].y = y; pops[i].life = 1.0f; strncpy(pops[i].text, t, 23); pops[i].text[23] = 0; return; }
}
static void addParticle(float x, float y, float vx, float vy, float life, float size, int kind) {
    for (int i = 0; i < MAX_PART; i++) if (parts[i].life <= 0) { parts[i] = { x, y, vx, vy, life, life, size, kind }; return; }
}

static float baseSpeed() { return 0.012f + clampf((float)(level - 1), 0, 8) * 0.0016f; }

static void startGame() {
    for (int i = 0; i < MAX_VEH; i++) veh[i].active = false;
    for (int i = 0; i < MAX_PART; i++) parts[i].life = 0;
    for (int i = 0; i < MAX_POP; i++) pops[i].life = 0;
    pl.lane = 1; pl.x = PLAYER_X; pl.y = LANE_Y[1]; pl.jumpY = 0; pl.jumpV = 0; pl.wheel = 0; pl.air = false; pl.crashed = false;
    score = 0; level = 1; adj = 0; shake = 0; spawnTimer = 40;
    env.speed = 0.012f;
    newRecord = false;
    setState(STATE_PLAYING);
}

static void goHome() {
    for (int i = 0; i < MAX_VEH; i++) veh[i].active = false;
    setState(STATE_HOME);
}

static void crash() {
    setState(STATE_OVER);
    pl.crashed = true;
    shake = 0.03f;
    soundPlayCrash();
    float cx = pl.x + 0.08f, cy = pl.y + pl.jumpY + 0.06f;
    for (int i = 0; i < 40; i++) { float a = rangef(0, 6.28f), s = rangef(0.004f, 0.02f); addParticle(cx, cy, cosf(a) * s, sinf(a) * s + 0.006f, rangef(20, 45), rangef(2, 4), 0); }
    for (int i = 0; i < 14; i++) addParticle(cx + rangef(-0.05f, 0.05f), cy, rangef(-0.002f, 0.002f), rangef(0.002f, 0.006f), rangef(60, 110), rangef(0.02f, 0.05f), 1);
    int sc = (int)score;
    if (session.loggedIn) {                         // account: save the new top score in the database
        if (sc > session.highscore) { session.highscore = sc; dbUpdateHighscore(session.userId, sc); newRecord = true; }
    } else if (sc > guestBest) { guestBest = sc; newRecord = true; }   // guest: memory only
}

// ---------------------------------------------------------------- traffic
static void trySpawn() {
    int lane = rand() % 4;
    for (int i = 0; i < MAX_VEH; i++) if (veh[i].active && veh[i].lane == lane && veh[i].x > 0.65f) return;   // lane busy
    int r = rand() % 100;
    int type = (r < 50) ? V_CAR : (r < 70 ? V_BIKE : (r < 85 ? V_TRUCK : V_BICYCLE));
    for (int i = 0; i < MAX_VEH; i++) if (!veh[i].active) { setupVehicle(veh[i], type, lane); return; }
}

static void updateVehicles() {
    float P = env.speed;
    for (int i = 0; i < MAX_VEH; i++) {
        Vehicle &v = veh[i];
        if (!v.active) continue;
        v.vel = (v.dir == 1) ? (v.speed - P) : -(v.speed + P);
        v.anim -= v.speed * 45.0f;
    }
    // vehicles never drive through each other: the one behind matches the one ahead
    for (int i = 0; i < MAX_VEH; i++) for (int j = 0; j < MAX_VEH; j++) {
        if (i == j || !veh[i].active || !veh[j].active || veh[i].lane != veh[j].lane) continue;
        Vehicle &a = veh[i], &b = veh[j];
        if (b.x <= a.x) continue;                       // a = left one, b = right one
        float gapMin = (a.w + b.w) * 0.5f + 0.05f;
        if (b.x - a.x < gapMin) {
            if (a.dir == 1 && a.vel > b.vel) { a.vel = b.vel; a.x = b.x - gapMin; }
            if (a.dir == -1 && b.vel < a.vel) { b.vel = a.vel; b.x = a.x + gapMin; }
        }
    }
    for (int i = 0; i < MAX_VEH; i++) {
        Vehicle &v = veh[i];
        if (!v.active) continue;
        v.x += v.vel;
        if (v.x < -1.7f || v.x > 1.8f) v.active = false;
    }
}

// ---------------------------------------------------------------- update
void gameUpdate() {
    if (state == STATE_PAUSED) return;
    env.time += 1.0f;
    updateScene();
    soundUpdate();

    float target;
    if (state == STATE_PLAYING) {
        if (keyRight) adj += 0.00010f;
        if (keyLeft)  adj -= 0.00014f;
        if (!keyLeft && !keyRight) adj *= 0.985f;
        adj = clampf(adj, -0.007f, 0.008f);
        target = clampf(baseSpeed() + adj, 0.005f, 0.034f);
    } else if (state == STATE_OVER) target = 0.0f;
    else target = 0.012f;
    env.speed += (target - env.speed) * (state == STATE_OVER ? 0.04f : 0.06f);
    env.scroll += env.speed;

    updateVehicles();
    if (state != STATE_OVER) {
        spawnTimer -= 1.0f;
        if (spawnTimer <= 0) { trySpawn(); spawnTimer = rangef(22, 45) * (1.0f - 0.04f * (level - 1)); }
    }

    if (state == STATE_PLAYING) {
        pl.y += (LANE_Y[pl.lane] - pl.y) * 0.22f;
        if (pl.air) {
            pl.jumpY += pl.jumpV; pl.jumpV -= 0.0018f;
            if (pl.jumpY <= 0) { pl.jumpY = 0; pl.jumpV = 0; pl.air = false; }
        }
        pl.wheel -= env.speed * 50.0f;
        score += env.speed * 14.0f;

        for (int i = 0; i < MAX_VEH; i++) {
            Vehicle &v = veh[i];
            if (!v.active) continue;
            float dx = fabsf(v.x - pl.x), dy = fabsf(LANE_Y[v.lane] - pl.y);
            if (dy < 0.075f && dx < (v.w + PLAYER_W) * 0.5f - 0.035f) {
                if (pl.jumpY > v.h - 0.025f) v.jumped = true;      // flying over it
                else { crash(); break; }
            }
            if (!v.scored && v.x < pl.x - (v.w + PLAYER_W) * 0.5f - 0.02f) {
                v.scored = true;
                if (v.jumped) { score += 30; addPopup(pl.x + 0.05f, pl.y + 0.28f, "+30 JUMP!"); }
                else score += 5;
            }
        }
        int nl = 1 + (int)(score / 400.0f);
        if (nl > level) { level = nl; addPopup(-0.10f, 0.40f, "LEVEL UP!"); }
    }

    for (int i = 0; i < MAX_PART; i++) if (parts[i].life > 0) {
        Particle &p = parts[i];
        p.x += p.vx; p.y += p.vy; p.life -= 1;
        if (p.kind == 0) p.vy -= 0.0008f; else { p.size += 0.0004f; p.vx *= 0.99f; }
    }
    for (int i = 0; i < MAX_POP; i++) if (pops[i].life > 0) { pops[i].life -= 0.015f; pops[i].y += 0.002f; }
    if (shake > 0.0005f) shake *= 0.9f; else shake = 0;
}

// ---------------------------------------------------------------- drawing
static void panel(float x0, float y0, float x1, float y1, float a) {
    glColor4f(0.02f, 0.04f, 0.10f, a); drawRect(x0, y0, x1, y1);
    glColor4f(0.30f, 0.70f, 0.95f, 0.9f); glLineWidth(2);
    glBegin(GL_LINE_LOOP); glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1); glEnd();
    glLineWidth(1);
}
static void textC(float cx, float y, const char *s, float r, float g, float b, void *font = GLUT_BITMAP_HELVETICA_18) {
    glColor3f(0, 0, 0);  drawTextCentered(cx + 0.003f, y - 0.005f, s, font);
    glColor3f(r, g, b);  drawTextCentered(cx, y, s, font);
}
static void textL(float x, float y, const char *s, float r, float g, float b, void *font = GLUT_BITMAP_HELVETICA_18) {
    glColor3f(0, 0, 0);  drawText(x + 0.003f, y - 0.005f, s, font);
    glColor3f(r, g, b);  drawText(x, y, s, font);
}

static void drawHUD() {
    char buf[64], nm[20];
    snprintf(nm, sizeof(nm), "%s", session.username[0] ? session.username : "Guest");
    panel(-0.98f, 0.735f, -0.54f, 0.97f, 0.55f);
    sprintf(buf, "PLAYER  %s", nm);                         textL(-0.96f, 0.915f, buf, 1.0f, 0.92f, 0.3f);
    sprintf(buf, "LEVEL  %d", level);                       textL(-0.96f, 0.84f, buf, 0.6f, 0.95f, 1.0f);
    sprintf(buf, "SPEED  %d km/h", (int)(env.speed * 5200)); textL(-0.96f, 0.765f, buf, 0.6f, 1.0f, 0.6f);
    // top right: the player's TOP SCORE (from the database) and, below it, the CURRENT score
    panel(0.58f, 0.80f, 0.98f, 0.97f, 0.55f);
    sprintf(buf, "TOP SCORE  %d", topScore());               textL(0.60f, 0.91f, buf, 1.0f, 0.6f, 0.4f);
    sprintf(buf, "SCORE  %d", (int)score);                   textL(0.60f, 0.835f, buf, 1.0f, 0.95f, 0.3f);
    sprintf(buf, "%s MODE   |   RAIN %s   |   SOUND %s", env.targetDay > 0.5f ? "DAY" : "NIGHT", env.rainOn ? "ON" : "OFF", soundMuted() ? "OFF" : "ON");
    textC(0, 0.93f, buf, 1, 1, 1, GLUT_BITMAP_HELVETICA_12);
    textC(0, 0.89f, "Space: Jump   Up/Down: Change lane   Left/Right: Brake/Accelerate   P: Pause", 0.9f, 0.9f, 0.9f, GLUT_BITMAP_HELVETICA_12);
}

static void drawHome() {
    glColor4f(0, 0, 0, 0.45f); drawRect(-1, -1, 1, 1);
    panel(-0.58f, -0.95f, 0.58f, 0.93f, 0.72f);
    float bob = 0.01f * sinf(env.time * 0.05f);
    glColor3f(0, 0, 0);          drawBigTextCentered(0.004f, 0.62f + bob - 0.006f, "TRAFFIC RUSH", 0.16f);
    glColor3f(1.0f, 0.82f, 0.15f); drawBigTextCentered(0, 0.62f + bob, "TRAFFIC RUSH", 0.16f);
    glColor3f(0.3f, 0.95f, 0.9f);  drawBigTextCentered(0, 0.45f, "SIMULATOR", 0.10f);
    textC(0, 0.33f, "2D City Traffic Racing Game  -  C++ / OpenGL / GLUT", 0.85f, 0.9f, 1.0f, GLUT_BITMAP_HELVETICA_12);
    char who[96];
    if (session.loggedIn) { sprintf(who, "Welcome, %s!    Your top score: %d", session.username, session.highscore); textC(0, 0.255f, who, 0.6f, 1.0f, 0.7f); }
    else textC(0, 0.255f, "Playing as Guest  -  your score will not be saved", 1.0f, 0.8f, 0.5f);
    if (((int)(env.time / 30)) % 2 == 0) textC(0, 0.135f, "Press  S  to START", 0.3f, 1.0f, 0.45f, GLUT_BITMAP_TIMES_ROMAN_24);
    textC(0, 0.01f, "- CONTROLS -", 1.0f, 0.85f, 0.3f);
    static const char *K[10] = { "S", "Space", "Up / Down", "Left / Right", "R", "D", "N", "P", "M", "Esc" };
    static const char *D[10] = { "Start game / Restart after crash", "Jump over vehicles", "Change lane", "Brake / Accelerate",
        "Rain ON / OFF (sun hides behind storm clouds)", "Day mode (sun)", "Night mode (moon + lamp posts ON)", "Pause / Resume", "Mute / Unmute sound", "Home screen (in game)  /  Logout (on home)" };
    for (int i = 0; i < 10; i++) {
        float y = -0.08f - i * 0.073f;
        textL(-0.52f, y, K[i], 1.0f, 0.85f, 0.3f, GLUT_BITMAP_HELVETICA_12);
        textL(-0.22f, y, D[i], 0.92f, 0.94f, 0.97f, GLUT_BITMAP_HELVETICA_12);
    }
    textC(0, -0.91f, "Avoid the traffic, jump over obstacles, get the highest score!", 0.7f, 0.8f, 0.9f, GLUT_BITMAP_HELVETICA_12);
}

static void drawOver() {
    glColor4f(0, 0, 0, 0.35f); drawRect(-1, -1, 1, 1);
    panel(-0.45f, -0.40f, 0.45f, 0.42f, 0.78f);
    glColor3f(1.0f, 0.2f, 0.15f); drawBigTextCentered(0, 0.23f, "CRASH!", 0.14f);
    char buf[64];
    sprintf(buf, "Score: %d", (int)score);        textC(0, 0.09f, buf, 1.0f, 0.92f, 0.3f);
    sprintf(buf, "Top score:  %d%s", topScore(), newRecord ? "   NEW RECORD!" : ""); textC(0, 0.01f, buf, 0.6f, 1.0f, 0.7f);
    if (((int)(env.time / 30)) % 2 == 0) textC(0, -0.12f, "Press  S  to play again", 0.3f, 1.0f, 0.45f);
    textC(0, -0.23f, "Esc : home screen", 0.85f, 0.9f, 1.0f, GLUT_BITMAP_HELVETICA_12);
    if (!session.loggedIn) textC(0, -0.32f, "Guest score is not saved", 1.0f, 0.8f, 0.5f, GLUT_BITMAP_HELVETICA_12);
    else textC(0, -0.32f, "Top score saved to your account", 0.6f, 1.0f, 0.7f, GLUT_BITMAP_HELVETICA_12);
}

void gameDisplay() {
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();
    if (shake > 0) glTranslatef(rangef(-shake, shake), rangef(-shake, shake), 0);

    drawBackground();

    int pl_lane = (pl.y > (LANE_Y[0] + LANE_Y[1]) * 0.5f) ? 0 : ((pl.y > (LANE_Y[1] + LANE_Y[2]) * 0.5f) ? 1 : ((pl.y > (LANE_Y[2] + LANE_Y[3]) * 0.5f) ? 2 : 3));
    for (int lane = 0; lane < 4; lane++) {          // back (top) lane first
        for (int i = 0; i < MAX_VEH; i++) if (veh[i].active && veh[i].lane == lane) drawVehicle(veh[i], LANE_Y[lane]);
        if ((state == STATE_PLAYING || state == STATE_PAUSED || state == STATE_OVER) && lane == pl_lane) {
            float tilt = pl.crashed ? -8.0f : pl.jumpV * 350.0f;
            drawPlayerCar(pl.x, pl.y, pl.jumpY, tilt, pl.wheel, pl.crashed);
        }
    }

    for (int i = 0; i < MAX_PART; i++) if (parts[i].life > 0) {
        Particle &p = parts[i]; float a = p.life / p.maxLife;
        if (p.kind == 0) { glPointSize(p.size); glColor4f(1.0f, 0.5f + 0.4f * a, 0.1f, a); glBegin(GL_POINTS); glVertex2f(p.x, p.y); glEnd(); }
        else { glColor4f(0.25f, 0.25f, 0.28f, a * 0.5f); drawCircle(p.x, p.y, p.size, 14); }
    }
    glPointSize(1);

    drawForeground();

    glLoadIdentity();
    for (int i = 0; i < MAX_POP; i++) if (pops[i].life > 0) {
        glColor4f(1.0f, 0.95f, 0.2f, pops[i].life); drawText(pops[i].x, pops[i].y, pops[i].text, GLUT_BITMAP_TIMES_ROMAN_24);
    }
    if (state == STATE_AUTH) authDraw();
    else if (state == STATE_HOME) drawHome();
    else {
        drawHUD();
        if (state == STATE_OVER) drawOver();
        if (state == STATE_PAUSED) { glColor4f(0, 0, 0, 0.4f); drawRect(-1, -1, 1, 1); panel(-0.35f, -0.12f, 0.35f, 0.14f, 0.8f); textC(0, 0.03f, "PAUSED", 1, 0.9f, 0.3f, GLUT_BITMAP_TIMES_ROMAN_24); textC(0, -0.06f, "Press P to resume", 0.9f, 0.9f, 0.9f, GLUT_BITMAP_HELVETICA_12); }
    }
    glutSwapBuffers();
}

// ---------------------------------------------------------------- input
static void handleAuthEvent(AuthEvent e) {
    if (e == AUTH_QUIT) exit(0);
    if (e == AUTH_ENTER_GAME) {
        if (!session.loggedIn) guestBest = 0;       // a new guest starts from zero
        setState(STATE_HOME);
    }
}

void gameKeyboard(unsigned char key, int, int) {
    if (state == STATE_AUTH) { handleAuthEvent(authKey(key)); return; }     // typing on login / register page
    switch (key) {
    case 's': case 'S': if (state == STATE_HOME || state == STATE_OVER) startGame(); break;
    case ' ': if (state == STATE_PLAYING && !pl.air) { pl.air = true; pl.jumpV = 0.032f; } break;
    case 'r': case 'R':
        env.rainOn = !env.rainOn;
        if (env.rainOn) soundStartRain(); else soundStopRain();
        break;
    case 'd': case 'D': env.targetDay = 1.0f; break;
    case 'n': case 'N': env.targetDay = 0.0f; break;
    case 'p': case 'P': if (state == STATE_PLAYING) setState(STATE_PAUSED); else if (state == STATE_PAUSED) setState(STATE_PLAYING); break;
    case 'm': case 'M': soundToggleMute(); break;
    case 27:
        if (state == STATE_HOME) { authLogout(); setState(STATE_AUTH); }    // logout -> login page
        else goHome();
        break;
    }
}

void gameSpecialDown(int key, int, int) {
    if (state == STATE_AUTH) { authSpecial(key); return; }
    if (state != STATE_PLAYING) return;
    if (key == GLUT_KEY_UP   && pl.lane > 0) pl.lane--;
    if (key == GLUT_KEY_DOWN && pl.lane < 3) pl.lane++;
    if (key == GLUT_KEY_LEFT)  keyLeft = true;
    if (key == GLUT_KEY_RIGHT) keyRight = true;
}
void gameSpecialUp(int key, int, int) {
    if (key == GLUT_KEY_LEFT)  keyLeft = false;
    if (key == GLUT_KEY_RIGHT) keyRight = false;
}

void gameMouse(int button, int st, int x, int y) {
    if (state == STATE_AUTH && button == GLUT_LEFT_BUTTON && st == GLUT_DOWN) handleAuthEvent(authMouseClick(x, y));
}
void gameMotion(int x, int y) { if (state == STATE_AUTH) authMouseMove(x, y); }

// ---------------------------------------------------------------- init
void gameInit() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(-1, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

    for (int i = 0; i < MAX_VEH; i++) veh[i].active = false;
    for (int i = 0; i < MAX_PART; i++) parts[i].life = 0;
    for (int i = 0; i < MAX_POP; i++) pops[i].life = 0;
    pl.lane = 1; pl.x = PLAYER_X; pl.y = LANE_Y[1]; pl.jumpY = 0; pl.jumpV = 0; pl.wheel = 0; pl.air = false; pl.crashed = false;

    initScene();
    dbOpen();                      // open (or create) trafficrush.db
    authInit();
    setState(STATE_AUTH);          // the game starts with the Login page
    soundInit();
    soundPlayBackground();
}
