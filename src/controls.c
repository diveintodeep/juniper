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

static void handle_key(Controls *c, char key) {
    if (key == 'q') c->quit = 1;
    if (key == 'r') c->view = DEFAULT_VIEW;
    if (key == 'c') c->paint = (c->paint + 1) % PAINT_COUNT;
    if (key == 'b') c->scene = (c->scene + 1) % SCENE_COUNT;
    if (key == 'w') c->weather = (c->weather + 1) % WEATHER_COUNT;
    if (key == 't') c->tour = !c->tour;
    if (key == 'n') c->cut = 1;
    if (key == 'v') c->autonomy = !c->autonomy;
    if (key == ' ' || key == 'p') c->paused = !c->paused;
    if (key == 'h') c->hide_text = !c->hide_text;
    if (key == 's') c->save = 1;
    if (key == 'z' || key == 'x') {
        c->view.zoom = clamp(key == 'z' ? c->view.zoom * LENS_FACTOR : c->view.zoom / LENS_FACTOR, 1, LONGEST_LENS);
        c->touched = 1;
    }
    if (key == '+' || key == '=') c->cruise = clamp(c->cruise + 2.5, MIN_CRUISE, MAX_CRUISE);
    if (key == '-') c->cruise = clamp(c->cruise - 2.5, MIN_CRUISE, MAX_CRUISE);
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
