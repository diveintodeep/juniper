// The weathers to drive in, and what rain and snow do to the picture.
#ifndef JUNIPER_WEATHER_H
#define JUNIPER_WEATHER_H

#include "draw.h"
#include "driving.h"
#include "world.h"

// The weathers there are; the first is the default.
// The kinds of weather, in the order of WEATHERS.
enum { CLEAR, RAIN, SNOW };
extern const Weather WEATHERS[];
extern const int WEATHER_COUNT;

// The air around the camera, which rain and snow fall through.
typedef struct {
    Vec wind;  // how fast it blows past the camera,
    Vec drift; // and how far it has
} Air;

// The weather there is under `scene` when weather `asked` (an index into
// WEATHERS) is asked for: that weather; where it never snows, rain for
// snow; and where it never rains, clear.
const Weather *weather_in(const Scene *scene, int asked);

// How bright lightning lights the sky of the world now: 0, most of the
// time, to 1.
double lightning(const World *w);

// The air `dt` seconds later, after the camera has `moved` this far through it.
Air blown(Air air, Vec moved, double dt);

// The rain or snow of the world's weather, falling through `air` around the camera.
void precipitation(Frame *f, const World *w, Air air);

// Call it after light_halos(), whose halos it throws back too.
// A road that is `wet` (0 to 1) throws back the lights that stand on it or
// beside it, and so does water, however dry the weather. Everything on the
// road must have been painted.
void reflect_lights(Frame *f, const World *w);

// Water thrown up from a `wet` road by the wheels of `m`, drawn at `pose`.
void spray(Frame *f, Pose pose, Mover m, double wet, double time);

#endif
