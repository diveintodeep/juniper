// A recording of the terminal. See recording.h.

#include "recording.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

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

FILE *open_recording(const char *path, int *columns, int *rows) {
    FILE *recording = fopen(path, "r");
    if (!recording) return NULL;
    char head[1024] = "";
    const char *width = NULL, *height = NULL;
    if (fgets(head, sizeof head, recording)) width = strstr(head, "\"width\":"), height = strstr(head, "\"height\":");
    if (width && height && sscanf(width + 8, "%d", columns) == 1 && sscanf(height + 9, "%d", rows) == 1)
        return recording;
    fclose(recording);
    errno = 0;
    return NULL;
}

// Write the character with the code `code` to `out` as UTF-8. Returns where
// to go on writing.
static char *put_character(char *out, unsigned code) {
    if (code < 0x80) {
        *out++ = (char)code;
    } else if (code < 0x800) {
        *out++ = (char)(0xC0 | code >> 6);
        *out++ = (char)(0x80 | (code & 0x3F));
    } else {
        *out++ = (char)(0xE0 | code >> 12);
        *out++ = (char)(0x80 | (code >> 6 & 0x3F));
        *out++ = (char)(0x80 | (code & 0x3F));
    }
    return out;
}

// What follows the `mark` that `text` goes on with, spaces aside, or NULL if
// it goes on with something else.
static const char *after(const char *text, char mark) {
    text += strspn(text, " ");
    return *text == mark ? text + 1 + strspn(text + 1, " ") : NULL;
}

// A frame is a line: [seconds, "o", "what was written"]. Lines that say
// something else, as what was typed, are passed over. What was written is
// the text of a JSON string, never longer than the line it is in.
int next_frame(FILE *recording, double *seconds, char **written, size_t *length) {
    static const char ESCAPED[] = "\"\"\\\\//b\bf\fn\nr\rt\t"; // each character after a backslash, and what it stands for
    char *line = NULL;
    size_t room = 0;
    ssize_t read;
    int found = 0;
    while (!found && (read = getline(&line, &room, recording)) > 0) {
        char *at;
        *seconds = strtod(line + 1, &at);
        const char *kind = line[0] == '[' ? after(at, ',') : NULL;
        const char *text = kind && !strncmp(kind, "\"o\"", 3) ? after(kind + 3, ',') : NULL;
        if (!text || *text != '"') continue;
        char *bigger = realloc(*written, (size_t)read + 1);
        if (!bigger) break;
        char *out = *written = bigger;
        for (text++; *text && *text != '"'; text++) {
            const char *stands = *text == '\\' ? strchr(ESCAPED, text[1]) : NULL;
            if (*text != '\\') {
                *out++ = *text;
            } else if (text[1] == 'u') {
                unsigned code = 0;
                sscanf(text + 2, "%4x", &code);
                out = put_character(out, code);
                text += 5;
            } else if (stands && (stands - ESCAPED) % 2 == 0) {
                *out++ = stands[1];
                text++;
            }
        }
        *length = (size_t)(out - *written);
        found = 1;
    }
    free(line);
    return found;
}
