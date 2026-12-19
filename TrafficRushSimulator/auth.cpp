#include "auth.h"
#include "common.h"
#include "database.h"

Session session = { false, false, 0, "", 0 };

enum { PAGE_LOGIN = 0, PAGE_REGISTER };
#define FIELD_MAX 28

struct Field { char text[FIELD_MAX + 1]; int len; bool secret; const char *label; };
struct Rect  { float x0, y0, x1, y1; };

static int   page = PAGE_LOGIN;
static Field loginF[2], regF[4];
static int   focus = 0;
static char  msg[110] = "";
static bool  msgGood = false;
static float mouseX = 0, mouseY = 0;

static const float FX0 = -0.32f, FX1 = 0.32f;          // input box left / right
static const float BOX_H = 0.085f;

// ---------------------------------------------------------------- layout
static float loginBoxY(int i) { return i == 0 ? 0.20f : 0.00f; }
static float regBoxY(int i)   { return 0.40f - 0.18f * i; }
static Rect  btnLogin()    { Rect r = { FX0, -0.25f, FX1, -0.15f }; return r; }
static Rect  btnGuest()    { Rect r = { FX0, -0.58f, FX1, -0.48f }; return r; }
static Rect  btnRegister() { Rect r = { FX0, -0.40f, FX1, -0.30f }; return r; }
static Rect  linkRegister(){ Rect r = { -0.30f, -0.375f, 0.30f, -0.30f }; return r; }
static Rect  linkBack()    { Rect r = { -0.30f, -0.545f, 0.30f, -0.465f }; return r; }

static bool inside(const Rect &r, float x, float y) { return x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1; }
static void toNdc(int px, int py, float *x, float *y) {
    *x = px * 2.0f / (float)glutGet(GLUT_WINDOW_WIDTH) - 1.0f;
    *y = 1.0f - py * 2.0f / (float)glutGet(GLUT_WINDOW_HEIGHT);
}

static int   fieldCount() { return page == PAGE_LOGIN ? 2 : 4; }
static Field *fields()    { return page == PAGE_LOGIN ? loginF : regF; }
static float boxY(int i)  { return page == PAGE_LOGIN ? loginBoxY(i) : regBoxY(i); }

static void setMsg(const char *m, bool good) { snprintf(msg, sizeof(msg), "%s", m); msgGood = good; }
static void clearField(Field &f) { f.text[0] = 0; f.len = 0; }

void authInit() {
    loginF[0].label = "Email or Username"; loginF[0].secret = false;
    loginF[1].label = "Password";          loginF[1].secret = true;
    regF[0].label = "Email";            regF[0].secret = false;
    regF[1].label = "Username";         regF[1].secret = false;
    regF[2].label = "Password";         regF[2].secret = true;
    regF[3].label = "Confirm Password"; regF[3].secret = true;
    for (int i = 0; i < 2; i++) clearField(loginF[i]);
    for (int i = 0; i < 4; i++) clearField(regF[i]);
    page = PAGE_LOGIN; focus = 0; msg[0] = 0;
    session.loggedIn = false; session.guest = false; session.userId = 0; session.username[0] = 0; session.highscore = 0;
}
void authLogout() { authInit(); }

// ---------------------------------------------------------------- validation
static bool validEmail(const char *e) {
    if (strchr(e, ' ')) return false;
    const char *at = strchr(e, '@');
    if (!at || at == e || strchr(at + 1, '@')) return false;
    const char *dot = strrchr(at + 1, '.');
    return dot && dot > at + 1 && dot[1] != 0;
}
static bool validUsername(const char *u) {
    int n = (int)strlen(u);
    if (n < 3 || n > 16) return false;
    for (int i = 0; i < n; i++) { char c = u[i]; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false; }
    return true;
}

// ---------------------------------------------------------------- actions
static AuthEvent doLogin() {
    Field &u = loginF[0], &p = loginF[1];
    if (u.len == 0 || p.len == 0) { setMsg("Please enter your email/username and password.", false); return AUTH_NONE; }
    if (!dbIsOpen()) { setMsg("Database not available. You can still play as guest.", false); return AUTH_NONE; }
    int id = 0, hs = 0; char name[40];
    DbResult r = dbLoginUser(u.text, p.text, &id, name, sizeof(name), &hs);
    if (r == DB_OK) {
        session.loggedIn = true; session.guest = false; session.userId = id; session.highscore = hs;
        snprintf(session.username, sizeof(session.username), "%s", name);
        clearField(p); msg[0] = 0;
        return AUTH_ENTER_GAME;
    }
    setMsg(r == DB_BAD_LOGIN ? "Wrong email/username or password." : "Database error. Please try again.", false);
    clearField(p);
    return AUTH_NONE;
}

static AuthEvent doGuest() {
    session.loggedIn = false; session.guest = true; session.userId = 0; session.highscore = 0;
    snprintf(session.username, sizeof(session.username), "Guest");
    msg[0] = 0;
    return AUTH_ENTER_GAME;       // nothing about a guest is ever sent to the database
}

static void goRegister() { page = PAGE_REGISTER; focus = 0; msg[0] = 0; }
static void goLogin()    { page = PAGE_LOGIN;    focus = 0; msg[0] = 0; }

static void doRegister() {
    const char *email = regF[0].text, *user = regF[1].text, *pass = regF[2].text, *conf = regF[3].text;
    if (!regF[0].len || !regF[1].len || !regF[2].len || !regF[3].len) { setMsg("Please fill in all the fields.", false); return; }
    if (!validEmail(email))    { setMsg("Please enter a valid email address (example: name@gmail.com).", false); return; }
    if (!validUsername(user))  { setMsg("Username: 3-16 letters, numbers or underscore only.", false); return; }
    if (strlen(pass) < 6)      { setMsg("Password must be at least 6 characters.", false); return; }
    if (strcmp(pass, conf))    { setMsg("Password and Confirm Password do not match.", false); return; }
    if (!dbIsOpen())           { setMsg("Database not available.", false); return; }
    DbResult r = dbRegisterUser(user, email, pass);
    if (r == DB_USERNAME_TAKEN) { setMsg("This username is already taken. Choose another one.", false); return; }
    if (r == DB_EMAIL_TAKEN)    { setMsg("This email is already registered.", false); return; }
    if (r != DB_OK)             { setMsg("Database error. Registration failed.", false); return; }
    char keep[FIELD_MAX + 1]; snprintf(keep, sizeof(keep), "%s", user);
    for (int i = 0; i < 4; i++) clearField(regF[i]);
    page = PAGE_LOGIN;                                    // back to the Login page
    clearField(loginF[0]); clearField(loginF[1]);
    snprintf(loginF[0].text, sizeof(loginF[0].text), "%s", keep); loginF[0].len = (int)strlen(keep);
    focus = 1;
    setMsg("Registration successful! Please login.", true);
}

// ---------------------------------------------------------------- input
void authSpecial(int key) {
    int n = fieldCount();
    if (key == GLUT_KEY_DOWN) focus = (focus + 1) % n;
    if (key == GLUT_KEY_UP)   focus = (focus + n - 1) % n;
}

AuthEvent authKey(unsigned char key) {
    int n = fieldCount();
    Field &f = fields()[focus];
    if (key == 27) { if (page == PAGE_REGISTER) { goLogin(); return AUTH_NONE; } return AUTH_QUIT; }
    if (key == 9)  { focus = (focus + 1) % n; return AUTH_NONE; }
    if (key == 13) {
        if (focus < n - 1) { focus++; return AUTH_NONE; }
        if (page == PAGE_LOGIN) return doLogin();
        doRegister(); return AUTH_NONE;
    }
    if (key == 8 || key == 127) { if (f.len > 0) f.text[--f.len] = 0; return AUTH_NONE; }
    if (key >= 32 && key < 127 && f.len < FIELD_MAX) {
        bool noSpace = !f.secret || page == PAGE_LOGIN;
        if (key == ' ' && noSpace) return AUTH_NONE;
        f.text[f.len++] = (char)key; f.text[f.len] = 0;
        msg[0] = 0;
    }
    return AUTH_NONE;
}

void authMouseMove(int px, int py) { toNdc(px, py, &mouseX, &mouseY); }

AuthEvent authMouseClick(int px, int py) {
    float x, y; toNdc(px, py, &x, &y);
    int n = fieldCount();
    for (int i = 0; i < n; i++) { float y0 = boxY(i); if (x >= FX0 && x <= FX1 && y >= y0 && y <= y0 + BOX_H) { focus = i; return AUTH_NONE; } }
    if (page == PAGE_LOGIN) {
        if (inside(btnLogin(), x, y)) return doLogin();
        if (inside(btnGuest(), x, y)) return doGuest();
        if (inside(linkRegister(), x, y)) { goRegister(); return AUTH_NONE; }
    } else {
        if (inside(btnRegister(), x, y)) { doRegister(); return AUTH_NONE; }
        if (inside(linkBack(), x, y)) { goLogin(); return AUTH_NONE; }
    }
    return AUTH_NONE;
}

// ---------------------------------------------------------------- drawing
static void txtC(float cx, float y, const char *s, float r, float g, float b, void *font = GLUT_BITMAP_HELVETICA_18) {
    glColor3f(0, 0, 0); drawTextCentered(cx + 0.003f, y - 0.005f, s, font);
    glColor3f(r, g, b); drawTextCentered(cx, y, s, font);
}

static void drawField(const Field &f, float y0, bool focused) {
    glColor3f(0.85f, 0.92f, 1.0f); drawText(FX0, y0 + BOX_H + 0.02f, f.label, GLUT_BITMAP_HELVETICA_12);
    glColor4f(0.04f, 0.08f, 0.18f, 0.95f); drawRect(FX0, y0, FX1, y0 + BOX_H);
    if (focused) glColor3f(0.30f, 0.85f, 1.0f); else glColor3f(0.35f, 0.45f, 0.60f);
    glLineWidth(focused ? 2.5f : 1.5f);
    glBegin(GL_LINE_LOOP); glVertex2f(FX0, y0); glVertex2f(FX1, y0); glVertex2f(FX1, y0 + BOX_H); glVertex2f(FX0, y0 + BOX_H); glEnd();
    glLineWidth(1);
    char shown[FIELD_MAX + 2];
    if (f.secret) { int i = 0; for (; i < f.len; i++) shown[i] = '*'; shown[i] = 0; } else strcpy(shown, f.text);
    glColor3f(1, 1, 1); drawText(FX0 + 0.02f, y0 + 0.028f, shown);
    if (focused && ((int)(env.time / 25)) % 2 == 0) {
        float cx = FX0 + 0.02f + textWidth(shown) + 0.004f;
        glColor3f(1, 0.9f, 0.3f); drawRect(cx, y0 + 0.016f, cx + 0.004f, y0 + 0.068f);
    }
}

static void drawButton(const Rect &r, const char *label, bool primary) {
    bool hov = inside(r, mouseX, mouseY);
    if (primary) glColor3f(hov ? 0.25f : 0.18f, hov ? 0.80f : 0.65f, hov ? 0.40f : 0.32f);
    else         glColor3f(hov ? 0.30f : 0.16f, hov ? 0.45f : 0.28f, hov ? 0.75f : 0.55f);
    drawRect(r.x0, r.y0, r.x1, r.y1);
    glColor3f(1, 1, 1); glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP); glVertex2f(r.x0, r.y0); glVertex2f(r.x1, r.y0); glVertex2f(r.x1, r.y1); glVertex2f(r.x0, r.y1); glEnd();
    glLineWidth(1);
    txtC((r.x0 + r.x1) * 0.5f, (r.y0 + r.y1) * 0.5f - 0.014f, label, 1, 1, 1);
}

static void drawLinkLine(float y, const char *plain, const char *link, const Rect &hit) {
    float wP = textWidth(plain), wL = textWidth(link);
    float x = -(wP + wL) * 0.5f;
    glColor3f(0.9f, 0.92f, 0.96f); drawText(x, y, plain);
    bool hov = inside(hit, mouseX, mouseY);
    if (hov) glColor3f(0.6f, 1.0f, 1.0f); else glColor3f(0.30f, 0.85f, 1.0f);
    drawText(x + wP, y, link);
    glLineWidth(1.5f);
    glBegin(GL_LINES); glVertex2f(x + wP, y - 0.008f); glVertex2f(x + wP + wL, y - 0.008f); glEnd();
    glLineWidth(1);
}

static void panelBox(float x0, float y0, float x1, float y1) {
    glColor4f(0, 0, 0, 0.50f); drawRect(-1, -1, 1, 1);
    glColor4f(0.02f, 0.04f, 0.10f, 0.82f); drawRect(x0, y0, x1, y1);
    glColor4f(0.30f, 0.70f, 0.95f, 0.9f); glLineWidth(2);
    glBegin(GL_LINE_LOOP); glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1); glEnd();
    glLineWidth(1);
}

void authDraw() {
    if (page == PAGE_LOGIN) {
        panelBox(-0.45f, -0.84f, 0.45f, 0.90f);
        glColor3f(0, 0, 0);            drawBigTextCentered(0.004f, 0.674f, "TRAFFIC RUSH", 0.12f);
        glColor3f(1.0f, 0.82f, 0.15f); drawBigTextCentered(0, 0.68f, "TRAFFIC RUSH", 0.12f);
        glColor3f(0.3f, 0.95f, 0.9f);  drawBigTextCentered(0, 0.55f, "SIMULATOR", 0.07f);
        txtC(0, 0.42f, "PLAYER LOGIN", 1.0f, 0.85f, 0.3f);
        for (int i = 0; i < 2; i++) drawField(loginF[i], loginBoxY(i), focus == i);
        if (msg[0]) txtC(0, -0.075f, msg, msgGood ? 0.4f : 1.0f, msgGood ? 1.0f : 0.45f, msgGood ? 0.5f : 0.4f, GLUT_BITMAP_HELVETICA_12);
        drawButton(btnLogin(), "LOGIN", true);
        drawLinkLine(-0.345f, "Don't have any account?  ", "Register", linkRegister());
        glColor3f(0.6f, 0.7f, 0.8f); drawTextCentered(0, -0.425f, "- or -", GLUT_BITMAP_HELVETICA_12);
        drawButton(btnGuest(), "PLAY AS GUEST", false);
        txtC(0, -0.655f, "Guest scores are not saved in the database", 0.7f, 0.8f, 0.9f, GLUT_BITMAP_HELVETICA_12);
        txtC(0, -0.77f, "Tab / Up / Down: next field    Enter: login    Esc: quit", 0.6f, 0.7f, 0.8f, GLUT_BITMAP_HELVETICA_12);
    } else {
        panelBox(-0.45f, -0.72f, 0.45f, 0.90f);
        glColor3f(0, 0, 0);            drawBigTextCentered(0.004f, 0.714f, "CREATE ACCOUNT", 0.10f);
        glColor3f(1.0f, 0.82f, 0.15f); drawBigTextCentered(0, 0.72f, "CREATE ACCOUNT", 0.10f);
        txtC(0, 0.61f, "Register to save your own high score", 0.8f, 0.9f, 1.0f, GLUT_BITMAP_HELVETICA_12);
        for (int i = 0; i < 4; i++) drawField(regF[i], regBoxY(i), focus == i);
        if (msg[0]) txtC(0, -0.235f, msg, msgGood ? 0.4f : 1.0f, msgGood ? 1.0f : 0.45f, msgGood ? 0.5f : 0.4f, GLUT_BITMAP_HELVETICA_12);
        drawButton(btnRegister(), "REGISTER", true);
        drawLinkLine(-0.50f, "Already have an account?  ", "Back to Login", linkBack());
        txtC(0, -0.63f, "Tab / Enter: next field    Esc: back to login", 0.6f, 0.7f, 0.8f, GLUT_BITMAP_HELVETICA_12);
    }
}
