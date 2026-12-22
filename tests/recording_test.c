// A recording read back is what was written, and recordings written by
// other programs, which space their lines otherwise, are read too.
//
// Build and run with `make test`.

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/recording.h"

static int failures = 0;
static void expect(int ok, const char *what) {
    if (!ok) printf("FAIL %s\n", what), failures++;
}

int main(void) {
    char folder[] = "/tmp/juniper-recording-XXXXXX", path[128];
    if (!mkdtemp(folder)) return 1;
    snprintf(path, sizeof path, "%s/new/drive.cast", folder);

    // Every byte that a frame may hold: what JSON keeps for itself, control
    // characters, and characters of more than one byte.
    char first[300];
    size_t first_length = 0;
    for (int byte = 1; byte < 128; byte++) first[first_length++] = (char)byte;
    first_length += (size_t)sprintf(first + first_length, "\x1b[38;2;1;2;3m▘█é\"\\\\\"");
    const char *second = "\x1b[H second \r\n";

    FILE *recording = start_recording(path, 123, 45);
    expect(recording != NULL, "a recording begins, in a folder that is made for it");
    if (!recording) return 1;
    record_frame(recording, 0.25, first, first_length);
    record_frame(recording, 1.5, second, strlen(second));
    expect(end_recording(recording), "a recording ends whole");

    int columns = 0, rows = 0;
    recording = open_recording(path, &columns, &rows);
    expect(recording && columns == 123 && rows == 45, "a recording says how large its terminal is");
    double seconds = -1;
    char *written = NULL;
    size_t length = 0;
    // The recording begins by hiding the cursor.
    expect(next_frame(recording, &seconds, &written, &length) && seconds == 0, "the cursor is hidden first");
    expect(next_frame(recording, &seconds, &written, &length) && seconds == 0.25 && length == first_length &&
               !memcmp(written, first, length),
           "a frame is read back as it was written, byte for byte");
    expect(next_frame(recording, &seconds, &written, &length) && seconds == 1.5 && length == strlen(second) &&
               !memcmp(written, second, length),
           "the next frame follows, with its time");
    expect(!next_frame(recording, &seconds, &written, &length), "the recording ends after its last frame");
    fclose(recording);

    // As other programs write it: no spaces, other kinds of line among the
    // frames, every escape of JSON.
    FILE *other = fopen(path, "w");
    fputs("{\"version\":2,\"height\":24,\"width\":80}\n"
          "[0.5,\"o\",\"a\\u001b[0mb\\n\\t\\/\\u00e9\"]\n"
          "[0.75,\"i\",\"typed\"]\n"
          "[ 1.25 , \"o\" , \"c\" ]\n",
          other);
    fclose(other);
    recording = open_recording(path, &columns, &rows);
    expect(recording && columns == 80 && rows == 24, "the size is read wherever it stands in the first line");
    const char *spaced = "a\x1b[0mb\n\t/é";
    expect(recording && next_frame(recording, &seconds, &written, &length) && seconds == 0.5 &&
               length == strlen(spaced) && !memcmp(written, spaced, length),
           "a frame written without spaces is read, with every escape");
    expect(recording && next_frame(recording, &seconds, &written, &length) && seconds == 1.25 && length == 1 &&
               written[0] == 'c',
           "what was typed is passed over, and a frame written with more spaces is read");
    if (recording) fclose(recording);
    free(written);

    // What is no recording.
    other = fopen(path, "w");
    fputs("just words\n", other);
    fclose(other);
    errno = 5;
    expect(!open_recording(path, &columns, &rows) && errno == 0, "a file that is no recording is refused");
    remove(path);
    expect(!open_recording(path, &columns, &rows) && errno == ENOENT, "a missing file is refused, and says why");

    snprintf(path, sizeof path, "%s/new", folder);
    rmdir(path);
    rmdir(folder);
    printf(failures ? "recording: %d checks FAILED\n" : "recording: all checks passed\n", failures);
    return failures != 0;
}
