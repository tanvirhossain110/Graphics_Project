#ifndef AUTH_H
#define AUTH_H

// Login page + Registration page (drawn with OpenGL, typed with the keyboard, buttons work with the mouse)

struct Session {
    bool loggedIn;      // logged in with an account (data comes from the database)
    bool guest;         // "Play as Guest"  -> nothing is saved in the database
    int  userId;
    char username[40];
    int  highscore;     // this player's top score (from the database)
};
extern Session session;

enum AuthEvent { AUTH_NONE = 0, AUTH_ENTER_GAME, AUTH_QUIT };

void      authInit();                 // start with an empty Login page
void      authLogout();               // forget the player, show the Login page again
void      authDraw();
AuthEvent authKey(unsigned char key);
void      authSpecial(int key);
AuthEvent authMouseClick(int px, int py);
void      authMouseMove(int px, int py);

#endif
