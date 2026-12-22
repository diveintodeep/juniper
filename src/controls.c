#include "controls.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "driving.h"
#include "scenery.h"
#include "vehicles.h"
#include "weather.h"

static const double DRAG_SENSITIVITY = 0.015;
static const double ZOOM_FACTOR = 0.9;

// --- Terminal ---------------------------------------------------------------

static struct termios saved_termios;
static int raw_mode = 0;

void restore_terminal(void) {
    if (raw_mode) tcsetattr(STDIN_FILENO, TCSANOW, &saved_termios);
    // Stop mouse reporting, reset colors, show the cursor, leave the alternate screen.
    const char *reset = "\x1b[?1002l\x1b[?1006l\x1b[0m\x1b[?25h\x1b[?1049l";
    if (write(STDOUT_FILENO, reset, strlen(reset)) < 0) {}
}

static void on_signal(int sig) {
    (void)sig;
    restore_terminal();
    _exit(0);
}

void setup_terminal(void) {
    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &saved_termios) == 0) {
        struct termios raw = saved_termios;
        raw.c_lflag &= ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        raw_mode = 1;
    }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    // Alternate screen, hidden cursor, mouse drag reporting in SGR format.
    printf("\x1b[?1049h\x1b[?25l\x1b[2J\x1b[?1002h\x1b[?1006h");
}

// --- Controls ---------------------------------------------------------------


// A press of z or x changes the lens by this factor, up to as long a lens
// as the tour's longest.
static const double LENS_FACTOR = 1.15, LONGEST_LENS = 6;

static void orbit(View *view, double columns, double rows) {
    view->azimuth -= columns * DRAG_SENSITIVITY;
    // A cell is about twice as tall as it is wide. Stay above the ground.
    view->elevation = clamp(view->elevation + rows * 2 * DRAG_SENSITIVITY, 0.03, 1.5);
}

// SGR mouse report "ESC [ < button ; column ; row M": bit 32 marks motion,
// buttons 64 and 65 are the wheel.
static void handle_mouse(Controls *c, int button, int x, int y) {
    if (button == 64) c->view.distance = clamp(c->view.distance * ZOOM_FACTOR, 4, 60);
    if (button == 65) c->view.distance = clamp(c->view.distance / ZOOM_FACTOR, 4, 60);
    if (button == 32) orbit(&c->view, x - c->drag_x, y - c->drag_y);
    c->touched = 1;
    c->drag_x = x;
    c->drag_y = y;
}

// What each key does.
static const double CRUISE_STEP = 2.5; // m/s, 9 km/h: what a press of + or - changes the cruise speed by
static void quit(Controls *c, char key) { (void)key, c->quit = 1; }
static void reset_view(Controls *c, char key) { (void)key, c->view = DEFAULT_VIEW; }
static void next_paint(Controls *c, char key) { (void)key, c->paint = (c->paint + 1) % PAINT_COUNT; }
static void next_scene(Controls *c, char key) { (void)key, c->scene = (c->scene + 1) % SCENE_COUNT; }
static void next_weather(Controls *c, char key) { (void)key, c->weather = (c->weather + 1) % WEATHER_COUNT; }
static void switch_tour(Controls *c, char key) { (void)key, c->tour = !c->tour; }
static void cut(Controls *c, char key) { (void)key, c->cut = 1; }
static void switch_autonomy(Controls *c, char key) { (void)key, c->autonomy = !c->autonomy; }
static void switch_pause(Controls *c, char key) { (void)key, c->paused = !c->paused; }
static void switch_text(Controls *c, char key) { (void)key, c->hide_text = !c->hide_text; }
static void save(Controls *c, char key) { (void)key, c->save = 1; }
static void change_lens(Controls *c, char key) {
    c->view.zoom = clamp(key == 'z' ? c->view.zoom * LENS_FACTOR : c->view.zoom / LENS_FACTOR, 1, LONGEST_LENS);
    c->touched = 1;
}
static void change_cruise(Controls *c, char key) {
    c->cruise = clamp(c->cruise + (key == '-' ? -CRUISE_STEP : CRUISE_STEP), MIN_CRUISE, MAX_CRUISE);
}

// The keys and the mouse: what the help calls each and says of it, what the
// guide for a paused drive says of it, if it matters then, and what a press
// does. The mouse and the arrow keys are told apart from keys before they
// get here: handle_mouse() and handle_arrow().
typedef struct {
    const char *name, *about, *paused;
    const char *keys; // the characters that do it
    void (*press)(Controls *c, char key);
} Key;
static const Key KEYS[] = {
    {"drag", "orbit the camera around the car", "turn", NULL, NULL},
    {"arrow keys", "orbit the camera", NULL, NULL, NULL},
    {"wheel", "move closer or further away", "distance", NULL, NULL},
    {"c", "next paint color", NULL, "c", next_paint},
    {"b", "next scene", NULL, "b", next_scene},
    {"w", "next weather", NULL, "w", next_weather},
    {"t", "automatic camera tour on/off", NULL, "t", switch_tour},
    {"n", "on tour: cut to the next shot", NULL, "n", cut},
    {"v", "autonomy view on/off", NULL, "v", switch_autonomy},
    {"+ / -", "raise or lower the cruise speed", NULL, "+=-", change_cruise}, // key_about() says by how much
    {"r", "reset the view", NULL, "r", reset_view},
    {"space, p", "pause: the camera still moves, and the picture says how", "resume", " p", switch_pause},
    {"z / x", "a longer or a shorter lens", "lens", "zx", change_lens},
    {"h", "the text over the picture on/off", "text", "h", switch_text},
    {"s", "save the picture as juniper-SEED-N.cast, a recording of one frame, in the --save-folder",
     "save picture", "s", save},
    {"q", "quit", NULL, "q", quit},
};
enum { KEY_COUNT = sizeof(KEYS) / sizeof(KEYS[0]) };

int key_count(void) { return KEY_COUNT; }
const char *key_name(int i) { return KEYS[i].name; }
const char *key_about(int i) {
    static char text[80];
    if (KEYS[i].press != change_cruise) return KEYS[i].about;
    snprintf(text, sizeof text, "%s by %.0f km/h (%.0f to %.0f)", KEYS[i].about, CRUISE_STEP * 3.6,
             MIN_CRUISE * 3.6, MAX_CRUISE * 3.6);
    return text;
}

void write_guide(char *text, size_t size) {
    size_t used = (size_t)snprintf(text, size, " PAUSED ");
    for (int i = 0; i < KEY_COUNT && used < size; i++)
        if (KEYS[i].paused) used += (size_t)snprintf(text + used, size - used, "  %s: %s ", KEYS[i].name, KEYS[i].paused);
}

static void handle_key(Controls *c, char key) {
    for (int i = 0; i < KEY_COUNT; i++)
        if (KEYS[i].keys && strchr(KEYS[i].keys, key)) KEYS[i].press(c, key);
}

static void handle_arrow(Controls *c, char arrow) {
    if (arrow == 'A') orbit(&c->view, 0, 2);
    if (arrow == 'B') orbit(&c->view, 0, -2);
    if (arrow == 'C') orbit(&c->view, -4, 0);
    if (arrow == 'D') orbit(&c->view, 4, 0);
    c->touched = 1;
}

// Apply everything the user typed or did with the mouse since the last frame.
void handle_input(Controls *c) {
    if (!raw_mode) return;
    char input[1024];
    ssize_t length = read(STDIN_FILENO, input, sizeof(input) - 1);
    if (length <= 0) return;
    input[length] = 0;
    for (int i = 0; i < length;) {
        int button, x, y, used = 0;
        char end;
        if (sscanf(input + i, "\x1b[<%d;%d;%d%c%n", &button, &x, &y, &end, &used) == 4) {
            if (end == 'M') handle_mouse(c, button, x, y);
            i += used;
        } else if (!strncmp(input + i, "\x1b[", 2) && input[i + 2]) {
            handle_arrow(c, input[i + 2]);
            i += 3;
        } else {
            handle_key(c, input[i++]);
        }
    }
}
