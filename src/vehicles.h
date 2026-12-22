// What drives on the road and how it is drawn.
#ifndef JUNIPER_VEHICLES_H
#define JUNIPER_VEHICLES_H

#include "draw.h"

static const double WHEEL_RADIUS = 0.36;

// Which of a vehicle's signal lights are lit right now.
typedef struct {
    int braking;
    int indicator; // -1 the left one, +1 the right one, 0 neither
} Lamps;

// A kind of vehicle in traffic.
typedef struct {
    const char *key; // what the settings call it
    double half_length, half_width, height;
    double slowest, fastest; // m/s: range its drivers cruise in
    double share;            // of all traffic, as a part of the shares together
    void (*draw)(Frame *f, Pose pose, Vec color, double wheel_roll, Lamps lamps);
} Vehicle;

// The kinds there are; the first is the self-driving car's own.
enum { VEHICLES = 5 };
extern Vehicle VEHICLE[VEHICLES]; // not const: the settings may change the shares

// Factory paints of the self-driving car, in the order the `c` key steps
// through them.
typedef struct { const char *name; Vec color; } Paint;
extern const Paint PAINTS[];
extern const int PAINT_COUNT;

#endif
