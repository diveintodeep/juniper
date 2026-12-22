// The settings: what is built in, then the settings file, then the command
// line, each overriding the one before; a file that is missing is written;
// a line that is wrong stops the program.
//
// Build and run with `make test`. It works in a folder of its own under
// the system's temporary folder and leaves nothing behind.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/parallel.h"
#include "../src/scenery.h"
#include "../src/settings.h"
#include "../src/vehicles.h"

static int failures = 0;
static void expect(int ok, const char *what) {
    if (!ok) printf("FAIL %s\n", what), failures++;
}

static char folder[256], path[512];

static void write_file(const char *text) {
    FILE *out = fopen(path, "w");
    fputs(text, out);
    fclose(out);
}

// Read the settings as the program does, with `more` after its name on the
// command line. Returns what read_settings() does.
static int run(Options *o, Controls *c, const char *more[], int count) {
    char *argv[16] = {"juniper"};
    for (int i = 0; i < count; i++) argv[1 + i] = (char *)more[i];
    *o = (Options){.scene_seconds = SHUFFLE_SECONDS, .fps = USUAL_FPS};
    *c = (Controls){0};
    return read_settings(1 + count, argv, o, c);
}

int main(void) {
    snprintf(folder, sizeof(folder), "/tmp/juniper-settings-test-%ld", (long)getpid());
    snprintf(path, sizeof(path), "%s/juniper/juniper.conf", folder);
    setenv("XDG_CONFIG_HOME", folder, 1);
    if (!freopen("/dev/null", "w", stderr)) return 1; // the wrong lines below are meant to be wrong
    Options o;
    Controls c;

    // A file that is missing is written, and sets nothing.
    expect(run(&o, &c, NULL, 0) == -1, "runs without a settings file");
    expect(access(path, R_OK) == 0, "the missing settings file is written");
    expect(c.scene == 0 && !c.tour && !c.shuffle && o.scene_seconds == SHUFFLE_SECONDS,
           "the written file changes nothing");

    // With every "# " taken off, the written file still reads: each value
    // it shows as built in is one the setting takes.
    char line[512], all[16384] = "";
    FILE *in = fopen(path, "r");
    while (fgets(line, sizeof(line), in)) { // a setting is "# name = value", its name one word
        const char *equals = strstr(line, " = ");
        if (!strncmp(line, "# ", 2) && equals && !memchr(line + 2, ' ', equals - line - 2))
            strcat(all, line + 2);
    }
    expect(strstr(all, "scene = ") && strstr(all, "share.truck = ") && strstr(all, "stars.seoul = "),
           "the written file shows the settings");
    fclose(in);
    double truck = VEHICLE[3].share;
    int stars = SCENES[find_scene("seoul")]->sky.stars;
    write_file(all);
    expect(run(&o, &c, NULL, 0) == -1, "the written file reads with every line switched on");
    expect(c.scene == 0 && !c.tour && VEHICLE[3].share == truck &&
               SCENES[find_scene("seoul")]->sky.stars == stars,
           "and what it sets is what is built in");

    // The file overrides what is built in; the command line overrides the file.
    write_file("scene = seoul\ntour=yes   # a comment\n\n# autonomy = yes\nscene-seconds = 45\n"
               "stars.seoul = 7\nshare.truck = 0.5\n");
    expect(run(&o, &c, NULL, 0) == -1, "reads a settings file");
    expect(c.scene == find_scene("seoul") && c.tour && !c.autonomy && o.scene_seconds == 45,
           "the file sets what it says and nothing else");
    expect(SCENES[find_scene("seoul")]->sky.stars == 7 && VEHICLE[3].share == 0.5,
           "the file sets what has no option");
    const char *over[] = {"--scene", "tokyo", "--autonomy"};
    expect(run(&o, &c, over, 3) == -1 && c.scene == find_scene("tokyo") && c.autonomy && c.tour,
           "the command line overrides the file and leaves the rest of it");
    const char *threads[] = {"--threads", "3"}, *no_threads[] = {"--threads", "0"};
    expect(run(&o, &c, threads, 2) == -1 && threads_used() <= 3, "--threads limits the threads");
    expect(run(&o, &c, no_threads, 2) == 1, "--threads takes no fewer than 1");
    use_threads(USUAL_THREADS);
    const char *fps[] = {"--fps", "24"}, *no_fps[] = {"--fps", "0"};
    expect(run(&o, &c, NULL, 0) == -1 && o.fps == USUAL_FPS, "30 frames a second unless told otherwise");
    expect(run(&o, &c, fps, 2) == -1 && o.fps == 24, "--fps sets the frames a second");
    expect(run(&o, &c, no_fps, 2) == 1, "--fps takes no fewer than 1");
    write_file("fps = 20\n");
    expect(run(&o, &c, NULL, 0) == -1 && o.fps == 20, "the file sets the frames a second");
    const char *lag[] = {"--camera-lag", "2.5"}, *no_lag[] = {"--camera-lag", "-1"};
    expect(run(&o, &c, lag, 2) == -1 && o.camera_lag == 2.5, "--camera-lag sets how late the camera turns");
    expect(run(&o, &c, no_lag, 2) == 1, "--camera-lag takes no less than 0");
    write_file("camera-lag = 4\n");
    expect(run(&o, &c, NULL, 0) == -1 && o.camera_lag == 4, "the file sets how late the camera turns");
    const char *hide[] = {"--hide-title"};
    expect(run(&o, &c, NULL, 0) == -1 && !o.hide_title, "the scene name is shown unless told otherwise");
    expect(run(&o, &c, hide, 1) == -1 && o.hide_title, "--hide-title hides the scene name");
    write_file("hide-title = yes\n");
    expect(run(&o, &c, NULL, 0) == -1 && o.hide_title, "the file hides the scene name");
    const char *record[] = {"--record", "drive.cast"};
    expect(run(&o, &c, NULL, 0) == -1 && !o.record, "nothing is recorded unless told otherwise");
    expect(run(&o, &c, record, 2) == -1 && o.record && !strcmp(o.record, "drive.cast"),
           "--record names the file to record in");
    write_file("record = drive.cast\n");
    expect(run(&o, &c, NULL, 0) == 1, "the file cannot ask for a recording");
    write_file("");
    const char *save[] = {"--save-folder", "/tmp/drives"};
    expect(run(&o, &c, save, 2) == -1 && !strcmp(o.save_folder, "/tmp/drives"), "--save-folder names the folder");
    write_file("save-folder = ~/drives\n");
    char at_home[700];
    snprintf(at_home, sizeof(at_home), "%s/drives", getenv("HOME"));
    expect(run(&o, &c, NULL, 0) == -1 && !strcmp(o.save_folder, at_home),
           "the file names the folder, a ~ standing for the home folder");
    write_file("");
    const char *show[] = {"--show", "drive.cast"};
    expect(run(&o, &c, show, 2) == -1 && o.show && !strcmp(o.show, "drive.cast"), "--show names the recording to show");
    const char *random[] = {"--scene", "random"};
    expect(run(&o, &c, random, 2) == -1 && c.shuffle, "a random scene on the command line");

    // --config names another file, which must be there.
    char other[600];
    snprintf(other, sizeof(other), "%s/other.conf", folder);
    const char *named[] = {"--config", other};
    expect(run(&o, &c, named, 2) == 1, "a named settings file that is missing stops the program");
    const char *none[] = {"--config", "/dev/null"};
    expect(run(&o, &c, none, 2) == -1 && c.scene == 0 && !c.tour, "an empty named file sets nothing");

    // A line that is wrong stops the program.
    const char *wrong[] = {"scene = atlantis\n", "frames = 3\n",        "colour = red\n",
                           "tour = maybe\n",     "just words\n",        "stars.seoul = 11\n",
                           "stars.seoul = 2.5\n", "stars.atlantis = 3\n", "share.truck = -1\n",
                           "scene-seconds = 0\n", "weather-odds = 0:0:0\n"};
    for (size_t i = 0; i < sizeof(wrong) / sizeof(wrong[0]); i++) {
        write_file(wrong[i]);
        expect(run(&o, &c, NULL, 0) == 1, wrong[i]);
    }
    const char *bad[] = {"--bogus"}, *short_of[] = {"--scene"}, *unknown[] = {"--scene", "mars"};
    expect(run(&o, &c, bad, 1) == 1, "an option that is not one");
    expect(run(&o, &c, short_of, 1) == 1, "an option without its value");
    expect(run(&o, &c, unknown, 2) == 1, "an option with a value it does not take");

    // Several scenes to go round.
    write_file("");
    const char *some[] = {"--scene", "seoul,paris,neon"};
    expect(run(&o, &c, some, 2) == -1 && c.shuffle && o.stops == 3 && o.route[0] == find_scene("seoul") &&
               o.route[1] == find_scene("paris") && o.route[2] == find_scene("neon"),
           "several scenes on the command line are gone round, and no others");
    const char *one[] = {"--scene", "paris"};
    expect(run(&o, &c, one, 2) == -1 && !c.shuffle && o.stops == 1 && c.scene == find_scene("paris"),
           "one scene is stayed in");
    const char *every[] = {"--scene", "random"};
    expect(run(&o, &c, every, 2) == -1 && c.shuffle && o.stops == SCENE_COUNT, "random goes round every scene");
    const char *bad_lists[] = {"seoul,atlantis", "seoul,", ",seoul", "seoul,,paris"};
    for (int i = 0; i < 4; i++) {
        const char *bad[] = {"--scene", bad_lists[i]};
        expect(run(&o, &c, bad, 2) == 1, bad_lists[i]);
    }
    write_file("scene = tokyo,rome\n");
    expect(run(&o, &c, NULL, 0) == -1 && c.shuffle && o.stops == 2 && o.route[1] == find_scene("rome"),
           "the file names several scenes");

    remove(path);
    snprintf(line, sizeof(line), "%s/juniper", folder);
    rmdir(line);
    rmdir(folder);
    printf(failures ? "settings: %d checks FAILED\n" : "settings: all checks passed\n", failures);
    return failures != 0;
}
