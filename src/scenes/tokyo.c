// Tokyo. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"

// Vermilion shrine gate standing across the road; `pose` is on the centerline.
static void torii(Frame *f, const World *w, Pose pose) {
    Vec vermilion = {0.8, 0.13, 0.05}, cap = {0.06, 0.05, 0.05};
    for (int side = -1; side <= 1; side += 2) {
        double x = across(w, side, 7.0);
        box(f, pose, (Vec){x - 0.3, 0, -0.3}, (Vec){x + 0.3, 7.6, 0.3}, vermilion, 0);
    }
    box(f, pose, (Vec){across(w, -1, 7.6), 6.0, -0.2}, (Vec){across(w, 1, 7.6), 6.5, 0.2},
        vermilion, 0);
    box(f, pose, (Vec){across(w, -1, 8.6), 7.6, -0.35}, (Vec){across(w, 1, 8.6), 8.2, 0.35},
        vermilion, 0);
    box(f, pose, (Vec){across(w, -1, 8.9), 8.2, -0.45}, (Vec){across(w, 1, 8.9), 8.4, 0.45},
        cap, 0);
}

// One segment of an elevated expressway that runs beside the road on piers.
static void viaduct(Frame *f, World *w, int i, int side) {
    Pose a = beside(w, i, side, 11);
    box(f, a, (Vec){-2.6, 8.4, 0}, (Vec){2.6, 9.3, SEGMENT}, CONCRETE, 0);
    box(f, a, (Vec){side * -2.6 - 0.1, 9.3, 0}, (Vec){side * -2.6 + 0.1, 10.1, SEGMENT}, STEEL, 0);
    if (i % 6 == 0) box(f, a, (Vec){-0.7, 0, -0.7}, (Vec){0.7, 8.4, 0.7}, CONCRETE, 0);
    if (i % 12 == 6) // a lamp over the expressway
        lamp_head(f, a, (Vec){-0.25, 12.4, -0.2}, (Vec){0.25, 12.55, 0.2}, WARM_LIGHT, 5);
}

// Tokyo: streets of houses and towers under neon, an elevated expressway
// alongside, cherry trees in the parks and, rarely, a shrine gate.
static void tokyo_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle HOUSE = {
        .wall = {0.22, 0.2, 0.18}, .roof = {0.08, 0.09, 0.11}, .window = {1.0, 0.85, 0.6},
        .half_width = 5, .half_depth = 5.5, .min_height = 5, .extra_height = 15, .roof_height = 2.2,
        .roof_inset = 0.8, .lit = 0.45, .neon = 1};
    static const BuildingStyle LOW_HOUSE = {
        .wall = {0.22, 0.2, 0.18}, .roof = {0.08, 0.09, 0.11}, .window = {1.0, 0.85, 0.6},
        .half_width = 5, .half_depth = 5.5, .min_height = 4, .extra_height = 4, .roof_height = 2.2,
        .roof_inset = 0.8, .lit = 0.45};
    static const BuildingStyle TOWER = {
        .wall = {0.11, 0.11, 0.14}, .window = {1.0, 0.85, 0.6}, .half_width = 5.5, .half_depth = 6,
        .min_height = 18, .extra_height = 45, .lit = 0.5, .neon = 1};
    if (kind == WILD) { // a park: cherry blossom among cedars
        plant(f, w, i, side, &(Planting){&BROADLEAF, CHERRY, 2, 0.4, 9, 0});
        plant(f, w, i, side, &(Planting){&CONIFER, PINE, 2, 0.3, 10, 10});
        if (i % 150 == 0 && side < 0) torii(f, w, segment(w, i));
        return;
    }
    if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
    if (side > 0) { // low roofs, so that the tower shows over them
        if (i % 6 == 0) building(f, w, beside(w, i, side, 19 + 5 * rnd(w, i, side, 6)), i, side, &LOW_HOUSE);
        plant(f, w, i, side, &(Planting){&BROADLEAF, CHERRY, 1, 0.12, 30, 0});
        return;
    }
    viaduct(f, w, i, side);
    if (kind == OPEN) { // houses
        if (i % 5 == 0) building(f, w, beside(w, i, side, 19 + 5 * rnd(w, i, side, 6)), i, side, &HOUSE);
        plant(f, w, i, side, &(Planting){&BROADLEAF, CHERRY, 1, 0.06, 30, 0});
    } else {
        if (i % 5 == 0) building(f, w, beside(w, i, side, 19 + 4 * rnd(w, i, side, 6)), i, side, &TOWER);
        if (i % 5 == 2) sign_board(f, w, i, side);
    }
}

// Elevation of the outline of a lone volcano with a flat crater rim.
static double volcano(double across) {
    return fmin(0.18, 0.2 * pow(fmax(0, 1 - fabs(across) / 0.45), 1.5));
}

// A red and white tower, and off to its side a lone volcano far away.
static int tokyo_horizon(const SkyView *v, double *ridge, Vec *lit) {
    if (tower(v->across, v->up, v->time, (Vec){1.0, 0.25, 0.08}, 1, lit)) return 1;
    *ridge = fmax(*ridge, 0.6 * volcano(v->across + 0.9));
    return skyline(v->azimuth, v->up, lit);
}

// Ground colors are per Biome: wild, open, town.
Scene TOKYO = {
    .key = "tokyo", .name = "Tokyo",
    .lettering = {.shade = "░", .top = {235, 30, 55}, .bottom = {235, 30, 55},
        .shadow = {255, 255, 255}}, // red on white
    .left_hand = 1, .urban = 0.5,
    .ground = {{0.05, 0.12, 0.06}, {0.08, 0.08, 0.09}, {0.08, 0.08, 0.09}},
    .sky = {.dusk = {0.4, 0.15, 0.2}, .stars = 2, .aircraft = 5, .ridge_base = 0.01, .ridge_height = 0.025, .snow_line = 0.11,
        .horizon = tokyo_horizon},
    .roadside = tokyo_roadside};
