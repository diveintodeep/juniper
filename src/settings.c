// The settings file and the command line. See settings.h.

#include "files.h"
#include "settings.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "deck.h"
#include "driving.h"
#include "parallel.h"
#include "scenery.h"
#include "vehicles.h"
#include "weather.h"

// --- What can be set --------------------------------------------------------

// One setting: "--name" on the command line, "name" in the settings file.
// set() takes the value as text and returns whether it is one.
typedef struct {
    const char *name;
    const char *value; // what the help calls its value; NULL: a switch, on or off
    const char *needs; // what its value is, for when it is not
    int kept;          // whether the settings file may hold it: not what differs from run to run
    int (*set)(const char *value, Options *o, Controls *c);
    const char *(*standard)(void);   // the value built in, as text
    const char *(*choice)(int i);    // the names its value may be, then NULL; or no such names
    const char *about, *otherwise;   // for the help: what it is for, and what happens without it
} Setting;

static const char *YES = "yes", *NO = "no";

// Read a switch, "yes" or "no", into `on`.
static int read_switch(const char *value, int *on) {
    *on = !strcmp(value, YES);
    return *on || !strcmp(value, NO);
}

// How often random weather is clear, rains and snows unless told otherwise.
static const char *DEFAULT_WEATHER_ODDS = "2:1:1";

// Read odds written like "2:1:1" into `odds`. Returns whether they can be
// dealt: three numbers, none below 0, between 1 and MOST_CHOICES together.
static int read_odds(const char *text, int *odds) {
    int total = 0;
    char rest;
    if (sscanf(text, "%d:%d:%d%c", &odds[CLEAR], &odds[RAIN], &odds[SNOW], &rest) != 3) return 0;
    for (int k = 0; k < 3; k++) {
        if (odds[k] < 0 || odds[k] > MOST_CHOICES) return 0;
        total += odds[k];
    }
    return total >= 1 && total <= MOST_CHOICES;
}

// Index into WEATHERS of the weather called `key`, or -1.
static int find_weather(const char *key) {
    for (int i = 0; i < WEATHER_COUNT; i++)
        if (!strcmp(WEATHERS[i].key, key)) return i;
    return -1;
}

static const char *RANDOM = "random"; // in place of a scene or a weather: go round them all

// One scene, several with commas between to go round, or all of them.
static int set_scene(const char *value, Options *o, Controls *c) {
    o->stops = 0;
    int all = !strcmp(value, RANDOM);
    for (int i = 0; all && i < SCENE_COUNT; i++) o->route[o->stops++] = i;
    for (const char *name = value; !all && name; name = strchr(name, ',') ? strchr(name, ',') + 1 : NULL) {
        char key[32];
        snprintf(key, sizeof key, "%.*s", (int)strcspn(name, ","), name);
        if (o->stops == MOST_CHOICES || (o->route[o->stops++] = find_scene(key)) < 0) return 0;
    }
    c->shuffle = o->stops > 1;
    c->scene = o->route[0]; // of several, one is picked once there is a seed
    return 1;
}
static int set_scene_seconds(const char *value, Options *o, Controls *c) {
    (void)c;
    o->scene_seconds = atof(value);
    return o->scene_seconds > 0;
}
static int set_weather(const char *value, Options *o, Controls *c) {
    (void)o;
    c->changeable = !strcmp(value, RANDOM);
    c->weather = c->changeable ? 0 : find_weather(value); // random: as for the scene
    return c->weather >= 0;
}
static int set_weather_odds(const char *value, Options *o, Controls *c) {
    (void)c;
    return read_odds(value, o->weather_odds);
}
static int set_threads(const char *value, Options *o, Controls *c) {
    (void)o, (void)c;
    int threads = atoi(value);
    if (threads >= 1) use_threads(threads);
    return threads >= 1;
}
static int set_fps(const char *value, Options *o, Controls *c) {
    (void)c;
    o->fps = atoi(value);
    return o->fps >= 1;
}
static int set_camera_lag(const char *value, Options *o, Controls *c) {
    (void)c;
    char *end;
    o->camera_lag = strtod(value, &end);
    return end != value && !*end && o->camera_lag >= 0;
}
static int set_seed(const char *value, Options *o, Controls *c) {
    (void)c;
    o->seed = (unsigned)strtoul(value, NULL, 10);
    return 1;
}
static int set_frames(const char *value, Options *o, Controls *c) {
    (void)c;
    o->frame_limit = atoi(value);
    return 1;
}
static int set_record(const char *value, Options *o, Controls *c) {
    (void)c;
    o->record = value;
    return *value != 0;
}
// The folder is kept here, with a "~" at its beginning written out as the
// user's home folder: the shell does that only on the command line.
static int set_save_folder(const char *value, Options *o, Controls *c) {
    (void)c;
    static char folder[PATH_ROOM];
    const char *home = getenv("HOME");
    int at_home = home && value[0] == '~' && (value[1] == '/' || !value[1]);
    int length = snprintf(folder, sizeof folder, "%s%s", at_home ? home : "", at_home ? value + 1 : value);
    o->save_folder = folder;
    return *value && length < (int)sizeof folder;
}
static int set_show(const char *value, Options *o, Controls *c) {
    (void)c;
    o->show = value;
    return *value != 0;
}
static int set_size(const char *value, Options *o, Controls *c) {
    (void)c;
    return sscanf(value, "%dx%d", &o->columns, &o->rows) == 2;
}
static int set_autonomy(const char *value, Options *o, Controls *c) {
    (void)o;
    return read_switch(value, &c->autonomy);
}
static int set_tour(const char *value, Options *o, Controls *c) {
    (void)o;
    return read_switch(value, &c->tour);
}
static int set_compact_title(const char *value, Options *o, Controls *c) {
    (void)c;
    return read_switch(value, &o->compact_title);
}
static int set_hide_title(const char *value, Options *o, Controls *c) {
    (void)c;
    return read_switch(value, &o->hide_title);
}
static int set_timing(const char *value, Options *o, Controls *c) {
    (void)c;
    return read_switch(value, &o->timing);
}

static const char *first_scene(void) { return SCENES[0]->key; }
static const char *first_weather(void) { return WEATHERS[0].key; }
static const char *usual_odds(void) { return DEFAULT_WEATHER_ODDS; }
static const char *off(void) { return NO; }
static const char *as_text(double number) {
    static char text[16];
    snprintf(text, sizeof(text), "%g", number);
    return text;
}
static const char *usual_threads(void) { return as_text(USUAL_THREADS); }
static const char *usual_fps(void) { return as_text(USUAL_FPS); }
static const char *usual_camera_lag(void) { return as_text(USUAL_CAMERA_LAG); }
static const char *usual_scene_seconds(void) { return as_text(SHUFFLE_SECONDS); }
static const char *usual_save_folder(void) { return USUAL_SAVE_FOLDER; }
static const char *scene_choice(int i) { return i < SCENE_COUNT ? SCENES[i]->key : NULL; }
static const char *weather_choice(int i) { return i < WEATHER_COUNT ? WEATHERS[i].key : NULL; }

static const Setting SETTINGS[] = {
    {"scene", "NAME", "the name of a scene, several with commas between, or \"random\"", 1, set_scene,
     first_scene, scene_choice,
     "place to drive through; several with commas between, as in seoul,paris,neon: go round those, a "
     "while in each, in an order set by --seed; or \"random\": go round all of them",
     NULL},
    {"scene-seconds", "N", "a number above 0", 1, set_scene_seconds, usual_scene_seconds, NULL,
     "going round several scenes, how long to stay in a place", NULL},
    {"weather", "NAME", "the name of a weather, or \"random\"", 1, set_weather, first_weather, weather_choice,
     "weather to drive in, or \"random\": it changes every 150 seconds", NULL},
    {"weather-odds", "C:R:S", "three whole numbers like 2:1:1, not all 0 and at most 32 together", 1,
     set_weather_odds, usual_odds, NULL,
     "with --weather random, how often it is clear, rains and snows: three whole numbers, at most 32 "
     "together. Where it never snows, snow falls as rain; where it never rains, the sky stays clear",
     NULL},
    {"autonomy", NULL, NULL, 1, set_autonomy, off, NULL,
     "show what the car sees and plans: its lane, detected cars (the one it reacts to in red) and its "
     "path in blue",
     NULL},
    {"tour", NULL, NULL, 1, set_tour, off, NULL,
     "let the camera film the drive by itself (for a screensaver)", NULL},
    {"compact-title", NULL, NULL, 1, set_compact_title, off, NULL, "letter the scene name at half the size",
     NULL},
    {"hide-title", NULL, NULL, 1, set_hide_title, off, NULL, "do not letter the scene name over the picture",
     NULL},
    {"threads", "N", "a whole number, 1 or above", 1, set_threads, usual_threads, NULL,
     "work on N threads at most, and never on more than the machine has processors. More finish a frame "
     "sooner but take more processor time together; the picture is the same",
     NULL},
    {"fps", "N", "a whole number, 1 or above", 1, set_fps, usual_fps, NULL,
     "draw N frames a second. Fewer take less of the processor and move less smoothly", NULL},
    {"camera-lag", "N", "a number of seconds, 0 or above", 1, set_camera_lag, usual_camera_lag, NULL,
     "the camera behind the car turns the way the car has turned N seconds late. Later, and bends swing "
     "the far background less and show more of the side of the car",
     NULL},
    {"save-folder", "DIR", "the name of a folder", 1, set_save_folder, usual_save_folder, NULL,
     "where pictures saved with \"s\" go, and a --record FILE named without a folder. It is made if it "
     "is missing",
     "the folder the program runs in"},
    {"seed", "N", "a number", 0, set_seed, NULL, NULL, "road to drive, as a number",
     "a new one each run; it is printed when the program ends"},
    {"frames", "N", "a number", 0, set_frames, NULL, NULL, "simulate N frames, print the last one and exit",
     NULL},
    {"size", "WxH", "a size like 120x40", 0, set_size, NULL, NULL, "size in characters", "the terminal size"},
    {"record", "FILE", "the name of a file", 0, set_record, NULL, NULL,
     "with --frames N: show nothing, and write all N frames to FILE as a recording that asciinema plays "
     "and its \"agg\" turns into a GIF. Every frame is in it, however long it takes to draw. Large "
     "pictures make large files",
     NULL},
    {"show", "FILE", "the name of a file", 0, set_show, NULL, NULL,
     "show a recording, or a picture saved with \"s\", on the terminal, which must be as large as it was "
     "made for; q closes it. Named without a folder, FILE is looked for in the --save-folder",
     NULL},
    {"timing", NULL, NULL, 0, set_timing, NULL, NULL, "report at the end how long a frame took to work out",
     NULL},
};
enum { SETTING_COUNT = sizeof(SETTINGS) / sizeof(SETTINGS[0]) };
_Static_assert(MOST_CHOICES == 32, "the most that weather-odds says it takes");
_Static_assert(WEATHER_SECONDS == 150, "how often weather says it changes");

static const Setting *find_setting(const char *name) {
    for (int i = 0; i < SETTING_COUNT; i++)
        if (!strcmp(SETTINGS[i].name, name)) return &SETTINGS[i];
    return NULL;
}

// A number that each of a list of things has, too many to be options: only
// the settings file holds them, as "name.member = number".
typedef struct {
    const char *name, *about, *needs;
    int (*count)(void);
    const char *(*member)(int i);
    double (*get)(int i);
    int (*set)(int i, double value); // returns whether `value` is one
} Table;

static int vehicle_count(void) { return VEHICLES; }
static const char *vehicle_key(int i) { return VEHICLE[i].key; }
static double get_share(int i) { return VEHICLE[i].share; }
static int set_share(int i, double value) {
    VEHICLE[i].share = value;
    return value >= 0;
}

static int scene_count(void) { return SCENE_COUNT; }
static const char *scene_key(int i) { return SCENES[i]->key; }
static int is_level(double value) { return value >= 0 && value <= LEVEL_MOST && value == (int)value; }
static double get_stars(int i) { return SCENES[i]->sky.stars; }
static int set_stars(int i, double value) {
    if (is_level(value)) SCENES[i]->sky.stars = (Level)value;
    return is_level(value);
}
static double get_fireworks(int i) { return SCENES[i]->sky.fireworks; }
static int set_fireworks(int i, double value) {
    if (is_level(value)) SCENES[i]->sky.fireworks = (Level)value;
    return is_level(value);
}

static const Table TABLES[] = {
    {"share", "how much of traffic is this kind of vehicle, as a part of all the shares",
     "a number, 0 or above", vehicle_count, vehicle_key, get_share, set_share},
    {"stars", "how bright the stars are over this scene: 0, for none, to 10",
     "a whole number from 0 to 10", scene_count, scene_key, get_stars, set_stars},
    {"fireworks", "how often fireworks go off over this scene: 0, for never, to 10",
     "a whole number from 0 to 10", scene_count, scene_key, get_fireworks, set_fireworks},
};
enum { TABLE_COUNT = sizeof(TABLES) / sizeof(TABLES[0]) };
_Static_assert(LEVEL_MOST == 10, "the most that stars and fireworks say they take");

// --- The settings file ------------------------------------------------------

enum { LINE_ROOM = 512, HELP_COLUMNS = 78 };

// Where the settings file is unless --config says: in the user's
// configuration folder. Returns whether there is such a folder.
static int usual_path(char *path) {
    const char *folder = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    if (folder && *folder) return snprintf(path, PATH_ROOM, "%s/juniper/juniper.conf", folder) < PATH_ROOM;
    if (home && *home) return snprintf(path, PATH_ROOM, "%s/.config/juniper/juniper.conf", home) < PATH_ROOM;
    return 0;
}

// Write to `path` a settings file that sets nothing: every setting with the
// value built in, each switched off by a "#". It is written under another
// name and then renamed, so that a file is never there half written.
// Without leave to write there, there is no file, and that is fine.
static void write_settings(const char *path) {
    char draft[PATH_ROOM + 32];
    make_folders(path);
    snprintf(draft, sizeof(draft), "%s.%ld", path, (long)getpid());
    FILE *out = fopen(draft, "w");
    if (!out) return;
    fprintf(out, "# Settings of juniper: what it does where its command line does not say.\n"
                 "# A line is \"name = value\". Each setting is here with the value that is\n"
                 "# built in, switched off by a \"#\": take that away to change it.\n"
                 "# juniper --help says what each is.\n\n");
    for (int i = 0; i < SETTING_COUNT; i++)
        if (SETTINGS[i].kept) fprintf(out, "# %s = %s\n", SETTINGS[i].name, SETTINGS[i].standard());
    for (int i = 0; i < TABLE_COUNT; i++) {
        fprintf(out, "\n# %s.NAME: %s.\n", TABLES[i].name, TABLES[i].about);
        for (int k = 0; k < TABLES[i].count(); k++)
            fprintf(out, "# %s.%s = %g\n", TABLES[i].name, TABLES[i].member(k), TABLES[i].get(k));
    }
    if (fclose(out) != 0 || rename(draft, path) != 0) remove(draft);
}

// What is wrong with a line of the settings file: `said` of what it `needs`,
// if that is what is wrong.
typedef struct { const char *said, *needs; } Wrong;
static const Wrong NOTHING = {NULL, NULL};

// Act on one line of the settings file, "name = value".
static Wrong set_from_file(const char *name, const char *value, Options *o, Controls *c) {
    const Setting *setting = find_setting(name);
    if (setting && !setting->kept) return (Wrong){"belongs on the command line", NULL};
    if (setting)
        return setting->set(value, o, c) ? NOTHING
                                         : (Wrong){"needs", setting->needs ? setting->needs : "yes or no"};
    const char *dot = strchr(name, '.');
    for (int i = 0; dot && i < TABLE_COUNT; i++) {
        const Table *table = &TABLES[i];
        if (strlen(table->name) != (size_t)(dot - name) || strncmp(table->name, name, dot - name)) continue;
        double number;
        char rest;
        for (int k = 0; k < table->count(); k++)
            if (!strcmp(table->member(k), dot + 1))
                return sscanf(value, "%lf%c", &number, &rest) == 1 && table->set(k, number)
                           ? NOTHING : (Wrong){"needs", table->needs};
        break;
    }
    return (Wrong){"is not a setting", NULL};
}

// The text of `from` up to `to`, without the blanks around it.
static char *trimmed(char *from, char *to) {
    while (from < to && strchr(" \t\r\n", *from)) from++;
    while (to > from && strchr(" \t\r\n", to[-1])) to--;
    *to = 0;
    return from;
}

// Read the settings file at `path`. Returns whether every line of it was
// understood; says on stderr which was not.
static int read_file(const char *path, const char *program, Options *o, Controls *c) {
    FILE *in = fopen(path, "r");
    if (!in) {
        fprintf(stderr, "%s: cannot read the settings file %s: %s\n", program, path, strerror(errno));
        return 0;
    }
    char line[LINE_ROOM];
    int good = 1;
    for (int n = 1; good && fgets(line, sizeof(line), in); n++) {
        char *end = line + strcspn(line, "#"), *equals = memchr(line, '=', end - line);
        char *name = trimmed(line, equals ? equals : end);
        if (!*name && !equals) continue; // a blank line or a comment
        Wrong wrong = equals ? set_from_file(name, trimmed(equals + 1, end), o, c)
                             : (Wrong){"is not \"name = value\"", NULL};
        if (!wrong.said) continue;
        fprintf(stderr, "%s: %s line %d: %s %s%s%s\n", program, path, n, name, wrong.said,
                wrong.needs ? " " : "", wrong.needs ? wrong.needs : "");
        good = 0;
    }
    fclose(in);
    return good;
}

// --- The command line -------------------------------------------------------

// One entry of the help: what it is about in a column of its own, and
// `text` beside it, broken between words into lines of HELP_COLUMNS.
static void help_entry(FILE *out, const char *label, const char *text) {
    enum { LEFT = 17 };
    int column = fprintf(out, "  %-*s", LEFT - 3, label);
    if (column >= LEFT) column += fprintf(out, " "); // a long one still stands apart from its text
    while (*text) {
        int word = (int)strcspn(text, " ");
        if (column + 1 + word > HELP_COLUMNS) column = fprintf(out, "\n%*s", LEFT - 1, "") - 1;
        column += fprintf(out, " %.*s", word, text);
        text += word + strspn(text + word, " ");
    }
    fprintf(out, "\n");
}

// The help's entry of a setting: what it is for, the names its value may
// be, and what holds without it.
static void help_setting(FILE *out, const Setting *s) {
    char label[40], text[1200];
    snprintf(label, sizeof label, "--%s%s%s", s->name, s->value ? " " : "", s->value ? s->value : "");
    int used = snprintf(text, sizeof text, "%s", s->about);
    const char *otherwise = s->otherwise ? s->otherwise : s->value && s->standard ? s->standard() : NULL;
    if (otherwise) used += snprintf(text + used, sizeof text - (size_t)used, " (default: %s)", otherwise);
    for (int i = 0; s->choice && s->choice(i); i++)
        used += snprintf(text + used, sizeof text - (size_t)used, "%s %s", i ? "" : ":", s->choice(i));
    help_entry(out, label, text);
}

static void print_help(FILE *out, const char *program) {
    char path[PATH_ROOM];
    if (!usual_path(path)) strcpy(path, "~/.config/juniper/juniper.conf");
    fprintf(out,
            "Usage: %s [options]\n"
            "\n"
            "A Model Y \"Juniper\" drives itself down an endless, randomly generated\n"
            "road at night, drawn in the terminal as colored text. Needs a terminal\n"
            "with 24-bit color.\n"
            "\n"
            "Options:\n",
            program);
    for (int i = 0; i < SETTING_COUNT; i++) help_setting(out, &SETTINGS[i]);
    help_entry(out, "--config FILE", "read the settings from FILE, which must be there");
    help_entry(out, "-h, --help", "show this help");
    fprintf(out,
            "\n"
            "Settings file:\n"
            "  What the command line does not say is taken from the settings file,\n"
            "  and what that does not say is as built in. The file is\n"
            "    %s\n"
            "  and is written there, with every line switched off by a \"#\", when\n"
            "  it is missing. A line is \"name = value\":\n"
            "    scene = seoul          an option above, without its \"--\"\n"
            "    tour = yes             an option that takes no value: yes or no\n"
            "  It may hold\n   ",
            path);
    for (int i = 0; i < SETTING_COUNT; i++)
        if (SETTINGS[i].kept) fprintf(out, " %s", SETTINGS[i].name);
    fprintf(out, ",\n  and what has no option:\n");
    for (int i = 0; i < TABLE_COUNT; i++) {
        fprintf(out, "    %s.NAME = N\n      %s.\n", TABLES[i].name, TABLES[i].about);
        int column = fprintf(out, "      NAME:");
        for (int k = 0; k < TABLES[i].count(); k++) {
            const char *member = TABLES[i].member(k);
            if (column + 1 + (int)strlen(member) > HELP_COLUMNS) column = fprintf(out, "\n           ") - 1;
            column += fprintf(out, " %s", member);
        }
        fprintf(out, "\n");
    }
    fprintf(out, "\nKeys and mouse:\n");
    for (int i = 0; i < key_count(); i++) help_entry(out, key_name(i), key_about(i));
}

static const char *CONFIG = "--config";

int read_settings(int argc, char **argv, Options *o, Controls *c) {
    read_odds(DEFAULT_WEATHER_ODDS, o->weather_odds);
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            print_help(stdout, argv[0]);
            return 0;
        }
    // The file first, so that the command line has the last word.
    char usual[PATH_ROOM];
    const char *path = NULL;
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], CONFIG)) path = argv[i + 1];
    if (!path && usual_path(usual)) {
        if (access(usual, F_OK) != 0) write_settings(usual);
        if (access(usual, F_OK) == 0) path = usual;
    }
    if (path && !read_file(path, argv[0], o, c)) return 1;

    for (int i = 1; i < argc; i++) {
        const Setting *setting = strncmp(argv[i], "--", 2) ? NULL : find_setting(argv[i] + 2);
        int takes_value = !strcmp(argv[i], CONFIG) || (setting && setting->value);
        if ((!setting && strcmp(argv[i], CONFIG)) || (takes_value && i + 1 >= argc)) {
            fprintf(stderr, "%s: bad option '%s'; see %s --help\n", argv[0], argv[i], argv[0]);
            return 1;
        }
        const char *value = takes_value ? argv[++i] : YES;
        if (setting && !setting->set(value, o, c)) {
            fprintf(stderr, "%s: --%s needs %s, not '%s'; see %s --help\n", argv[0], setting->name,
                    setting->needs, value, argv[0]);
            return 1;
        }
    }
    return -1;
}
