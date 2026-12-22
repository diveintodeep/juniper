// Positano. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"
#include "../scenery.h"

static const Vec ROCK = {0.13, 0.14, 0.11}, LEMON_GREEN = {0.16, 0.3, 0.08};

// The cliff is cut into terraces, each this much farther from the road
// than the one before it and this much higher (above the road) or lower
// (below it). Houses stand on every terrace, wall to wall.
enum { TERRACES_UP = 8, TERRACES_DOWN = 4 };
static const double FOOT = 8.5, TERRACE_DEPTH = 7.5, TERRACE_RISE = 6.5;

// A church's dome of glazed tiles, yellow and green, on a white drum.
static void tiled_dome(Frame *f, Pose pose) {
    static const Ring DOME[] = {{6, 4.2}, {8, 3.9}, {10, 2.6}, {11, 0.8}, {12.5, 0.0}};
    box(f, pose, (Vec){-5, 0, -5}, (Vec){5, 6, 5}, (Vec){0.6, 0.58, 0.52}, 0.3);
    lathe(f, pose, DOME, 5, 1, 0, (Vec){0.75, 0.6, 0.12});
}

// Houses in pastel colors, two segments long, each under a flat roof
// terrace: the walls glow a little, so that the colors show at night.
#define PASTEL_HOUSE(r, g, b) \
    {.wall = {r, g, b}, .roof = {1.2 * r, 1.2 * g, 1.2 * b}, .window = {1.0, 0.8, 0.45},          \
     .half_width = 3.4, .half_depth = 2.75, .min_height = 5.5, .extra_height = 3.5,              \
     .roof_height = 0.5, .lit = 0.5, .glow = 0.45}
static const BuildingStyle HOUSES[] = {
    PASTEL_HOUSE(0.62, 0.34, 0.3), PASTEL_HOUSE(0.64, 0.54, 0.26), PASTEL_HOUSE(0.6, 0.58, 0.52),
    PASTEL_HOUSE(0.62, 0.4, 0.2), PASTEL_HOUSE(0.5, 0.36, 0.42)};
enum { HOUSE_COLORS = sizeof(HOUSES) / sizeof(HOUSES[0]) };

// One segment of the cliff on one side of the road, rising (`rise` above
// 0) or falling away: the rock, and on each of its `terraces` a row of
// houses, now and then a lemon tree in a gap, and on the way up a church.
static void cliff(Frame *f, World *w, int i, int side, int terraces, double rise) {
    Pose a = segment(w, i), b = segment(w, i + 1);
    double near = across(w, side, FOOT), far = across(w, side, FOOT + terraces * TERRACE_DEPTH);
    double start = rise > 0 ? 0 : -1.6, end = start + terraces * rise;
    quad(f, place(a, near, start, 0), place(b, near, start, 0), place(b, far, end, 0),
         place(a, far, end, 0), ROCK, 0.25);
    for (int row = 0; row < terraces; row++) {
        Pose spot = beside(w, i, side, FOOT + (row + 0.5) * TERRACE_DEPTH);
        spot.pos.y += rise > 0 ? row * rise : (row + 1) * rise - 4;
        double pick = rnd(w, i, side, 50 + row);
        if (rise > 0 && row == 2 && i % 90 == 45) tiled_dome(f, spot);
        else if ((i + row) % 2 == 0 && pick < 0.88)
            building(f, w, spot, i + row, side, &HOUSES[(int)(rnd(w, i, side, 60 + row) * HOUSE_COLORS)]);
        else if ((i + row) % 2 == 0) tree(f, &BROADLEAF, spot, 0.5, pick, LEMON_GREEN);
    }
}

// Positano: a road cut into a cliff that is covered in houses. On the left
// they climb the cliff in terraces; on the right they step down toward the
// sea and its boats.
static void positano_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    (void)kind;
    if (falls_away(w, i, side)) {
        deck_edge(f, w, i, side);
        cliff(f, w, i, side, TERRACES_DOWN, -TERRACE_RISE);
        boats(f, w, i, side, 0.3);
        return;
    }
    if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
    cliff(f, w, i, side, TERRACES_UP, TERRACE_RISE);
}

// The headland across the bay, its houses as scattered lights; and a full moon.
static int positano_horizon(const SkyView *v, double *ridge, Vec *lit) {
    int lamp = scatter(floor(v->azimuth * 260), floor(v->up * 260)) < 0.07;
    *lit = WARM_LIGHT;
    return lamp && v->up > 0.004 && v->up < 0.6 * *ridge;
}

static Vec positano_heavens(const SkyView *v, Vec color) {
    return hypot(v->across + 0.25, v->up - 0.3) < 0.03 ? (Vec){1.7, 1.65, 1.4} : color;
}

// Ground colors are per Biome: wild, open, town.
Scene POSITANO = {
    .key = "positano", .name = "Positano",
    .lettering = {.top = {255, 245, 150}, .bottom = {255, 150, 130}}, // lemon over coral
    .urban = 0.5,
    .ground = {{0.13, 0.14, 0.11}, {0.13, 0.14, 0.11}, {0.13, 0.14, 0.11}},
    // The sea, far below on the right.
    .drop = {.color = {0.02, 0.07, 0.14}, .depth = 45, .water = 1, .sides = {2, 2, 2}},
    .sky = {.dusk = {0.3, 0.15, 0.25}, .stars = 7, .ridge_base = 0.03, .ridge_height = 0.11, .sharpness = 0.5,
        .horizon = positano_horizon, .heavens = positano_heavens},
    .roadside = positano_roadside, .one_way = 1, .no_snow = 1};
