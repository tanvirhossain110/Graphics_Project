#ifndef SCENE_H
#define SCENE_H

void initScene();
void updateScene();       // weather, clouds, birds, pedestrians, rain...
void drawBackground();    // sky -> buildings -> trees -> sidewalk -> road
void drawForeground();    // rain drops, lightning flash (drawn over vehicles)

#endif
