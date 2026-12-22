// What the places look like: the roadside, the sky and the road itself.
#ifndef JUNIPER_SCENERY_H
#define JUNIPER_SCENERY_H

#include "draw.h"
#include "world.h"

// The places to drive through; the first is the default.
extern Scene *const SCENES[];
extern const int SCENE_COUNT;
// Index into SCENES of the scene called `key`, or -1.
int find_scene(const char *key);

// A place's landmark stands on the horizon this far, in radians, to the
// right of where the car is heading; World.landmark_azimuth follows it.
static const double LANDMARK_SIDE = 0.35;

// One segment of road surface: both carriageways, the median and the
// ground beside them.
void road_segment(Frame *f, World *w, int i);

// What stands beside segment `i`.
void scenery(Frame *f, World *w, int i);

// What is seen in direction `dir` where nothing was drawn: dusk glow,
// mountains, stars and what the place's sky is known for.
Vec sky(const World *w, Vec dir);

// Repeatable number in [0, 1) for item `n`; `salt` gives another series.
double scatter(double n, double salt);

#endif
