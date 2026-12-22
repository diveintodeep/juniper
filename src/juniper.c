// Text-mode night drive: a Model Y "Juniper" drives itself down an endless,
// randomly generated road through one of several scenes.
//
// The world is built from triangles every frame and drawn with a small
// z-buffer rasterizer; each terminal cell averages 2x2 samples and becomes
// one colored character whose density is its brightness.
//
// The car is not on rails: see driving.h.
//
// Axes: x east, y up, z north. Heading 0 faces +z and grows to the right.
// Units: meters, seconds, radians.
//
// Build: make
// Run:   ./juniper --help

#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "camera.h"
#include "controls.h"
#include "settings.h"
#include "deck.h"
#include "draw.h"
#include "page.h"
#include "files.h"
#include "recording.h"
#include "driving.h"
#include "picture.h"
#include "scenery.h"
#include "text.h"
#include "vehicles.h"
#include "weather.h"
#include "world.h"

// A place's landmark drifts to stay where it belongs, ahead of the car and
// to its right, this share of the way per second.
static const double LANDMARK_FOLLOW_RATE = 1.0;

static const double CAMERA_BACK_OFF = 7.0; // m further away than the view says

// The plan lies on the road ahead, which the car hides from the usual low
// chase view, so the autonomy view looks from a little higher and further
// back, but not so high that the sky leaves the picture.
static const double AUTONOMY_RISE = 0.08, AUTONOMY_BACK_OFF = 5.0;

// --- Program ----------------------------------------------------------------

static double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// What the cards of a deck stand for, and one of them dealt again every
// `seconds`.
typedef struct {
    Deck deck;
    int cards[MOST_CHOICES]; // what each card stands for: a scene, or a weather
    int card;                // dealt last; -1 before the first
    double seconds;
    double since; // seconds since the last was dealt
} Shuffle;

// Deal the next card. Returns what it stands for.
static int pick(const World *w, Shuffle *s) {
    s->card = deal(w, &s->deck, s->card);
    s->since = 0;
    return s->cards[s->card];
}

// Deal the next card into `choice` once the last has had its time. Returns
// whether it did.
static int reshuffle(const World *w, Shuffle *s, double dt, int *choice) {
    s->since += dt;
    if (s->since < s->seconds) return 0;
    *choice = pick(w, s);
    return 1;
}

// The road, everything driving on it, and the clocks that pace the camera
// and the changes of scene and weather.
typedef struct {
    World world;
    Ego ego;
    TrafficCar cars[TRAFFIC];
    double follow_heading;          // the way a camera behind the car faces; trails the car's heading
    double camera_lag;              //   by this many seconds: Options.camera_lag
    Shuffle scenes;                 // changes of scene: a card for each scene of Options.route
    Shuffle weathers;               // changes of weather: a card for each time in Options.weather_odds
                                    // that a weather comes up
    Tour tour;
    int filming;                    // the tour was on in the frame before
    Vec eye_before;                 // where the camera was a frame ago
    Air air;
} Journey;

// What the camera films on this journey.
static Subject subject(Journey *j) {
    return (Subject){&j->world, &j->ego, j->cars, j->follow_heading};
}

static Journey start_journey(const Options *o, int scene) {
    Journey j = {.world = make_world(o->seed, SCENES[scene], &WEATHERS[0])};
    j.ego = start_ego(&j.world);
    j.follow_heading = j.ego.pose.heading;
    j.camera_lag = o->camera_lag;
    j.world.landmark_azimuth = j.ego.pose.heading + LANDMARK_SIDE;
    j.scenes = (Shuffle){{.salt = SALT_SCENES}, .card = -1, .seconds = o->scene_seconds};
    for (int k = 0; k < o->stops; k++) j.scenes.cards[j.scenes.deck.count++] = o->route[k];
    j.weathers = (Shuffle){{.salt = SALT_WEATHERS}, .card = -1, .seconds = WEATHER_SECONDS};
    for (int weather = 0; weather < WEATHER_COUNT; weather++)
        for (int k = 0; k < o->weather_odds[weather]; k++) j.weathers.cards[j.weathers.deck.count++] = weather;
    start_traffic(&j.world, j.cars, &j.ego);
    return j;
}

// Apply the controls and move everything on by `dt` seconds. `eye` is where
// the camera was in the frame before.
static void advance(Journey *j, Controls *c, Vec eye, double dt) {
    j->ego.paint = PAINTS[c->paint].color;
    int new_scene = j->world.scene != SCENES[c->scene];
    j->world.scene = SCENES[c->scene];
    if (new_scene) match_traffic(&j->world, j->cars);
    j->world.weather = weather_in(j->world.scene, c->weather);
    if (c->paused) return;
    j->ego.cruise = c->cruise;
    drive(&j->world, &j->ego, j->cars, dt);
    move_traffic(&j->world, j->cars, &j->ego, dt, j->world.time);
    j->follow_heading += (j->ego.pose.heading - j->follow_heading) * fmin(1, dt / j->camera_lag);
    Subject filmed = subject(j);
    // The tour begins when it is switched on, with the car where it is by then.
    if (!c->tour || !j->filming) j->tour = start_tour(&filmed);
    else if (new_scene) establish(&j->tour, &filmed);
    else roll_film(&j->tour, &filmed, dt, c->cut);
    j->filming = c->tour;
    c->cut = 0;
    j->world.time += dt;
    j->world.flash = lightning(&j->world);
    j->air = blown(j->air, sub(eye, j->eye_before), dt);
    j->eye_before = eye;
    if (c->shuffle) reshuffle(&j->world, &j->scenes, dt, &c->scene);
    if (c->changeable) reshuffle(&j->world, &j->weathers, dt, &c->weather);
    j->world.landmark_azimuth += (j->ego.pose.heading + LANDMARK_SIDE - j->world.landmark_azimuth) *
                                 fmin(1, LANDMARK_FOLLOW_RATE * dt);
}

// Where the camera is: on tour, or where the user put it, further up and
// back when the autonomy view needs to show the road ahead.
static View camera_view(const Controls *c, Journey *j) {
    Subject filmed = subject(j);
    if (c->tour) return tour_view(&j->tour, &filmed, c->view);
    View view = c->view;
    view.distance += CAMERA_BACK_OFF;
    if (c->autonomy) {
        view.elevation += AUTONOMY_RISE;
        view.distance += AUTONOMY_BACK_OFF;
    }
    return view;
}

// Size of the picture in characters: as asked for, else the terminal's.
static void picture_size(const Options *o, int *columns, int *rows) {
    struct winsize ws;
    *columns = o->columns;
    *rows = o->rows;
    if (!*columns && ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        *columns = ws.ws_col;
        *rows = ws.ws_row;
    }
    if (!*columns) { *columns = 120; *rows = 40; }
}

// Make the frame and the text buffer fit a picture of this many characters.
static void resize(Frame *f, char **text, int columns, int rows) {
    if (f->width == columns * SUPERSAMPLE && f->height == rows * SUPERSAMPLE) return;
    frame_resize(f, columns * SUPERSAMPLE, rows * SUPERSAMPLE);
    *text = realloc(*text, (size_t)columns * rows * CELL_BYTES + 64);
}

// Seconds to move on by this frame. On screen it waits out the rest of the
// frame; offline every frame is the same length so the output is repeatable.
static double frame_step(double *last, int interactive, int fps) {
    double frame_time = 1.0 / fps, elapsed = now_seconds() - *last;
    if (interactive && elapsed < frame_time) {
        usleep((useconds_t)((frame_time - elapsed) * 1e6));
        elapsed = frame_time;
    }
    *last = now_seconds();
    // A frame that came late moves on by no more than a frame and a half.
    return interactive ? fmin(elapsed, 1.5 * frame_time) : frame_time;
}

// Add a page to a recording, `seconds` into it. Returns 0 if there is no
// memory for it.
static int record_page(FILE *recording, double seconds, const Page *page) {
    char *taken = NULL;
    size_t taken_length = 0;
    FILE *out = open_memstream(&taken, &taken_length);
    if (!out) return 0;
    put_page(out, page);
    fclose(out);
    record_frame(recording, seconds, taken, taken_length);
    free(taken);
    return 1;
}

// Where the file `name` is saved: where it says, if it names a folder, and
// else in the folder that pictures and recordings go to.
static void saved_path(const Options *o, const char *name, char *path) {
    if (strchr(name, '/')) snprintf(path, PATH_ROOM, "%s", name);
    else snprintf(path, PATH_ROOM, "%s/%s", o->save_folder, name);
}

// Save a page as a recording of its own, in a file of that folder that is
// not there yet: juniper-SEED-1.cast, then -2 and so on. Says in `notice`
// what became of it.
static void save_page(const Options *o, const Page *page, char *notice, size_t size) {
    char name[64], path[PATH_ROOM];
    int number = 0;
    do {
        snprintf(name, sizeof name, "juniper-%u-%d.cast", o->seed, ++number);
        saved_path(o, name, path);
    } while (access(path, F_OK) == 0);
    FILE *recording = start_recording(path, page->columns, page->rows);
    int taken = recording && record_page(recording, 0, page);
    int whole = recording && end_recording(recording);
    snprintf(notice, size, taken && whole ? " saved %s " : " could not write %s ", path);
}

// Begin the recording that `o` asks for, of as many frames as it says; its
// file is named in `path`. Returns NULL, having said why, if it cannot be.
static FILE *begin_recording(const Options *o, char *path) {
    int columns, rows;
    picture_size(o, &columns, &rows);
    saved_path(o, o->record, path);
    FILE *recording = NULL;
    if (!o->frame_limit) fprintf(stderr, "--record needs --frames N: how many frames to record\n");
    else if (!(recording = start_recording(path, columns, rows))) perror(path);
    return recording;
}

// What the keys do that matter while the drive is paused is shown then, at
// the foot of the picture, once the camera has been still for GUIDE_AFTER
// seconds. What is said about a saved picture stays for NOTICE_SECONDS.
static const double GUIDE_AFTER = 0.6, NOTICE_SECONDS = 3;

// Show the recording that `o` names on the terminal, each frame at its time,
// and leave the last one there until the user closes it. Not on a terminal,
// what the recording wrote is written out at once. Returns the status to
// exit with.
static int show_recording(const Options *o) {
    char path[PATH_ROOM];
    saved_path(o, o->show, path);
    int columns, rows, here_columns, here_rows;
    FILE *recording = open_recording(path, &columns, &rows);
    if (!recording && errno) perror(path);
    else if (!recording) fprintf(stderr, "%s is not a recording\n", path);
    if (!recording) return 1;
    int on_terminal = isatty(STDOUT_FILENO);
    picture_size(&(Options){0}, &here_columns, &here_rows);
    if (on_terminal && (here_columns < columns || here_rows < rows)) {
        fprintf(stderr, "%s needs a terminal of %d by %d characters, and this one is %d by %d\n", path,
                columns, rows, here_columns, here_rows);
        fclose(recording);
        return 1;
    }
    if (on_terminal) setup_terminal();
    Controls c = {0};
    char *written = NULL;
    size_t length;
    double began = now_seconds(), seconds;
    while (!c.quit && next_frame(recording, &seconds, &written, &length)) {
        for (; on_terminal && !c.quit && now_seconds() - began < seconds; usleep(2000)) handle_input(&c);
        fwrite(written, 1, length, stdout);
        fflush(stdout);
    }
    for (; on_terminal && !c.quit; usleep(20000)) handle_input(&c);
    if (on_terminal) restore_terminal();
    else printf("\x1b[0m\n");
    free(written);
    fclose(recording);
    return 0;
}

// How long the frames took, for --timing.
typedef struct {
    double drawing, text; // seconds spent drawing them and turning them into text
    int frames;
} Timing;

// Give the terminal back, or end the recording, and say what the user needs
// to know of the run. Returns the status to exit with.
static int finish(const Options *o, FILE *recording, const char *record_path, const Frame *f, Timing spent) {
    int whole = 1;
    if (!o->frame_limit) {
        restore_terminal();
        printf("seed %u\n", o->seed); // to drive this road again: --seed
    } else if (!recording) {
        printf("\x1b[0m\n");
    } else if ((whole = end_recording(recording))) {
        printf("recorded %d frames, %.1f seconds, in %s\n", spent.frames, (double)spent.frames / o->fps,
               record_path);
    } else {
        fprintf(stderr, "%s could not be written whole\n", record_path);
    }
    if (o->timing && spent.frames)
        fprintf(stderr, "%d frames of %d by %d characters: %.2f ms a frame to draw, %.2f ms to turn into text\n",
                spent.frames, f->width / SUPERSAMPLE, f->height / SUPERSAMPLE,
                spent.drawing * 1000 / spent.frames, spent.text * 1000 / spent.frames);
    return !whole;
}

int main(int argc, char **argv) {
    // Two copies started in the same second still get different drives.
    Options options = {.seed = (unsigned)time(NULL) ^ (unsigned)getpid() * 0x9E3779B1u,
                       .scene_seconds = SHUFFLE_SECONDS, .fps = USUAL_FPS,
                       .camera_lag = USUAL_CAMERA_LAG, .save_folder = USUAL_SAVE_FOLDER};
    Controls controls = {.view = DEFAULT_VIEW, .cruise = DEFAULT_CRUISE};
    int status = read_settings(argc, argv, &options, &controls);
    if (status >= 0) return status;
    if (options.show) return show_recording(&options);
    int interactive = options.frame_limit == 0;
    char record_path[PATH_ROOM] = "";
    FILE *recording = options.record ? begin_recording(&options, record_path) : NULL;
    if (options.record && !recording) return 1;

    Journey journey = start_journey(&options, controls.scene);
    if (controls.shuffle) controls.scene = pick(&journey.world, &journey.scenes);
    if (controls.changeable) controls.weather = pick(&journey.world, &journey.weathers);
    Frame frame = {0};
    Page page = {0};
    Timing spent = {0};
    double still = 0, notice_left = 0; // seconds the camera has been still, and that `notice` stays
    char notice[PATH_ROOM + 32] = "", guide[READOUT_LENGTH];
    write_guide(guide, sizeof guide);
    if (interactive) setup_terminal();

    double last = now_seconds();
    for (int tick = 0; interactive || tick < options.frame_limit; tick++) {
        picture_size(&options, &page.columns, &page.rows);
        resize(&frame, &page.text, page.columns, page.rows);
        double dt = frame_step(&last, interactive, options.fps);

        handle_input(&controls);
        if (controls.quit) break;
        still = controls.touched ? 0 : still + dt;
        notice_left -= dt;
        controls.touched = 0;
        advance(&journey, &controls, frame.eye, dt);

        double started = now_seconds();
        Subject filmed = subject(&journey);
        aim_camera(&frame, &filmed, camera_view(&controls, &journey));
        // Offline only the last frame is shown, so only it is drawn, unless
        // the frames are being recorded or the drawing is what is being timed.
        int shown = interactive || recording || tick == options.frame_limit - 1;
        if (!shown && !options.timing) continue;
        draw_world(&frame, &journey.world, &journey.ego, journey.cars, journey.air, controls.autonomy);
        double drawn = now_seconds();
        Picture picture = {&frame, &journey.world};
        write_labels(&page, &filmed, &controls, &options);
        if (controls.save) {
            // The picture as it is, without the guide.
            set_picture(&page, &picture);
            save_page(&options, &page, notice, sizeof notice);
            notice_left = NOTICE_SECONDS;
            controls.save = 0;
        }
        if (notice_left > 0) add_foot(&page, notice);
        else if (controls.paused && still > GUIDE_AFTER) add_foot(&page, guide);
        set_picture(&page, &picture);
        spent.drawing += drawn - started;
        spent.text += now_seconds() - drawn;
        spent.frames++;
        if (!shown) continue;
        if (!recording) put_page(stdout, &page);
        else if (!record_page(recording, (double)tick / options.fps, &page)) break;
    }

    status = finish(&options, recording, record_path, &frame, spent);
    frame_free(&frame);
    free(page.text);
    return status;
}
