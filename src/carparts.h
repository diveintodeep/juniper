// What every vehicle is fitted with: wheels and lamps, and the colors of
// what is not painted.
#ifndef JUNIPER_CARPARTS_H
#define JUNIPER_CARPARTS_H

#include "draw.h"
#include "vehicles.h"

static const Vec GLASS = {0.10, 0.125, 0.17}, TRIM = {0.03, 0.03, 0.03};
static const Vec TAIL_LIGHT = {0.9, 0.02, 0.02}, HEAD_LIGHT = {1.0, 0.97, 0.9};
static const Vec AMBER = {1.0, 0.5, 0.03}, PLATE = {0.7, 0.72, 0.75};
static const double INDICATOR_GLOW = 8;

// The air lit up around a lamp behind, for one that is not a box: red, and
// stronger with the lamp's `glow`, so that braking shows.
void tail_halo(Frame *f, Pose pose, Vec lamp, double glow);

// The air lit up in front of a headlight that is not a box: a faint round haze at the lamp,
// fainter seen from the side, and the start of its beam.
void head_halo(Frame *f, Pose pose, Vec lamp);

// How brightly the lamps behind are lit: more while braking.
double tail_glow(Lamps lamps);

// A lamp behind and one in front, each a box from `low` to `high` as box()
// takes them, with the halo that belongs to it.
void tail_lamp(Frame *f, Pose pose, Vec low, Vec high, Lamps lamps);
void head_lamp(Frame *f, Pose pose, Vec low, Vec high);

// One indicator lamp: a box of half-size `half` around `center`.
void indicator(Frame *f, Pose pose, Vec center, Vec half);

// A wheel like the self-driving car's, `track` meters from the middle of
// the vehicle and `z` along it. `roll` is how far it has turned.
void wheel_at(Frame *f, Pose pose, int side, double track, double z, double roll);

#endif
