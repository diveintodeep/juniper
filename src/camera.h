// The camera that films the drive: where the user puts it with the mouse,
// and the tour on which it moves by itself.
#ifndef JUNIPER_CAMERA_H
#define JUNIPER_CAMERA_H

#include "deck.h"
#include "draw.h"
#include "driving.h"
#include "world.h"

// Where the camera is, relative to the car: what dragging the mouse and
// turning its wheel change.
typedef struct {
    double azimuth, elevation, distance;
    double height;    // of the point above the road that the camera looks at
    int stay_on_road; // keep the camera over the road, clear of what stands beside it
                      // and of traffic, by rising where they leave it too little room
    double zoom;      // how many times larger than the usual lens shows things
} View;
extern const View DEFAULT_VIEW;

// What the camera films: the car on its road among the traffic.
typedef struct {
    World *world;
    const Ego *ego;
    const TrafficCar *cars;
    double follow_heading; // the way a camera behind the car faces; trails the car's heading
} Subject;

// Point the camera of `f` at the car as `view` says. `f` must still hold the
// camera of the frame before, and have its size.
void aim_camera(Frame *f, const Subject *s, View view);

// Where the camera tour has got to. The tour is a film of the drive: shots
// that follow one another, in a random order, with a cut.
typedef struct {
    int shot;     // which of the tour's shots
    double time;  // seconds into it
    int mirror;   // +1 or -1: which way round the car this shot goes
    double stand; // m along the road: where a camera that stays in its place stands
    Deck others;  // the shots after the establishing shot are dealt from this
} Tour;
int tour_shots(void); // how many kinds of shot there are

// The tour at its beginning: the establishing shot.
Tour start_tour(const Subject *s);

// Cut to the establishing shot, which shows the place and its landmark: for
// when the place has changed.
void establish(Tour *t, const Subject *s);

// Move the tour on by `dt` seconds, to another shot when this one is over or
// a `cut` is asked for: after the establishing shot every other kind of shot
// comes up once, in a random order, and then it begins again.
void roll_film(Tour *t, const Subject *s, double dt, int cut);

// The view the tour shows now. What the `user` changed from the default
// view with the mouse still counts in the shots that circle the car.
View tour_view(const Tour *t, const Subject *s, View user);

#endif
