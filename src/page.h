// A frame as it goes to the terminal: the picture as text, and what is
// written over it.
#ifndef JUNIPER_PAGE_H
#define JUNIPER_PAGE_H

#include <stddef.h>
#include <stdio.h>

#include "camera.h"
#include "controls.h"
#include "picture.h"
#include "text.h"

// A line of text over the picture: lettered large in `style` at `size`, or
// with size 0 plain, its first `bold` characters standing out.
enum { READOUT_LENGTH = 240, MOST_LABELS = 4 };
typedef struct {
    char text[2 * READOUT_LENGTH];
    const Lettering *style;
    int size, bold;
    int top, left;
} Label;

typedef struct {
    int columns, rows;
    char *text;    // the picture; the room for it is the caller's
    size_t length; // of `text`
    Label over[MOST_LABELS];
    int count; // of `over`
} Page;

// Put on the page what is written over the picture, in place of what was:
// the place's name and the readouts of the drive.
void write_labels(Page *page, const Subject *s, const Controls *c, const Options *o);

// Add `text` to that as a line at the foot of the page.
void add_foot(Page *page, const char *text);

// Turn the picture into the page's text, leaving out the cells that what is
// written over it takes.
void set_picture(Page *page, const Picture *p);

// Write the page to `out`.
void put_page(FILE *out, const Page *page);

#endif
