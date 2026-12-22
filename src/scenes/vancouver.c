// Vancouver. See scenes.h.

#include "scenes.h"
#include "../props.h"

// One segment of one side of a suspension bridge: the lit cable hanging
// from tower to tower, its hangers, and at the start of each span a tower
// standing in the water `drop` meters below.
static void suspension(Frame *f, World *w, int i, int side, double drop) {
    enum { SPAN = 40 }; // segments from tower to tower
    static const Vec CABLE_LIGHTS = {0.75, 1.0, 0.85}, TOWER_GREEN = {0.1, 0.22, 0.16};
    const double top = 26, sag = 22, x = across(w, side, 6.9);
    Pose a = segment(w, i), b = segment(w, i + 1);
    int k = i % SPAN;
    double from = top - sag * 4.0 * k * (SPAN - k) / (SPAN * SPAN);
    double to = top - sag * 4.0 * (k + 1) * (SPAN - k - 1) / (SPAN * SPAN);
    quad(f, place(a, x, from, 0), place(b, x, to, 0), place(b, x, to + 0.5, 0),
         place(a, x, from + 0.5, 0), CABLE_LIGHTS, 1.4);
    if (k % 2 == 0)
        box(f, a, (Vec){x - 0.06, 0, -0.06}, (Vec){x + 0.06, from, 0.06}, STEEL, 0);
    if (k == 0) {
        box(f, a, (Vec){x - 0.6, -drop, -0.8}, (Vec){x + 0.6, top + 2, 0.8}, TOWER_GREEN, 0);
        if (side < 0) // the beam that ties the two towers together
            box(f, a, (Vec){across(w, -1, 6.9), top - 4, -0.5}, (Vec){across(w, 1, 6.9), top - 2, 0.5},
                TOWER_GREEN, 0);
    }
}

// Vancouver: towers of glass, forest in autumn colors under snowy
// mountains, and a suspension bridge over the inlet.
static void vancouver_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle GLASS_TOWER = {
        .wall = {0.07, 0.11, 0.15}, .window = {0.7, 0.9, 1.0}, .half_width = 5.5, .half_depth = 6,
        .min_height = 20, .extra_height = 45, .lit = 0.5};
    if (falls_away(w, i, side)) {
        deck_edge(f, w, i, side);
        suspension(f, w, i, side, w->scene->drop.depth);
        boats(f, w, i, side, 0.15);
    } else if (kind == OPEN) { // conifers, and maples in autumn colors
        Vec color = AUTUMN[(int)(rnd(w, i, side, 9) * 3)];
        plant(f, w, i, side, &(Planting){&CONIFER, SNOWY_PINE, 3, 0.6, 8.5, 0});
        plant(f, w, i, side, &(Planting){&BROADLEAF, color, 1, 0.3, 9, 20});
    } else {
        if (i % 5 == 0)
            building(f, w, beside(w, i, side, 17 + 6 * rnd(w, i, side, 6)), i, side, &GLASS_TOWER);
        if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
        plant(f, w, i, side, &(Planting){&CONIFER, SNOWY_PINE, 1, 0.15, 34, 0});
    }
}

static Vec aurora(double azimuth, double up, double time) {
    double band = (up - 0.2 - 0.05 * sin(azimuth * 2.3 + time * 0.05)) / 0.09;
    double folds = sin(azimuth * 11 + 3 * sin(azimuth * 2.1) + time * 0.25);
    double rays = 0.6 + 0.4 * sin(azimuth * 90 + time);
    double glow = exp(-band * band) * (0.35 + 0.65 * fmax(0, folds)) * rays;
    return add(mul((Vec){0.08, 0.75, 0.35}, 0.8 * glow),
               mul((Vec){0.4, 0.1, 0.5}, 0.5 * glow * fmax(0, band)));
}

static int vancouver_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    return downtown(v->across, v->up, 0.45, 0.06, lit);
}

static Vec vancouver_heavens(const SkyView *v, Vec color) {
    return add(color, aurora(v->azimuth, v->up, v->time));
}

// Ground colors are per Biome: wild, open, town.
Scene VANCOUVER = {
    .key = "vancouver", .name = "Vancouver",
    .lettering = {.shade = "▒", .top = {130, 255, 180}, .bottom = {40, 160, 200},
        .shadow = {20, 60, 80}}, // aurora over water
    .ground = {{0.14, 0.16, 0.19}, {0.17, 0.17, 0.15}, {0.1, 0.1, 0.12}},
    // The inlet under the bridge.
    .drop = {.color = {0.03, 0.07, 0.13}, .depth = 24, .water = 1, .sides = {3, 0, 0}},
    .sky = {.dusk = {0.1, 0.12, 0.25}, .stars = 9, .aircraft = 3, .ridge_base = 0.04, .ridge_height = 0.16, .sharpness = 1,
        .snow_line = 0.09, .horizon = vancouver_horizon, .heavens = vancouver_heavens},
    .roadside = vancouver_roadside};
