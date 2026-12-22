// The picture as text: kept areas are passed over, not drawn, and the text
// is the same every time, whichever thread takes which rows.
//
// Build and run with `make test`.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/text.h"

enum { COLUMNS = 80, ROWS = 40 };

// A picture with a pattern in it, so that neighboring cells differ.
static Light pattern(const void *picture, int x, int y) {
    (void)picture;
    double level = ((x * 7 + y * 13) % 17) / 16.0;
    return (Light){level, 0.5 * level, 1 - level};
}

// The characters that draw the picture: the text without its escape sequences.
static int drawn_cells(const char *text, size_t length) {
    int cells = 0;
    for (size_t i = 0; i < length; i++) {
        if (text[i] == '\x1b') {
            while (!(text[i] >= '@' && text[i] <= '~' && text[i] != '[')) i++;
        } else if (text[i] != '\r' && text[i] != '\n') {
            cells++;
        }
    }
    return cells;
}

static int failures = 0;
static void expect(int ok, const char *what) {
    if (ok) return;
    failures++;
    printf("FAIL %s\n", what);
}

int main(void) {
    size_t room = (size_t)COLUMNS * ROWS * CELL_BYTES + 16;
    char *whole = malloc(room), *again = malloc(room), *part = malloc(room);
    size_t whole_length = picture_to_text(NULL, pattern, COLUMNS, ROWS, NULL, 0, whole);
    expect(drawn_cells(whole, whole_length) == COLUMNS * ROWS, "every cell of the picture is drawn");
    for (int run = 0; run < 50; run++) {
        size_t length = picture_to_text(NULL, pattern, COLUMNS, ROWS, NULL, 0, again);
        expect(length == whole_length && !memcmp(whole, again, length), "the text is the same every time");
    }

    // Two kept areas: one inside the picture, one that runs to the end of its rows.
    Area kept[] = {{3, 10, 4, 25}, {20, 61, 2, 20}};
    size_t part_length = picture_to_text(NULL, pattern, COLUMNS, ROWS, kept, 2, part);
    part[part_length] = 0;
    expect(drawn_cells(part, part_length) == COLUMNS * ROWS - 4 * 25 - 2 * 20,
           "the cells of the kept areas are not drawn");
    expect(strstr(part, "\x1b[25C") != NULL, "the cursor passes over a kept area inside a row");
    expect(strstr(part, "\x1b[20C") == NULL, "nothing passes over a kept area at the end of a row");

    printf(failures ? "text: %d checks failed\n" : "text: all checks passed\n", failures);
    free(whole), free(again), free(part);
    return failures != 0;
}
