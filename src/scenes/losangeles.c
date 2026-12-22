// Los Angeles. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"

// Los Angeles: a freeway between rows of palms, low blocks under street
// lamps, and dry hills.
static void los_angeles_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle BLOCK = {
        .wall = {0.10, 0.10, 0.12}, .window = {1.0, 0.8, 0.45}, .half_width = 5.5,
        .half_depth = 5.75, .min_height = 8, .extra_height = 32, .lit = 0.4};
    if (i % 3 == 1)
        tree(f, &PALM, beside(w, i, side, 8.6), 0.9 + 0.3 * rnd(w, i, side, 3), rnd(w, i, side, 4), PALM_GREEN);
    if (kind == WILD) { // chaparral on the hills
        plant(f, w, i, side, &(Planting){&SHRUB, LEAF, 2, 0.5, 10, 0});
        plant(f, w, i, side, &(Planting){&BROADLEAF, LEAF, 1, 0.1, 12, 10});
    } else if (kind == OPEN) {
        plant(f, w, i, side, &(Planting){&PALM, PALM_GREEN, 2, 0.2, 12, 0});
        plant(f, w, i, side, &(Planting){&SHRUB, LEAF, 1, 0.17, 10, 10});
    } else {
        if (i % 5 == 0) building(f, w, beside(w, i, side, 17 + 7 * rnd(w, i, side, 6)), i, side, &BLOCK);
        if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
    }
}

// A hill with a row of tall white letters on its side, and the towers of
// downtown beside it.
static int los_angeles_horizon(const SkyView *v, double *ridge, Vec *lit) {
    // The letters, each five rows of three dots, top row first.
    static const char *const SIGN[] = {"101101111101101", "111101101101111", "100100100100111",
                                       "100100100100111", "101101010010010", "101101111111101",
                                       "111101101101111", "111101101101111", "110101101101110"};
    enum { LETTERS = sizeof(SIGN) / sizeof(SIGN[0]) };
    const double dot = 0.008, sign_base = 0.055;
    double x = v->across - 0.25, hill = 0.125 * fmax(0, 1 - x * x / (0.4 * 0.4));
    *ridge = fmax(*ridge, hill);
    int column = floor(x / dot + 2 * LETTERS), row = 4 - (int)floor((v->up - sign_base) / dot);
    if (column >= 0 && column < 4 * LETTERS && column % 4 < 3 && row >= 0 && row < 5 &&
        SIGN[column / 4][3 * row + column % 4] == '1') {
        *lit = (Vec){0.9, 0.9, 0.85};
        return 1;
    }
    return v->up > hill && downtown(v->across + 0.45, v->up, 0.3, 0.07, lit);
}

// Ground colors are per Biome: wild, open, town.
Scene LOS_ANGELES = {
    .key = "losangeles", .name = "Los Angeles",
    .lettering = {.top = {255, 205, 90}, .bottom = {255, 70, 120}}, // sunset over the boulevard
    .ground = {{0.12, 0.11, 0.05}, {0.10, 0.12, 0.05}, {0.08, 0.08, 0.09}},
    .sky = {.dusk = {0.55, 0.2, 0.12}, .stars = 3, .aircraft = 6, .ridge_base = 0.012, .ridge_height = 0.05,
        .horizon = los_angeles_horizon},
    .roadside = los_angeles_roadside, .no_snow = 1};
