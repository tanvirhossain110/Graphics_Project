#ifndef DATABASE_H
#define DATABASE_H

// ------------------------------------------------------------------
//  Player database (SQLite).  File: trafficrush.db  (next to the .exe)
//  table users : id | username (unique) | email (unique) | salt | pass_hash | highscore | created_at
//  Passwords are NEVER stored as plain text (salted SHA-256).
// ------------------------------------------------------------------
enum DbResult { DB_OK = 0, DB_ERROR, DB_USERNAME_TAKEN, DB_EMAIL_TAKEN, DB_BAD_LOGIN };

bool        dbOpen();                      // open / create the database + table
void        dbClose();
bool        dbIsOpen();
const char *dbPath();

DbResult dbRegisterUser(const char *username, const char *email, const char *password);
// login with username OR email.  On success fills id, real username and the saved high score.
DbResult dbLoginUser(const char *userOrEmail, const char *password, int *id, char *nameOut, int nameSize, int *highscore);
bool     dbUpdateHighscore(int userId, int score);   // only saves if the new score is higher

#endif
