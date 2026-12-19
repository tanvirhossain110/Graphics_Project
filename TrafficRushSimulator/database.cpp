#include "database.h"
#include "sqlite3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

static sqlite3 *db = NULL;
static char dbFile[512] = "trafficrush.db";

// ---------------------------------------------------------------- SHA-256
typedef unsigned int u32;
static u32 rotr(u32 x, int n) { return (x >> n) | (x << (32 - n)); }
static const u32 K256[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };

static void sha256(const unsigned char *data, size_t len, unsigned char out[32]) {
    u32 h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    size_t total = ((len + 8) / 64 + 1) * 64;
    std::vector<unsigned char> m(total, 0);
    memcpy(&m[0], data, len);
    m[len] = 0x80;
    unsigned long long bits = (unsigned long long)len * 8ULL;
    for (int i = 0; i < 8; i++) m[total - 1 - i] = (unsigned char)(bits >> (8 * i));
    for (size_t off = 0; off < total; off += 64) {
        u32 w[64];
        for (int i = 0; i < 16; i++) w[i] = (u32)m[off + i*4] << 24 | (u32)m[off + i*4 + 1] << 16 | (u32)m[off + i*4 + 2] << 8 | (u32)m[off + i*4 + 3];
        for (int i = 16; i < 64; i++) {
            u32 s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
            u32 s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        u32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) {
            u32 S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25), ch = (e & f) ^ (~e & g);
            u32 t1 = hh + S1 + ch + K256[i] + w[i];
            u32 S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22), mj = (a & b) ^ (a & c) ^ (b & c);
            u32 t2 = S0 + mj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    for (int i = 0; i < 8; i++) { out[i*4] = h[i] >> 24; out[i*4+1] = h[i] >> 16; out[i*4+2] = h[i] >> 8; out[i*4+3] = h[i]; }
}

static std::string hexOf(const unsigned char *d, int n) {
    static const char *hx = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < n; i++) { s += hx[d[i] >> 4]; s += hx[d[i] & 15]; }
    return s;
}

// salted + repeated hash:  the real password is never saved
static std::string hashPassword(const std::string &salt, const std::string &pass) {
    std::string cur = salt + ":" + pass;
    unsigned char out[32];
    for (int i = 0; i < 1000; i++) { sha256((const unsigned char *)cur.c_str(), cur.size(), out); cur = hexOf(out, 32) + salt; }
    sha256((const unsigned char *)cur.c_str(), cur.size(), out);
    return hexOf(out, 32);
}

static std::string makeSalt() {
    static const char *hx = "0123456789abcdef";
    srand((unsigned)time(NULL) ^ (unsigned)clock() ^ (unsigned)rand());
    std::string s;
    for (int i = 0; i < 16; i++) s += hx[rand() % 16];
    return s;
}

// ---------------------------------------------------------------- database
bool dbIsOpen() { return db != NULL; }
const char *dbPath() { return dbFile; }

bool dbOpen() {
    if (db) return true;
#ifdef _WIN32
    char exe[MAX_PATH];
    if (GetModuleFileNameA(NULL, exe, MAX_PATH)) {          // keep the database next to the .exe
        char *slash = strrchr(exe, '\\');
        if (slash) { *(slash + 1) = 0; snprintf(dbFile, sizeof(dbFile), "%strafficrush.db", exe); }
    }
#endif
    if (sqlite3_open(dbFile, &db) != SQLITE_OK) { printf("[db] cannot open %s\n", dbFile); sqlite3_close(db); db = NULL; return false; }
    const char *sql =
        "CREATE TABLE IF NOT EXISTS users ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " username TEXT NOT NULL UNIQUE COLLATE NOCASE,"
        " email TEXT NOT NULL UNIQUE COLLATE NOCASE,"
        " salt TEXT NOT NULL,"
        " pass_hash TEXT NOT NULL,"
        " highscore INTEGER NOT NULL DEFAULT 0,"
        " created_at TEXT DEFAULT CURRENT_TIMESTAMP);";
    char *err = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &err) != SQLITE_OK) { printf("[db] %s\n", err ? err : "error"); sqlite3_free(err); sqlite3_close(db); db = NULL; return false; }
    printf("[db] database ready: %s\n", dbFile);
    return true;
}

void dbClose() { if (db) { sqlite3_close(db); db = NULL; } }

static bool exists(const char *column, const char *value) {
    std::string q = std::string("SELECT 1 FROM users WHERE ") + column + " = ?1 LIMIT 1;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, q.c_str(), -1, &st, NULL) != SQLITE_OK) return false;
    sqlite3_bind_text(st, 1, value, -1, SQLITE_TRANSIENT);
    bool found = (sqlite3_step(st) == SQLITE_ROW);
    sqlite3_finalize(st);
    return found;
}

DbResult dbRegisterUser(const char *username, const char *email, const char *password) {
    if (!db) return DB_ERROR;
    if (exists("username", username)) return DB_USERNAME_TAKEN;     // one username = one player
    if (exists("email", email)) return DB_EMAIL_TAKEN;
    std::string salt = makeSalt(), hash = hashPassword(salt, password);
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "INSERT INTO users (username, email, salt, pass_hash) VALUES (?1, ?2, ?3, ?4);", -1, &st, NULL) != SQLITE_OK) return DB_ERROR;
    sqlite3_bind_text(st, 1, username, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, email, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, salt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, hash.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc == SQLITE_DONE) return DB_OK;
    if (rc == SQLITE_CONSTRAINT) return exists("username", username) ? DB_USERNAME_TAKEN : DB_EMAIL_TAKEN;
    return DB_ERROR;
}

DbResult dbLoginUser(const char *userOrEmail, const char *password, int *id, char *nameOut, int nameSize, int *highscore) {
    if (!db) return DB_ERROR;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "SELECT id, username, salt, pass_hash, highscore FROM users WHERE username = ?1 OR email = ?1 LIMIT 1;", -1, &st, NULL) != SQLITE_OK) return DB_ERROR;
    sqlite3_bind_text(st, 1, userOrEmail, -1, SQLITE_TRANSIENT);
    DbResult res = DB_BAD_LOGIN;
    if (sqlite3_step(st) == SQLITE_ROW) {
        std::string salt = (const char *)sqlite3_column_text(st, 2);
        std::string stored = (const char *)sqlite3_column_text(st, 3);
        if (hashPassword(salt, password) == stored) {
            *id = sqlite3_column_int(st, 0);
            snprintf(nameOut, nameSize, "%s", (const char *)sqlite3_column_text(st, 1));
            *highscore = sqlite3_column_int(st, 4);
            res = DB_OK;
        }
    }
    sqlite3_finalize(st);
    return res;
}

bool dbUpdateHighscore(int userId, int score) {
    if (!db) return false;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "UPDATE users SET highscore = ?1 WHERE id = ?2 AND highscore < ?1;", -1, &st, NULL) != SQLITE_OK) return false;
    sqlite3_bind_int(st, 1, score);
    sqlite3_bind_int(st, 2, userId);
    bool ok = (sqlite3_step(st) == SQLITE_DONE);
    sqlite3_finalize(st);
    return ok;
}
