// What the user asks for, on the command line and with keys and mouse, and
// the terminal those come through.

#ifndef JUNIPER_CONTROLS_H
#define JUNIPER_CONTROLS_H

#include "camera.h"
#include "deck.h"

// With several scenes to go round the drive moves on to another place this often
// unless told otherwise, and with "--weather random" to other weather.
static const double SHUFFLE_SECONDS = 90;
enum { WEATHER_SECONDS = 150 };

// How many frames a second it draws unless told otherwise: fewer take less
// of the processor, and move less smoothly.
enum { USUAL_FPS = 30 };

// Where pictures and recordings are saved unless told otherwise: the folder
// the program runs in.
#define USUAL_SAVE_FOLDER "."

// How long, in seconds, the camera behind the car takes to turn the way the
// car has turned, unless told otherwise. Longer, and bends swing the far
// background less, and show more of the side of the car.
static const double USUAL_CAMERA_LAG = 3;

// What can be changed while the program runs.
typedef struct {
    View view;
    double cruise;
    int paint; // index into PAINTS
    int scene; // index into SCENES
    int shuffle; // move on to another scene of Options.route, picked at random, every Options.scene_seconds
    int weather; // index into WEATHERS
    int changeable; // the weather changes, at random, every WEATHER_SECONDS
    int tour;  // the camera moves by itself
    int cut;   // asked for: go on to the tour's next shot now
    int autonomy; // draw what the driving logic sees and plans
    int paused, quit;
    int hide_text; // nothing is written over the picture
    int save;      // asked for: save the picture as it is now
    int touched;   // the camera was moved since this was last cleared
    int drag_x, drag_y; // last mouse cell while dragging
} Controls;

// What is settled when the program starts.
typedef struct {
    unsigned seed;
    int frame_limit;   // 0: run until the user quits
    int columns, rows; // 0: as large as the terminal
    int compact_title;
    int hide_title; // the place's name is not written over the picture
    int weather_odds[3]; // with random weather, how often it is clear, rains and snows: cards of a deck
    int timing; // report at the end how long a frame took
    int route[MOST_CHOICES]; // the scenes to go round, as indexes into SCENES: cards of a deck
    int stops;               // how many of them
    double scene_seconds; // going round scenes, how long to stay in one
    int fps; // frames a second
    const char *save_folder; // where pictures go, and a recording named without a folder
    const char *show; // the recording to show on the terminal instead of driving, or NULL
    const char *record; // the file to record the frames in instead of showing them, or NULL
    double camera_lag; // seconds the camera behind the car trails the car's heading by
} Options;

// Take the terminal over for a moving picture, keys and the mouse, and give
// it back as it was.
void setup_terminal(void);
void restore_terminal(void);

// Act on the keys pressed and the mouse moved since the last call. Does
// nothing unless the terminal was taken over.
void handle_input(Controls *c);

// The keys and the mouse, for the help: how many kinds of them there are,
// what each is called and what it does.
int key_count(void);
const char *key_name(int i);
const char *key_about(int i);

// What the keys do that matter while the drive is paused, as a line of text.
void write_guide(char *text, size_t size);

#endif
