#include "common.h"
#include "game.h"
#include "sound.h"
#include "database.h"

static void timerCB(int) {
    gameUpdate();
    glutPostRedisplay();
    glutTimerFunc(16, timerCB, 0);      // ~60 FPS
}
static void reshapeCB(int w, int h) { glViewport(0, 0, w, h); }

int main(int argc, char **argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(1200, 675);
    glutInitWindowPosition(40, 20);
    glutCreateWindow("Traffic Rush Simulator");

    gameInit();

    glutDisplayFunc(gameDisplay);
    glutReshapeFunc(reshapeCB);
    glutKeyboardFunc(gameKeyboard);
    glutSpecialFunc(gameSpecialDown);
    glutSpecialUpFunc(gameSpecialUp);
    glutMouseFunc(gameMouse);
    glutPassiveMotionFunc(gameMotion);
    glutMotionFunc(gameMotion);
    glutIgnoreKeyRepeat(1);
    glutTimerFunc(16, timerCB, 0);

    atexit(soundShutdown);
    atexit(dbClose);
    glutMainLoop();
    return 0;
}
