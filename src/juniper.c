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

// --- Title --------------------------------------------------------------------

static const int TITLE_ROW = 3;
static const int TITLE_COLUMNS = 180; // the title grows a size for every so many columns

// How large to letter the place's name on a screen `columns` wide: a dot of
// a letter is a cell, or half a cell if `compact`, and on a screen wide
// enough for more than that, one size for every TITLE_COLUMNS columns.
static int title_size(int columns, int compact) {
    int least = compact ? 1 : 2, grown = columns / TITLE_COLUMNS;
    return grown > least ? grown : least;
}

// Column where the place's name starts, in the top right corner; less than
// 2 if the terminal is too narrow for it.
static int title_left(const char *title, const Lettering *style, int columns, int compact) {
    // Room for the shadow and a margin.
    return columns - lettering_cells(title, style, title_size(columns, compact)) - 3;
}

static double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// --- Program ----------------------------------------------------------------

// One of a deck's choices, dealt again every `seconds`.
typedef struct {
    Deck deck;
    double seconds;
    double since; // seconds since the last was dealt
} Shuffle;

// Returns whether another was dealt.
static int reshuffle(const World *w, Shuffle *s, double dt, int *current) {
    s->since += dt;
    if (s->since < s->seconds) return 0;
    *current = deal(w, &s->deck, *current);
    s->since = 0;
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
    Shuffle scenes, weathers;       // random changes of scene and of weather
    int forecast[MOST_CHOICES];     // the deck random weather is dealt from: a card for each time in
                                    // Options.weather_odds that a weather comes up
    int card;                       // of `forecast`, dealt last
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
    j.scenes = (Shuffle){{.count = SCENE_COUNT, .salt = SALT_SCENES}, .seconds = o->scene_seconds};
    j.weathers = (Shuffle){{.salt = SALT_WEATHERS}, .seconds = WEATHER_SECONDS};
    for (int weather = 0; weather < WEATHER_COUNT; weather++)
        for (int k = 0; k < o->weather_odds[weather]; k++) j.forecast[j.weathers.deck.count++] = weather;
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
    j->air = blown(j->air, sub(eye, j->eye_before), dt);
    j->eye_before = eye;
    if (c->shuffle) reshuffle(&j->world, &j->scenes, dt, &c->scene);
    if (c->changeable && reshuffle(&j->world, &j->weathers, dt, &j->card))
        c->weather = j->forecast[j->card];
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

// How the car is driving, and where: `head` stands out, `rest` follows it.
static void status_text(const Journey *j, const Controls *c, char *head, char *rest, size_t size) {
    const Ego *e = &j->ego;
    snprintf(head, size, " FULL SELF-DRIVING  %-17s ", MODE_NAME[e->mode]);
    snprintf(rest, size, " %3.0f km/h (set %3.0f)  steer %+5.1f deg  lane %d  %s  %s  %s ",
             e->mover.speed * 3.6, e->cruise * 3.6, e->steer * 360 / TWO_PI, e->mover.lane + 1,
             PAINTS[c->paint].name, j->world.scene->name, j->world.weather->name);
}

// What the car is about to do. What it always has to say comes first; what
// holds only now and then comes after, so nothing else moves as it comes and goes.
static void plan_text(const Journey *j, char *text, size_t size) {
    const Ego *e = &j->ego;
    char lead[60] = "", curve[30] = "";
    if (e->plan.lead >= 0)
        snprintf(lead, sizeof lead, "  car ahead: %2.0f m, %3.0f km/h",
                 gap_between(mover(j->cars, e, TRAFFIC), mover(j->cars, e, e->plan.lead)),
                 j->cars[e->plan.lead].mover.speed * 3.6);
    // A bend limits the speed only if it asks for less than the car wants.
    if (e->plan.curve_speed < e->cruise)
        snprintf(curve, sizeof curve, "  curve limit %3.0f km/h", e->plan.curve_speed * 3.6);
    snprintf(text, size, " PLAN  target %3.0f km/h  steering at a point %2.0f m ahead%s%s ",
             e->plan.target_speed * 3.6, pursuit_lookahead(e), lead, curve);
}

static const Lettering READOUT = {NULL, 0, 0, {255, 255, 255}, {150, 170, 200}, {0, 0, 0}};
enum { READOUT_SIZE = 1, READOUT_LENGTH = 240 };

// A line of text over the picture: lettered large in `style` at `size`, or
// with size 0 plain, its first `bold` characters standing out.
typedef struct {
    char text[2 * READOUT_LENGTH];
    const Lettering *style;
    int size, bold;
    int top, left;
} Label;
enum { MOST_LABELS = 4 };

static Area label_area(const Label *l) {
    if (l->size) return lettering_area(l->text, l->style, l->top, l->left, l->size);
    return (Area){l->top, l->left, 1, (int)strlen(l->text)};
}

static void print_label(const Label *l, FILE *out) {
    if (l->size) letter(out, l->text, l->style, l->top, l->left, l->size);
    else fprintf(out, "\x1b[%d;%dH\x1b[0;1m%.*s\x1b[0;2m%s\x1b[0m", l->top, l->left, l->bold, l->text,
                l->text + l->bold);
}

// The picture as text in `text`, which has room for it, with the cells of
// the `count` labels `over` it left out. Returns its length.
static size_t picture_text(const Picture *p, int columns, int rows, const Label *over, int count, char *text) {
    Area kept[MOST_LABELS];
    for (int k = 0; k < count; k++) kept[k] = label_area(&over[k]);
    return picture_to_text(p, sample_color, columns, rows, kept, count, text);
}

// Write a frame, the picture as text and the labels over it, to `out`.
static void put_frame(FILE *out, const char *text, size_t length, const Label *over, int count) {
    fwrite(text, 1, length, out);
    for (int k = 0; k < count; k++) print_label(&over[k], out);
    fflush(out);
}

// Add such a frame to a recording, `seconds` into it. Returns 0 if there is
// no memory for it.
static int record_picture(FILE *recording, double seconds, const char *text, size_t length,
                          const Label *over, int count) {
    char *taken = NULL;
    size_t taken_length = 0;
    FILE *out = open_memstream(&taken, &taken_length);
    if (!out) return 0;
    put_frame(out, text, length, over, count);
    fclose(out);
    record_frame(recording, seconds, taken, taken_length);
    free(taken);
    return 1;
}

// Where the file `name` is saved: where it says, if it names a folder, and
// else in the folder that pictures and recordings go to.
enum { PATH_LENGTH = 1200 };
static void saved_path(const Options *o, const char *name, char *path) {
    if (strchr(name, '/')) snprintf(path, PATH_LENGTH, "%s", name);
    else snprintf(path, PATH_LENGTH, "%s/%s", o->save_folder, name);
}

// Save such a frame as a recording of its own, in a file of that folder that
// is not there yet: juniper-SEED-1.cast, then -2 and so on. Says in `notice`
// what became of it.
static void save_picture(const Options *o, int columns, int rows, const char *text, size_t length,
                         const Label *over, int count, char *notice, size_t size) {
    char name[64], path[PATH_LENGTH];
    int number = 0;
    do {
        snprintf(name, sizeof name, "juniper-%u-%d.cast", o->seed, ++number);
        saved_path(o, name, path);
    } while (access(path, F_OK) == 0);
    FILE *recording = start_recording(path, columns, rows);
    int taken = recording && record_picture(recording, 0, text, length, over, count);
    int whole = recording && end_recording(recording);
    snprintf(notice, size, taken && whole ? " saved %s " : " could not write %s ", path);
}

// What the keys do that matter while the drive is paused: shown then, at the
// foot of the picture, once the camera has been still for GUIDE_AFTER
// seconds. What is said about a saved picture stays for NOTICE_SECONDS.
static const char *const GUIDE =
    " PAUSED   p: resume   drag, arrows: turn   wheel: distance   z x: lens   h: text   s: save picture ";
static const double GUIDE_AFTER = 0.6, NOTICE_SECONDS = 3;

// `text` as a line at the foot of a picture of `columns` by `rows`.
static Label foot_label(const char *text, int columns, int rows) {
    Label l = {.top = rows, .left = 1};
    snprintf(l.text, sizeof l.text, "%.*s", columns, text);
    return l;
}

// What is written over the picture, in the order to print it: the place's
// name in the top right corner in its own lettering, unless it is hidden or
// the terminal is too narrow for it, and the readouts at the top left: the status and, in
// the autonomy view, the plan under it. The readouts are lettered large if
// all of them fit left of the name, or in the whole width if it is hidden, and are plain text if any does not;
// plain, they lie over the name where they meet. Returns how many there are:
// none if the text is hidden.
static int labels(const Journey *j, const Controls *c, const Options *o, int columns, Label *out) {
    if (c->hide_text) return 0;
    const Scene *scene = j->world.scene;
    int count = 0, room = title_left(scene->name, &scene->lettering, columns, o->compact_title);
    if (o->hide_title) room = columns;
    else if (room >= 2) {
        out[count] = (Label){.style = &scene->lettering, .size = title_size(columns, o->compact_title),
                             .top = TITLE_ROW, .left = room};
        snprintf(out[count++].text, sizeof out->text, "%s", scene->name);
    }
    char head[2][READOUT_LENGTH] = {"", ""}, rest[2][READOUT_LENGTH];
    status_text(j, c, head[0], rest[0], READOUT_LENGTH);
    if (c->autonomy) plan_text(j, rest[1], READOUT_LENGTH);
    int lines = c->autonomy ? 2 : 1, large = 1, first = count;
    for (int i = 0; i < lines; i++) {
        out[count] = (Label){.bold = (int)strlen(head[i])};
        snprintf(out[count].text, sizeof out->text, "%s%s", head[i], rest[i]);
        if (lettering_cells(out[count++].text, &READOUT, READOUT_SIZE) + 3 > room) large = 0;
    }
    int pitch = lettering_rows(READOUT_SIZE) + 1; // rows from one large readout to the next
    for (int i = 0; i < lines; i++) {
        Label *l = &out[first + i];
        if (large) l->style = &READOUT, l->size = READOUT_SIZE, l->top = 2 + i * pitch, l->left = 2;
        else l->top = 1 + i, l->left = 1;
    }
    return count;
}

// Show the recording that `o` names on the terminal, each frame at its time,
// and leave the last one there until the user closes it. Not on a terminal,
// what the recording wrote is written out at once. Returns the status to
// exit with.
static int show_recording(const Options *o) {
    char path[PATH_LENGTH];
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

int main(int argc, char **argv) {
    // Two copies started in the same second still get different drives.
    Options options = {.seed = (unsigned)time(NULL) ^ (unsigned)getpid() * 0x9E3779B1u,
                       .scene_seconds = SHUFFLE_SECONDS, .fps = USUAL_FPS,
                       .camera_lag = USUAL_CAMERA_LAG, .save_folder = USUAL_SAVE_FOLDER};
    Controls controls = {.view = DEFAULT_VIEW, .cruise = DEFAULT_CRUISE};
    int status = read_settings(argc, argv, &options, &controls);
    if (status >= 0) return status;
    if (options.show) return show_recording(&options);

    Journey journey = start_journey(&options, controls.scene);
    if (controls.shuffle) controls.scene = deal(&journey.world, &journey.scenes.deck, -1);
    if (controls.changeable) {
        journey.card = deal(&journey.world, &journey.weathers.deck, -1);
        controls.weather = journey.forecast[journey.card];
    }
    Frame frame = {0};
    char *text = NULL;
    struct { double drawing, text; int frames; } timing = {0}; // seconds spent, for --timing
    int interactive = options.frame_limit == 0;
    FILE *recording = NULL;
    char record_path[PATH_LENGTH] = "";
    if (options.record) {
        saved_path(&options, options.record, record_path);
        int columns, rows;
        picture_size(&options, &columns, &rows);
        if (interactive) fprintf(stderr, "--record needs --frames N: how many frames to record\n");
        else if (!(recording = start_recording(record_path, columns, rows))) perror(record_path);
        if (!recording) return 1;
    }
    if (interactive) setup_terminal();

    double last = now_seconds();
    double still = 0, notice_left = 0; // seconds the camera has been still, and that `notice` stays
    char notice[PATH_LENGTH + 32] = "";
    for (int tick = 0; interactive || tick < options.frame_limit; tick++) {
        int columns, rows;
        picture_size(&options, &columns, &rows);
        resize(&frame, &text, columns, rows);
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
        Label over[MOST_LABELS];
        int label_count = labels(&journey, &controls, &options, columns, over);
        if (controls.save) {
            // The picture as it is, without the guide.
            size_t length = picture_text(&picture, columns, rows, over, label_count, text);
            save_picture(&options, columns, rows, text, length, over, label_count, notice, sizeof notice);
            notice_left = NOTICE_SECONDS;
            controls.save = 0;
        }
        if (notice_left > 0) over[label_count++] = foot_label(notice, columns, rows);
        else if (controls.paused && still > GUIDE_AFTER) over[label_count++] = foot_label(GUIDE, columns, rows);
        size_t length = picture_text(&picture, columns, rows, over, label_count, text);
        timing.drawing += drawn - started;
        timing.text += now_seconds() - drawn;
        timing.frames++;
        if (!shown) continue;
        if (!recording) put_frame(stdout, text, length, over, label_count);
        else if (!record_picture(recording, (double)tick / options.fps, text, length, over, label_count)) break;
    }

    if (interactive) {
        restore_terminal();
        printf("seed %u\n", options.seed); // to drive this road again: --seed
    } else if (!recording) {
        printf("\x1b[0m\n");
    } else if (end_recording(recording)) {
        printf("recorded %d frames, %.1f seconds, in %s\n", timing.frames,
               (double)timing.frames / options.fps, record_path);
    } else {
        fprintf(stderr, "%s could not be written whole\n", record_path);
        return 1;
    }
    if (options.timing && timing.frames)
        fprintf(stderr, "%d frames of %d by %d characters: %.2f ms a frame to draw, %.2f ms to turn into text\n",
                timing.frames, frame.width / SUPERSAMPLE, frame.height / SUPERSAMPLE,
                timing.drawing * 1000 / timing.frames, timing.text * 1000 / timing.frames);
    frame_free(&frame);
    free(text);
    return 0;
}
