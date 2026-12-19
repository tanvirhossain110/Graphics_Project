#ifndef GAME_H
#define GAME_H

void gameInit();
void gameUpdate();
void gameDisplay();
void gameKeyboard(unsigned char key, int x, int y);
void gameSpecialDown(int key, int x, int y);
void gameSpecialUp(int key, int x, int y);
void gameMouse(int button, int state, int x, int y);
void gameMotion(int x, int y);

#endif
