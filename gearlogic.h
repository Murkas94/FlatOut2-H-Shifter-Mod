// Decides which shift request is passed to the game. No Windows or game dependencies.
#pragma once

const int LEVER_UNKNOWN = -100;   // wheel not readable
const int LEVER_CENTER  = -99;    // lever centered, neutral disabled

struct GearLogic {
    enum Owner { NONE, LEVER, PADDLES };
    Owner owner = NONE;
    int   lastLever = LEVER_UNKNOWN;
    int   held = LEVER_CENTER;     // gear last selected with the lever
    const void* lastCar = nullptr;

    // lever: -1 = R, 0 = neutral, 1..n. wish: request from the paddles. Returns the new request.
    int Step(const void* car, int lever, int wish, int target, int maxGear) {
        if (lever == LEVER_UNKNOWN) return wish;
        if (car != lastCar) {
            // New race: an engaged gear applies at once, a centered lever forces nothing.
            lastCar = car;
            lastLever = lever;
            bool inGear = lever != 0 && lever != LEVER_CENTER;
            owner = inGear ? LEVER : NONE;
            held = inGear ? lever : LEVER_CENTER;
        } else if (lever != lastLever) {
            lastLever = lever;
            if (lever != LEVER_CENTER) { owner = LEVER; held = lever; }
        } else if (wish != 0) {
            owner = PADDLES;       // paddles take over until the lever moves again
        }
        if (owner != LEVER) return wish;
        int gear = held > maxGear ? maxGear : held;     // gear too high: use the highest available
        return gear - target;
    }
};
