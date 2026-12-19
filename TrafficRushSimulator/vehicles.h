#ifndef VEHICLES_H
#define VEHICLES_H

enum VehicleType { V_CAR = 0, V_BIKE, V_TRUCK, V_BICYCLE };

struct Vehicle {
    bool  active;
    int   type;
    int   lane;       // 0..3
    int   dir;        // +1 = going right, -1 = going left (oncoming)
    float x;          // centre x on screen
    float speed;      // own real speed (always positive)
    float vel;        // screen velocity this frame
    float w, h;       // size (collision)
    float r, g, b;    // paint colour
    float anim;       // wheel / pedal animation angle
    bool  scored;
    bool  jumped;     // player jumped over it
};

void setupVehicle(Vehicle &v, int type, int lane);
void drawVehicle(const Vehicle &v, float y);
// the player's car: jumpY = height above road, tilt in degrees
void drawPlayerCar(float x, float y, float jumpY, float tilt, float wheelAnim, bool crashed);

#endif
