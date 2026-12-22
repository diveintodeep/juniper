// What the user asks for, on the command line and with keys and mouse, and
// the terminal those come through.

#ifndef JUNIPER_CONTROLS_H
#define JUNIPER_CONTROLS_H

#include "camera.h"

// With "--scene random" the drive moves on to another place this often
// unless told otherwise, and with "--weather random" to other weather.
static const double SHUFFLE_SECONDS = 90, WEATHER_SECONDS = 150;

// How many frames a second it draws unless told otherwise: fewer take less
// of the processor, and move less smoothly.
enum { USUAL_FPS = 30 };

// What can be changed while the program runs.
typedef struct {
    View view;
    double cruise;
    int paint; // index into PAINTS
    int scene; // index into SCENES
    int shuffle; // move on to another scene, picked at random, every Options.scene_seconds
    int weather; // index into WEATHERS
    int changeable; // the weather changes, at random, every WEATHER_SECONDS
    int tour;  // the camera moves by itself
    int cut;   // asked for: go on to the tour's next shot now
    int autonomy; // draw what the driving logic sees and plans
    int paused, quit;
    int drag_x, drag_y; // last mouse cell while dragging
} Controls;

// What is settled when the program starts.
typedef struct {
    unsigned seed;
    int frame_limit;   // 0: run until the user quits
    int columns, rows; // 0: as large as the terminal
    int compact_title;
    int weather_odds[3]; // with random weather, how often it is clear, rains and snows: cards of a deck
    int timing; // report at the end how long a frame took
    double scene_seconds; // with a random scene, how long to stay in one
    int fps; // frames a second
} Options;

// Take the terminal over for a moving picture, keys and the mouse, and give
// it back as it was.
void setup_terminal(void);
void restore_terminal(void);

// Act on the keys pressed and the mouse moved since the last call. Does
// nothing unless the terminal was taken over.
void handle_input(Controls *c);

#endif
