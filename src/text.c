// Turning a picture into text for a terminal, and lettering large on it.
// See text.h.

#include "text.h"

#include <ctype.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "parallel.h"

// --- Picture to text ----------------------------------------------------------

static const double EXPOSURE = 1.6;
static const double BLACK_LEVEL = 0.09; // screen brightness drawn as empty space
enum { COLOR_STEPS = 32 }; // levels of each color channel
// Characters from the lightest to the densest, for cells of even brightness.
static const char RAMP[] =
    " .'`^,:;Il!i><~+_-?][}{1)(|/tfjrxnuvczXYUJCLQ0OZmwqpdbkhao*#MW&8%B@$";

// How much ink each printable character puts in each quarter of its cell
// (top left, top right, bottom left, bottom right); 1 is the average over
// the densest character. `make glyphs` measures them again from a font.
typedef struct { char ch; float ink[4]; } Glyph;
static const Glyph GLYPHS[] = {
#include "glyphs.inc"
};
enum { GLYPH_COUNT = sizeof(GLYPHS) / sizeof(GLYPHS[0]), RAMP_STEPS = sizeof(RAMP) - 1 };

// Finding the character whose ink lies most like four wanted amounts takes
// a search through all of them, so it is done once for every combination of
// INK_LEVELS amounts and looked up after that.
enum { INK_LEVELS = 16 };
static const double FULL_INK = 1.05; // the most a quarter is asked for

typedef struct {
    char nearest[INK_LEVELS][INK_LEVELS][INK_LEVELS][INK_LEVELS];
    // Level of ink that stands for each step of brightness: what the
    // characters of RAMP carry on average, so that a cell of even brightness
    // is as dense as ever.
    unsigned char level[RAMP_STEPS];
} GlyphChoice;

static char nearest_glyph(const double wanted[4]) {
    int best = 0;
    double least = 1e9;
    for (int g = 0; g < GLYPH_COUNT; g++) {
        double off = 0;
        for (int q = 0; q < 4; q++) {
            double d = GLYPHS[g].ink[q] - wanted[q];
            off += d * d;
        }
        if (off < least) {
            least = off;
            best = g;
        }
    }
    return GLYPHS[best].ch;
}

static const GlyphChoice *glyph_choice(void) {
    static GlyphChoice choice;
    static int ready = 0;
    if (ready) return &choice;
    double step = FULL_INK / (INK_LEVELS - 1), ink = 0;
    for (int i = 1; i < RAMP_STEPS; i++) {
        const float *q = GLYPHS[RAMP[i] - ' '].ink;
        ink = fmax(ink, (q[0] + q[1] + q[2] + q[3]) / 4); // never lighter than the step before
        choice.level[i] = (unsigned char)(fmin(ink, FULL_INK) / step + 0.5);
    }
    for (int n = 0; n < INK_LEVELS * INK_LEVELS * INK_LEVELS * INK_LEVELS; n++) {
        int l[4] = {n % INK_LEVELS, n / INK_LEVELS % INK_LEVELS,
                    n / (INK_LEVELS * INK_LEVELS) % INK_LEVELS,
                    n / (INK_LEVELS * INK_LEVELS * INK_LEVELS)};
        double wanted[4] = {l[0] * step, l[1] * step, l[2] * step, l[3] * step};
        choice.nearest[l[0]][l[1]][l[2]][l[3]] = nearest_glyph(wanted);
    }
    ready = 1;
    return &choice;
}

// The character whose ink lies most like the brightness of the four samples
// of a cell (0 to 1 each, ordered as in Glyph): it draws the shape inside
// the cell, an edge or a slope, and not only how bright the cell is.
static char glyph_for(const double brightness[4]) {
    const GlyphChoice *choice = glyph_choice();
    int l[4];
    for (int q = 0; q < 4; q++) l[q] = choice->level[(int)(brightness[q] * (RAMP_STEPS - 1) + 0.5)];
    return choice->nearest[l[0]][l[1]][l[2]][l[3]];
}

// What a screen shows of light `v`.
static double tone(double v) { return 1 - exp(-EXPOSURE * v); }

static double luminance(double r, double g, double b) { return 0.3 * r + 0.55 * g + 0.15 * b; }

// Brightness as the screen shows it, 0 to 1, for a toned luminance.
static double screen_brightness(double lum) {
    return fmax(0, lum - BLACK_LEVEL) / (1 - BLACK_LEVEL);
}

// One of COLOR_STEPS levels of a color channel, as 0 to 255. A terminal
// draws a run of cells of one color at once, and every change of color
// costs it time, so near colors are made the same.
static int color_level(double v) {
    return (int)(v * (COLOR_STEPS - 1) + 0.5) * 255 / (COLOR_STEPS - 1);
}

// A cell: its character, and above that its color unless it is a space.
static unsigned cell_of(char ch, int color) { return ch == ' ' ? ' ' : (unsigned)color << 8 | (unsigned char)ch; }

// The cell that draws the samples of `picture` at (`col`, `row`).
static unsigned cell_at(const void *picture, SampleFn sample, int col, int row) {
    Light sum = {0, 0, 0};
    double quarter[SUPERSAMPLE * SUPERSAMPLE];
    for (int sy = 0; sy < SUPERSAMPLE; sy++)
        for (int sx = 0; sx < SUPERSAMPLE; sx++) {
            Light c = sample(picture, col * SUPERSAMPLE + sx, row * SUPERSAMPLE + sy);
            quarter[sy * SUPERSAMPLE + sx] = screen_brightness(tone(luminance(c.r, c.g, c.b)));
            sum = (Light){sum.r + c.r, sum.g + c.g, sum.b + c.b};
        }
    double share = 1.0 / (SUPERSAMPLE * SUPERSAMPLE);
    double r = tone(sum.r * share), g = tone(sum.g * share), b = tone(sum.b * share);
    double lum = screen_brightness(luminance(r, g, b));
    // The character carries brightness; the color carries hue.
    double peak = fmax(r, fmax(g, b)), gain = (0.45 + 0.55 * lum) / peak;
    char ch = glyph_for(quarter);
    if (ch == ' ') return cell_of(ch, 0);
    return cell_of(ch, color_level(r * gain) << 16 | color_level(g * gain) << 8 |
                           color_level(b * gain));
}

// A picture that is being turned into text, row by row.
typedef struct {
    const void *picture;
    SampleFn sample;
    int columns, rows;
    const Area *kept; // cells that are left as they are
    int kept_count;
    char *out;        // the text of row r starts at r * columns * CELL_BYTES
    size_t *length;   // of the text of each row
    atomic_int next;  // the next row that nobody has begun
} Conversion;

static int kept_cell(const Conversion *c, int col, int row) {
    for (int k = 0; k < c->kept_count; k++) {
        Area a = c->kept[k];
        if (row + 1 >= a.top && row + 1 < a.top + a.rows && col + 1 >= a.left &&
            col + 1 < a.left + a.columns)
            return 1;
    }
    return 0;
}

static void row_to_text(Conversion *c, int row) {
    char *start = c->out + (size_t)row * c->columns * CELL_BYTES, *p = start;
    int last_color = -1;
    int skipped = 0; // kept cells the cursor has still to pass; none are passed at the end of a row
    for (int col = 0; col < c->columns; col++) {
        if (kept_cell(c, col, row)) {
            skipped++;
            continue;
        }
        if (skipped) p += sprintf(p, "\x1b[%dC", skipped);
        skipped = 0;
        unsigned cell = cell_at(c->picture, c->sample, col, row);
        int color = cell >> 8;
        if ((char)cell != ' ' && color != last_color) {
            p += sprintf(p, "\x1b[38;2;%d;%d;%dm", color >> 16, color >> 8 & 255, color & 255);
            last_color = color;
        }
        *p++ = (char)cell;
    }
    if (row < c->rows - 1) { *p++ = '\r'; *p++ = '\n'; }
    c->length[row] = p - start;
}

static void *rows_to_text(void *arg) {
    Conversion *c = arg;
    for (int row; (row = atomic_fetch_add(&c->next, 1)) < c->rows;) row_to_text(c, row);
    return NULL;
}

// The rows are shared out one by one among as many threads as the machine
// has processors, so that rows that take long (those full of sky) do not all
// fall to the same few threads. Each row is written where it would start if
// every cell were as long as can be, and the rows are then closed up. The
// text is the same however many threads there are.
size_t picture_to_text(const void *picture, SampleFn sample, int columns, int rows,
                       const Area *kept, int kept_count, char *out) {
    glyph_choice(); // built here, before the threads share it
    char *p = out + sprintf(out, "\x1b[H");
    size_t length[rows];
    Conversion conversion = {picture, sample, columns, rows, kept, kept_count, p, length, 0};
    on_every_processor(rows_to_text, &conversion);
    for (int row = 0; row < rows; row++) {
        memmove(p, conversion.out + (size_t)row * columns * CELL_BYTES, length[row]);
        p += length[row];
    }
    return p - out;
}

// --- Lettering ----------------------------------------------------------------

// Capital letters as 5x5 dots, one row per number, the left dot in bit 4.
static const unsigned char FONT[26][5] = {
    {0x0E, 0x11, 0x1F, 0x11, 0x11}, {0x1E, 0x11, 0x1E, 0x11, 0x1E}, {0x0F, 0x10, 0x10, 0x10, 0x0F},
    {0x1E, 0x11, 0x11, 0x11, 0x1E}, {0x1F, 0x10, 0x1E, 0x10, 0x1F}, {0x1F, 0x10, 0x1E, 0x10, 0x10},
    {0x0F, 0x10, 0x17, 0x11, 0x0F}, {0x11, 0x11, 0x1F, 0x11, 0x11}, {0x1F, 0x04, 0x04, 0x04, 0x1F},
    {0x07, 0x02, 0x02, 0x12, 0x0C}, {0x11, 0x12, 0x1C, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x1F},
    {0x11, 0x1B, 0x15, 0x11, 0x11}, {0x11, 0x19, 0x15, 0x13, 0x11}, {0x0E, 0x11, 0x11, 0x11, 0x0E},
    {0x1E, 0x11, 0x1E, 0x10, 0x10}, {0x0E, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x1E, 0x12, 0x11},
    {0x0F, 0x10, 0x0E, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04}, {0x11, 0x11, 0x11, 0x11, 0x0E},
    {0x11, 0x11, 0x11, 0x0A, 0x04}, {0x11, 0x11, 0x15, 0x1B, 0x11}, {0x11, 0x0A, 0x04, 0x0A, 0x11},
    {0x11, 0x0A, 0x04, 0x04, 0x04}, {0x1F, 0x02, 0x04, 0x08, 0x1F}};

static const unsigned char DIGITS[10][5] = {
    {0x0E, 0x13, 0x15, 0x19, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x0E}, {0x1E, 0x01, 0x0E, 0x10, 0x1F},
    {0x1E, 0x01, 0x0E, 0x01, 0x1E}, {0x12, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x1E},
    {0x0E, 0x10, 0x1E, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x04}, {0x0E, 0x11, 0x0E, 0x11, 0x0E},
    {0x0E, 0x11, 0x0F, 0x01, 0x0E}};
static const struct { char ch; unsigned char rows[5]; } MARKS[] = {
    {'.', {0, 0, 0, 0, 0x04}},       {',', {0, 0, 0, 0x04, 0x08}},
    {':', {0, 0x04, 0, 0x04, 0}},    {'+', {0, 0x04, 0x0E, 0x04, 0}},
    {'-', {0, 0, 0x0E, 0, 0}},       {'/', {0x01, 0x02, 0x04, 0x08, 0x10}},
    {'(', {0x02, 0x04, 0x04, 0x04, 0x02}}, {')', {0x08, 0x04, 0x04, 0x04, 0x08}}};

// The five rows of dots of a character, or NULL if it has none to show.
static const unsigned char *dot_rows(char ch) {
    ch = (char)toupper((unsigned char)ch);
    if (ch >= 'A' && ch <= 'Z') return FONT[ch - 'A'];
    if (ch >= '0' && ch <= '9') return DIGITS[ch - '0'];
    for (size_t i = 0; i < sizeof(MARKS) / sizeof(MARKS[0]); i++)
        if (MARKS[i].ch == ch) return MARKS[i].rows;
    return NULL;
}

// Whether dot (x, y) of `text` is inked: each character is 5 dots wide with
// one dot between characters.
static int text_dot(const char *text, int x, int y) {
    if (x < 0 || y < 0 || y >= 5 || x % 6 == 5 || x / 6 >= (int)strlen(text)) return 0;
    const unsigned char *rows = dot_rows(text[x / 6]);
    return rows && (rows[y] >> (4 - x % 6) & 1);
}

// Whether dot (x, y) of `text` as lettered in `style` is inked.
static int lettered_dot(const char *text, const Lettering *style, int x, int y) {
    return text_dot(text, x - (4 - y) * style->slant, y);
}

// `a` / `b` rounded down, also below zero.
static int floored(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

int lettering_cells(const char *text, const Lettering *style, int size) {
    return (((int)strlen(text) * 6 - 1 + 4 * style->slant) * size + 1) / 2;
}

int lettering_rows(int size) { return (5 * size + 1) / 2; }

Area lettering_area(const char *text, const Lettering *style, int top, int left, int size) {
    return (Area){top - 1, left - 1, lettering_rows(size) + 2, lettering_cells(text, style, size) + 3};
}

void letter(FILE *out, const char *text, const Lettering *style, int top, int left, int size) {
    // Characters of rainbow lettering cycle through these.
    static const unsigned char NEON_INK[][3] = {
        {255, 45, 150}, {0, 200, 255}, {255, 221, 0}, {120, 230, 40}, {255, 95, 30}};
    // Characters for 2x2 half cells: bit 0 upper left, 1 upper right, 2 lower left, 3 lower right.
    static const char *QUADRANTS[16] = {" ", "▘", "▝", "▀", "▖", "▌", "▞", "▛",
                                        "▗", "▚", "▐", "▜", "▄", "▙", "▟", "█"};
    Area panel = lettering_area(text, style, top, left, size);
    for (int row = panel.top - top; row < panel.top - top + panel.rows; row++) {
        fprintf(out, "\x1b[%d;%dH", top + row, panel.left);
        for (int cell = panel.left - left; cell < panel.left - left + panel.columns; cell++) {
            int x = floored(2 * cell, size), y = floored(2 * row, size), mask = 0;
            for (int k = 0; k < 4; k++)
                mask |= lettered_dot(text, style, floored(2 * cell + k % 2, size),
                                     floored(2 * row + k / 2, size)) << k;
            int shadow = size >= 2 && style->shade && lettered_dot(text, style, x - 1, y - 1);
            const unsigned char *rgb = style->shadow;
            unsigned char blend[3];
            if (mask && style->rainbow) {
                rgb = NEON_INK[(x - (4 - y) * style->slant) / 6 % (int)(sizeof NEON_INK / sizeof NEON_INK[0])];
            } else if (mask) {
                int down = y < 0 ? 0 : y > 4 ? 4 : y;
                for (int k = 0; k < 3; k++)
                    blend[k] = style->top[k] + (style->bottom[k] - style->top[k]) * down / 4;
                rgb = blend;
            }
            if (mask || shadow) fprintf(out, "\x1b[38;2;%d;%d;%dm", rgb[0], rgb[1], rgb[2]);
            fputs(mask ? QUADRANTS[mask] : shadow ? style->shade : " ", out);
        }
    }
    fputs("\x1b[0m", out);
}
