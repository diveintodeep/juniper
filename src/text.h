// Turning a picture into text for a terminal, and lettering large on it.
#ifndef JUNIPER_TEXT_H
#define JUNIPER_TEXT_H

#include <stddef.h>
#include <stdio.h>

// A character cell is drawn from SUPERSAMPLE by SUPERSAMPLE samples of the
// picture, and takes at most CELL_BYTES of text: a change of color and a
// character.
enum { SUPERSAMPLE = 2, CELL_BYTES = 24 };

// Light before the eye or a screen has adapted to it: 0 is black, and there
// is no upper end.
typedef struct { double r, g, b; } Light;

// The light of sample (x, y) of `picture`. It is called from several threads
// at once.
typedef Light (*SampleFn)(const void *picture, int x, int y);

// A rectangle of cells on the screen; rows and columns count from 1.
typedef struct { int top, left, rows, columns; } Area;

// Turn `picture`, of `columns` by `rows` cells, into ANSI text that draws
// it from the top left corner of the screen. The cells of the `kept` areas
// are left as they are on the screen, for what is written there afterwards:
// drawn over, it would show the picture for a moment in every frame, and
// flicker. `out` holds CELL_BYTES for every cell and 16 more. Returns the
// number of bytes written.
size_t picture_to_text(const void *picture, SampleFn sample, int columns, int rows,
                       const Area *kept, int kept_count, char *out);

// How large letters are drawn out of cells.
typedef struct {
    const char *shade;  // character of the drop shadow, or NULL for none
    int slant;          // cells each row leans to the right of the row below
    int rainbow;        // color each letter differently instead of top to bottom
    unsigned char top[3], bottom[3], shadow[3]; // RGB of the letters and the shadow
} Lettering;

// Lettering is measured in half cells: a dot of the 5x5 characters is
// `size` half cells wide and tall, so 1 packs 2x2 dots into a cell and 2
// gives every dot a cell of its own. These give the cells `text` takes
// across, and the rows of any text.
int lettering_cells(const char *text, const Lettering *style, int size);
int lettering_rows(int size);

// Letter `text` in `style` with its top left corner at (`top`, `left`), on
// a cleared panel one cell larger all around. The drop shadow needs dots of
// at least a cell. Capital letters, digits and . , : + - / ( ) can be shown.
// It is written to `out`.
void letter(FILE *out, const char *text, const Lettering *style, int top, int left, int size);

// The cells that letter() writes: the panel.
Area lettering_area(const char *text, const Lettering *style, int top, int left, int size);

#endif
