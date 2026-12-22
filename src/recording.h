#ifndef RECORDING_H
#define RECORDING_H

#include <stdio.h>

// A recording of what the program writes to the terminal, in the format of
// asciinema (asciicast v2): a line that says how large the terminal is, then
// a line for each frame with its time and what was written. asciinema plays
// such a file, and its "agg" turns it into a GIF.

// Begin a recording in the file `path` of a terminal of `columns` by `rows`.
// The folders it is in are made if they are missing. Returns NULL if the
// file cannot be written.
FILE *start_recording(const char *path, int columns, int rows);

// Add what was `written`, `length` bytes of it, `seconds` into the recording.
void record_frame(FILE *recording, double seconds, const char *written, size_t length);

// End the recording. Returns whether all of it reached the file.
int end_recording(FILE *recording);

// Open the recording in the file `path` to read it: `columns` and `rows`
// become the size of the terminal it is of. Returns NULL if there is no such
// file, with errno saying why, or if it is not a recording, with errno 0.
FILE *open_recording(const char *path, int *columns, int *rows);

// Read the next frame of a recording: when it is to be shown, in `seconds`
// from the beginning, and what was written then, `length` bytes in `written`,
// which is made larger as needed and is the caller's to free. Returns 0 at
// the end of the recording.
int next_frame(FILE *recording, double *seconds, char **written, size_t *length);

#endif
