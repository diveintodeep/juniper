// Queenstown. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"

static void sheep(Frame *f, Pose pose) {
    box(f, pose, (Vec){-0.28, 0.3, -0.5}, (Vec){0.28, 0.85, 0.5}, (Vec){0.8, 0.8, 0.77}, 0);
    box(f, pose, (Vec){-0.13, 0.55, 0.5}, (Vec){0.13, 0.85, 0.75}, (Vec){0.12, 0.11, 0.1}, 0);
}

// Queenstown: bush and sheep pasture under snowy peaks, and a lake that the
// road runs along, with a steamer on it now and then.
static void queenstown_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle FARMHOUSE = {
        .wall = {0.36, 0.34, 0.3}, .roof = {0.45, 0.1, 0.07}, .window = {1.0, 0.8, 0.45},
        .half_width = 4.5, .half_depth = 5, .min_height = 3.2, .extra_height = 1,
        .roof_height = 2.2, .roof_inset = 0.7, .lit = 0.6};
    if (falls_away(w, i, side)) {
        deck_edge(f, w, i, side);
        boats(f, w, i, side, 0.25);
        return;
    }
    if (kind == WILD) { // native bush
        plant(f, w, i, side, &(Planting){&BROADLEAF, BUSH_GREEN, 2, 0.5, 9, 0});
        plant(f, w, i, side, &(Planting){&SHRUB, BUSH_GREEN, 2, 0.45, 8, 10});
    } else if (kind == OPEN) { // sheep pasture behind a fence
        if (i % 2 == 0)
            box(f, beside(w, i, side, 7.6), (Vec){-0.07, 0, -0.07}, (Vec){0.07, 1.1, 0.07},
                (Vec){0.32, 0.23, 0.12}, 0);
        for (int k = 0; k < 3; k++) {
            if (rnd(w, i, side, 30 + 3 * k) > 0.3) continue;
            Pose spot = road_pose(w, (i + rnd(w, i, side, 31 + 3 * k)) * SEGMENT,
                                  across(w, side, 9.5 + 38 * rnd(w, i, side, 32 + 3 * k)));
            spot = turned(spot, TWO_PI * rnd(w, i, side, 40 + k));
            sheep(f, spot);
        }
        plant(f, w, i, side, &(Planting){&BROADLEAF, BUSH_GREEN, 1, 0.03, 14, 0});
    } else if (i % 7 == 0) {
        building(f, w, beside(w, i, side, 20 + 8 * rnd(w, i, side, 6)), i, side, &FARMHOUSE);
    }
}

// Ground colors are per Biome: wild, open, town.
Scene QUEENSTOWN = {
    .key = "queenstown", .name = "Queenstown",
    .lettering = {.top = {200, 245, 130}, .bottom = {50, 175, 80}}, // pasture
    .left_hand = 1, .urban = -0.5,
    .ground = {{0.04, 0.13, 0.05}, {0.09, 0.24, 0.07}, {0.08, 0.16, 0.06}},
    // The lake lies on the left, but for the farms.
    .drop = {.color = {0.03, 0.09, 0.15}, .depth = 5, .water = 1, .sides = {1, 1, 0}},
    .sky = {.dusk = {0.25, 0.18, 0.25}, .stars = 10, .ridge_base = 0.03, .ridge_height = 0.10, .sharpness = 0.7,
        .snow_line = 0.07},
    .roadside = queenstown_roadside};
