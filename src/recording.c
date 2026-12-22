// A recording of the terminal. See recording.h.

#include "recording.h"

#include "files.h"

FILE *start_recording(const char *path, int columns, int rows) {
    make_folders(path);
    FILE *recording = fopen(path, "w");
    if (!recording) return NULL;
    // The picture is drawn for a black terminal, and without a cursor on it.
    fprintf(recording,
            "{\"version\": 2, \"width\": %d, \"height\": %d, \"theme\": {\"fg\": \"#d0d0d0\", "
            "\"bg\": \"#000000\", \"palette\": \"#000000:#cd0000:#00cd00:#cdcd00:#0000ee:#cd00cd:"
            "#00cdcd:#e5e5e5:#7f7f7f:#ff0000:#00ff00:#ffff00:#5c5cff:#ff00ff:#00ffff:#ffffff\"}}\n",
            columns, rows);
    record_frame(recording, 0, "\x1b[?25l", 6);
    return recording;
}

// A frame is the text of a JSON string: what JSON keeps for itself is escaped.
void record_frame(FILE *recording, double seconds, const char *written, size_t length) {
    fprintf(recording, "[%.6f, \"o\", \"", seconds);
    for (size_t i = 0; i < length; i++) {
        unsigned char byte = (unsigned char)written[i];
        if (byte == '"' || byte == '\\') fprintf(recording, "\\%c", byte);
        else if (byte < 0x20) fprintf(recording, "\\u%04x", byte);
        else putc(byte, recording);
    }
    fputs("\"]\n", recording);
}

int end_recording(FILE *recording) {
    int failed = ferror(recording);
    return !fclose(recording) && !failed;
}
