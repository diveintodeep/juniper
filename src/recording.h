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

#endif
