// A frame as it goes to the terminal. See page.h.

#include "page.h"

#include <string.h>

#include "driving.h"
#include "scenery.h"
#include "vehicles.h"
#include "weather.h"

// --- The place's name ---------------------------------------------------------

static const int TITLE_ROW = 3;
static const int TITLE_COLUMNS = 180; // the title grows a size for every so many columns

// How large to letter the place's name on a screen `columns` wide: a dot of
// a letter is a cell, or half a cell if `compact`, and on a screen wide
// enough for more than that, one size for every TITLE_COLUMNS columns.
static int title_size(int columns, int compact) {
    int least = compact ? 1 : 2, grown = columns / TITLE_COLUMNS;
    return grown > least ? grown : least;
}

// Column where the place's name starts, in the top right corner; less than
// 2 if the terminal is too narrow for it.
static int title_left(const char *title, const Lettering *style, int columns, int compact) {
    // Room for the shadow and a margin.
    return columns - lettering_cells(title, style, title_size(columns, compact)) - 3;
}

// --- The readouts ---------------------------------------------------------------

// How the car is driving, and where: `head` stands out, `rest` follows it.
static void status_text(const Subject *s, const Controls *c, char *head, char *rest, size_t size) {
    const Ego *e = s->ego;
    snprintf(head, size, " FULL SELF-DRIVING  %-17s ", MODE_NAME[e->mode]);
    snprintf(rest, size, " %3.0f km/h (set %3.0f)  steer %+5.1f deg  lane %d  %s  %s  %s ",
             e->mover.speed * 3.6, e->cruise * 3.6, e->steer * 360 / TWO_PI, e->mover.lane + 1,
             PAINTS[c->paint].name, s->world->scene->name, s->world->weather->name);
}

// What the car is about to do. What it always has to say comes first; what
// holds only now and then comes after, so nothing else moves as it comes and goes.
static void plan_text(const Subject *s, char *text, size_t size) {
    const Ego *e = s->ego;
    char lead[60] = "", curve[30] = "";
    if (e->plan.lead >= 0)
        snprintf(lead, sizeof lead, "  car ahead: %2.0f m, %3.0f km/h",
                 gap_between(mover(s->cars, e, TRAFFIC), mover(s->cars, e, e->plan.lead)),
                 s->cars[e->plan.lead].mover.speed * 3.6);
    // A bend limits the speed only if it asks for less than the car wants.
    if (e->plan.curve_speed < e->cruise)
        snprintf(curve, sizeof curve, "  curve limit %3.0f km/h", e->plan.curve_speed * 3.6);
    snprintf(text, size, " PLAN  target %3.0f km/h  steering at a point %2.0f m ahead%s%s ",
             e->plan.target_speed * 3.6, pursuit_lookahead(e), lead, curve);
}

static const Lettering READOUT = {NULL, 0, 0, {255, 255, 255}, {150, 170, 200}, {0, 0, 0}};
enum { READOUT_SIZE = 1 };

static Area label_area(const Label *l) {
    if (l->size) return lettering_area(l->text, l->style, l->top, l->left, l->size);
    return (Area){l->top, l->left, 1, (int)strlen(l->text)};
}

static void print_label(const Label *l, FILE *out) {
    if (l->size) letter(out, l->text, l->style, l->top, l->left, l->size);
    else fprintf(out, "\x1b[%d;%dH\x1b[0;1m%.*s\x1b[0;2m%s\x1b[0m", l->top, l->left, l->bold, l->text,
                l->text + l->bold);
}

// What is written over the picture, in the order to print it: the place's
// name in the top right corner in its own lettering, unless it is hidden or
// the terminal is too narrow for it, and the readouts at the top left: the status and, in
// the autonomy view, the plan under it. The readouts are lettered large if
// all of them fit left of the name, or in the whole width if it is hidden, and are plain text if any does not;
// plain, they lie over the name where they meet. Nothing is written if the
// text is hidden.
void write_labels(Page *page, const Subject *s, const Controls *c, const Options *o) {
    page->count = 0;
    if (c->hide_text) return;
    const Scene *scene = s->world->scene;
    Label *out = page->over;
    int columns = page->columns, count = 0, room = title_left(scene->name, &scene->lettering, columns, o->compact_title);
    if (o->hide_title) room = columns;
    else if (room >= 2) {
        out[count] = (Label){.style = &scene->lettering, .size = title_size(columns, o->compact_title),
                             .top = TITLE_ROW, .left = room};
        snprintf(out[count++].text, sizeof out->text, "%s", scene->name);
    }
    char head[2][READOUT_LENGTH] = {"", ""}, rest[2][READOUT_LENGTH];
    status_text(s, c, head[0], rest[0], READOUT_LENGTH);
    if (c->autonomy) plan_text(s, rest[1], READOUT_LENGTH);
    int lines = c->autonomy ? 2 : 1, large = 1, first = count;
    for (int i = 0; i < lines; i++) {
        out[count] = (Label){.bold = (int)strlen(head[i])};
        snprintf(out[count].text, sizeof out->text, "%s%s", head[i], rest[i]);
        if (lettering_cells(out[count++].text, &READOUT, READOUT_SIZE) + 3 > room) large = 0;
    }
    int pitch = lettering_rows(READOUT_SIZE) + 1; // rows from one large readout to the next
    for (int i = 0; i < lines; i++) {
        Label *l = &out[first + i];
        if (large) l->style = &READOUT, l->size = READOUT_SIZE, l->top = 2 + i * pitch, l->left = 2;
        else l->top = 1 + i, l->left = 1;
    }
    page->count = count;
}

void add_foot(Page *page, const char *text) {
    Label *l = &page->over[page->count++];
    *l = (Label){.top = page->rows, .left = 1};
    snprintf(l->text, sizeof l->text, "%.*s", page->columns, text);
}

// --- The page -------------------------------------------------------------------

void set_picture(Page *page, const Picture *p) {
    Area kept[MOST_LABELS];
    for (int k = 0; k < page->count; k++) kept[k] = label_area(&page->over[k]);
    page->length = picture_to_text(p, sample_color, page->columns, page->rows, kept, page->count, page->text);
}

void put_page(FILE *out, const Page *page) {
    fwrite(page->text, 1, page->length, out);
    for (int k = 0; k < page->count; k++) print_label(&page->over[k], out);
    fflush(out);
}
