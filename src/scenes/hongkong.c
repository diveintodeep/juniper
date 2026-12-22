// Hong Kong. See scenes.h.

#include "scenes.h"
#include "../props.h"
#include "../scenery.h"

// Red lanterns on a line sagging across the road; `pose` is on the centerline.
static void lantern_line(Frame *f, const World *w, Pose pose) {
    enum { EACH_WAY = 8 }; // lanterns either side of the one in the middle
    Vec red = {1.0, 0.12, 0.06}, steel = {0.25, 0.25, 0.27};
    double post[2] = {across(w, -1, 6.6), across(w, 1, 6.6)};
    for (int k = 0; k < 2; k++)
        box(f, pose, (Vec){post[k] - 0.07, 0, -0.07}, (Vec){post[k] + 0.07, 7, 0.07}, steel, 0);
    double middle = (post[0] + post[1]) / 2, pitch = (post[1] - post[0]) / (2 * EACH_WAY + 1.0);
    for (int k = -EACH_WAY; k <= EACH_WAY; k++) {
        double x = middle + k * pitch;
        double y = 6.7 - 0.8 * (1 - k * k / (double)(EACH_WAY * EACH_WAY));
        box(f, pose, (Vec){x - 0.2, y - 0.25, -0.2}, (Vec){x + 0.2, y + 0.25, 0.2}, red, 2.5);
    }
}

// Double-decker tram waiting at the kerb.
static void tram(Frame *f, Pose pose, Vec paint) {
    box(f, pose, (Vec){-1.1, 0.3, -4.5}, (Vec){1.1, 4.5, 4.5}, paint, 0.35);
    for (int deck = 0; deck < 2; deck++)
        box(f, pose, (Vec){-1.15, 1.3 + 1.9 * deck, -4.1}, (Vec){1.15, 2.1 + 1.9 * deck, 4.1},
            WARM_LIGHT, 1.5);
}

// Hong Kong: streets of towers under neon signs that reach over the road,
// opening onto a waterfront with the harbor on the right.
static void hongkong_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle TOWER = {
        .wall = {0.1, 0.1, 0.13}, .window = {1.0, 0.8, 0.45}, .half_width = 5.5, .half_depth = 6,
        .min_height = 24, .extra_height = 60, .lit = 0.45, .neon = 1};
    static const Vec TRAM_PAINT[] = {{0.1, 0.45, 0.2}, {0.75, 0.1, 0.1}, {0.15, 0.3, 0.7}};
    if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
    if (falls_away(w, i, side)) {
        deck_edge(f, w, i, side);
        boats(f, w, i, side, 0.5);
        return;
    }
    if (i % 5 == 0) building(f, w, beside(w, i, side, 16 + 4 * rnd(w, i, side, 6)), i, side, &TOWER);
    if (i % 5 == 2) sign_board(f, w, i, side);
    if (kind == TOWN && i % 10 == 5 && side < 0) lantern_line(f, w, segment(w, i));
    if (i % 30 == 15 && rnd(w, i, side, 9) < 0.6)
        tram(f, beside(w, i, side, 8.4), TRAM_PAINT[(int)(rnd(w, i, side, 10) * 3)]);
}

// Whether a wall of dark glass shows a lit room at (column, floor).
static Vec glass(double column, double floor_, Vec lit_room) {
    return scatter(column, floor_) < 0.3 ? lit_room : (Vec){0.05, 0.07, 0.11};
}

// A tower of glass in triangles: its roof steps down to one side, white
// braces cross its face, and two masts stand on its highest corner.
static int braced_tower(double x, double up, Vec *color) {
    static const Vec BRACE = {1.5, 1.5, 1.6};
    const double half = 0.021, height = 0.16, mast = 0.035;
    if (fabs(x) >= half) return 0;
    double across = (x + half) / (2 * half), rise = up / (2 * half);
    if (up >= height) { // the masts
        int on_mast = fabs(across - 0.1) < 0.04 || fabs(across - 0.3) < 0.04;
        *color = BRACE;
        return on_mast && up < height + mast * (across < 0.2 ? 1 : 0.7);
    }
    if (up >= height * (1 - 0.4 * floor(across * 4) / 4)) return 0; // four steps down
    double falling = across + rise - floor(across + rise), rising = across - rise - floor(across - rise);
    int brace = falling < 0.11 || rising < 0.11 || across < 0.07 || across > 0.93;
    *color = brace ? BRACE : glass(floor(across * 8), floor(up * 350), (Vec){0.3, 0.42, 0.6});
    return 1;
}

// The tallest tower: ribs of pale light run up it, it narrows near the
// top, and its crown is a ring of prongs.
static int crowned_tower(double x, double up, Vec *color) {
    const double half_base = 0.019, height = 0.2, narrows = 0.65, crown = 0.93;
    double t = up / height;
    if (t >= 1) return 0;
    double half = half_base * (t < narrows ? 1 : 1 - 0.35 * pow((t - narrows) / (1 - narrows), 2));
    if (fabs(x) >= half) return 0;
    double rib = fmod(x / half * 3.5 + 7, 1);
    if (t > crown) { // sky between the prongs
        *color = (Vec){1.7, 1.7, 1.6};
        return rib < 0.5;
    }
    *color = rib < 0.3 ? (Vec){0.85, 0.9, 1.0} : glass(floor(x / half * 3.5 + 7), floor(up * 350), (Vec){0.5, 0.48, 0.4});
    return 1;
}

// A tower under a pyramid and a mast, outlined in neon that changes color
// band by band as time passes.
static int neon_tower(double x, double up, double time, Vec *color) {
    const double half_base = 0.017, height = 0.15, shoulder = 0.8, mast = 1.3;
    double t = up / height;
    if (t >= mast) return 0;
    double half = t < shoulder ? half_base : t < 1 ? half_base * (1 - t) / (1 - shoulder) : 0.0015;
    if (fabs(x) >= half) return 0;
    int band = (int)(t * 9 + time * 0.25);
    Vec neon = NEON[band % NEON_COUNT];
    int edge = t >= shoulder || half - fabs(x) < 0.003 || fmod(t * 9 + time * 0.25, 1) < 0.14;
    *color = edge ? mul(neon, 1.5) : glass(floor(x * 400), floor(up * 350), (Vec){0.6, 0.5, 0.3});
    return 1;
}

// The far shore of the harbor: three towers that everyone knows over a
// front of lesser ones, and apartment blocks all the way round.
static int hongkong_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    return braced_tower(v->across + 0.1, v->up, lit) || crowned_tower(v->across - 0.04, v->up, lit) ||
           neon_tower(v->across - 0.17, v->up, v->time, lit) ||
           downtown(v->across, v->up, 0.45, 0.085, lit) || skyline(v->azimuth, v->up, lit);
}

// Ground colors are per Biome: wild, open, town.
Scene HONG_KONG = {
    .key = "hongkong", .name = "Hong Kong",
    .lettering = {.shade = "▒", .rainbow = 1, .top = {255, 45, 150}, .bottom = {0, 200, 255},
        .shadow = {110, 40, 200}}, // neon signs
    .left_hand = 1, .urban = 0.2,
    .ground = {{0.08, 0.08, 0.09}, {0.08, 0.08, 0.09}, {0.08, 0.08, 0.09}},
    .drop = {.color = {0.03, 0.07, 0.13}, .depth = 6, .water = 1, .sides = {2, 2, 0}},
    .sky = {.dusk = {0.35, 0.18, 0.22}, .stars = 1, .aircraft = 5, .fireworks = 10, .ridge_base = 0.03, .ridge_height = 0.08,
        .sharpness = 0.3, .horizon = hongkong_horizon},
    .roadside = hongkong_roadside, .no_snow = 1};
