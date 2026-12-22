// The picture of a moment of the drive: the world drawn into a frame, and
// the light of each of its samples.

#ifndef JUNIPER_PICTURE_H
#define JUNIPER_PICTURE_H

#include "draw.h"
#include "driving.h"
#include "text.h"
#include "weather.h"
#include "world.h"

// Draw the road, what stands beside it, every vehicle and the weather as
// the frame's camera sees them; with `autonomy`, also what the driving
// logic sees and plans.
void draw_world(Frame *f, World *w, const Ego *e, const TrafficCar *cars, Air air, int autonomy);

// A frame and the world it shows: what a sample of the picture is made from.
typedef struct { const Frame *frame; const World *world; } Picture;

// The light of sample (x, y) of a Picture: what was drawn there seen
// through the haze, or the sky.
Light sample_color(const void *picture, int x, int y);

#endif
