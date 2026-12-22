// Cairo. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"

static const Vec SANDSTONE = {0.34, 0.26, 0.15};

// A slim tower beside a mosque: two shafts, each under a lit balcony, and a
// pointed cap.
static void minaret(Frame *f, Pose pose) {
    static const Ring SHAFT[] = {{0, 1.0}, {13, 0.85}, {13, 1.4}, {14, 1.4}, {14, 0.65}, {21, 0.55},
                                 {21, 1.0}, {21.8, 1.0}, {21.8, 0.45}, {23.5, 0.4}, {26, 0.0}};
    lathe(f, pose, SHAFT, 11, 1, 0, SANDSTONE);
    box(f, pose, (Vec){-1.45, 13.2, -1.45}, (Vec){1.45, 13.8, 1.45}, WARM_LIGHT, 2);
    box(f, pose, (Vec){-1.05, 21.1, -1.05}, (Vec){1.05, 21.7, 1.05}, WARM_LIGHT, 2);
}

static void camel(Frame *f, Pose pose) {
    static const Vec HIDE = {0.55, 0.4, 0.2};
    for (int leg = 0; leg < 4; leg++) {
        double x = leg % 2 ? 0.3 : -0.3, z = leg / 2 ? 0.8 : -0.8;
        box(f, pose, (Vec){x - 0.1, 0, z - 0.1}, (Vec){x + 0.1, 1.3, z + 0.1}, HIDE, 0);
    }
    box(f, pose, (Vec){-0.4, 1.3, -1.1}, (Vec){0.4, 2.0, 1.1}, HIDE, 0);
    loft(f, pose, (Rect){{0, 2.0, -0.1}, 0.35, 0.55}, (Rect){{0, 2.6, -0.1}, 0.15, 0.2}, HIDE, 0); // hump
    loft(f, pose, (Rect){{0, 1.8, 1.0}, 0.16, 0.2}, (Rect){{0, 2.9, 1.5}, 0.12, 0.14}, HIDE, 0);   // neck
    box(f, pose, (Vec){-0.14, 2.8, 1.4}, (Vec){0.14, 3.1, 2.0}, HIDE, 0);
}

// Cairo: desert with camels, date palms along the road, streets of flat
// sandstone roofs under minarets, and the Nile on the right with its boats.
// The pyramids stand on the horizon.
static void cairo_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle HOUSE = {
        .wall = {0.3, 0.23, 0.13}, .window = {1.0, 0.8, 0.45}, .half_width = 5, .half_depth = 5.5,
        .min_height = 5, .extra_height = 9, .lit = 0.35};
    if (falls_away(w, i, side)) {
        deck_edge(f, w, i, side);
        boats(f, w, i, side, 0.3);
        return;
    }
    if (i % 4 == 1) tree(f, &PALM, beside(w, i, side, 8.6), 0.85, rnd(w, i, side, 3), PALM_GREEN);
    if (kind == WILD) { // desert
        plant(f, w, i, side, &(Planting){&SHRUB, (Vec){0.24, 0.2, 0.1}, 1, 0.1, 10, 0});
        if (rnd(w, i, side, 30) < 0.05) {
            Pose spot = beside(w, i, side, 11 + 35 * rnd(w, i, side, 31));
            camel(f, turned(spot, TWO_PI * rnd(w, i, side, 32)));
        }
    } else if (kind == OPEN) { // date groves on the bank
        plant(f, w, i, side, &(Planting){&PALM, PALM_GREEN, 3, 0.45, 12, 0});
    } else {
        if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
        if (side > 0 && i % 2) return; // fewer roofs toward the pyramids
        if (i % 4 == 0) building(f, w, beside(w, i, side, 17 + 6 * rnd(w, i, side, 6)), i, side, &HOUSE);
        if (i % 24 == 10) minaret(f, beside(w, i, side, 15));
    }
}

// Three pyramids, floodlit, the smallest in front; each has a lit face
// and one in shadow, and its courses of stone show as bands.
static int cairo_horizon(const SkyView *v, double *ridge, Vec *lit) {
    static const struct { double at, height; } PYRAMID[] = {{0.24, 0.09}, {-0.2, 0.15}, {0.03, 0.19}};
    (void)ridge;
    for (int k = 0; k < 3; k++) {
        double x = v->across - PYRAMID[k].at, half = 0.79 * PYRAMID[k].height;
        if (v->up > PYRAMID[k].height * (1 - fabs(x) / half)) continue;
        double course = (int)(v->up * 500) % 2 ? 1.0 : 0.85;
        *lit = mul((Vec){0.6, 0.44, 0.22}, (x < 0.25 * half ? 1.0 : 0.4) * course);
        return 1;
    }
    return 0;
}

// A crescent moon.
static Vec cairo_heavens(const SkyView *v, Vec color) {
    const double x = v->across + 0.3, y = v->up - 0.27, radius = 0.035;
    if (hypot(x, y) > radius || hypot(x - 0.016, y - 0.008) < radius) return color;
    return (Vec){1.7, 1.6, 1.25};
}

// Ground colors are per Biome: wild, open, town.
Scene CAIRO = {
    .key = "cairo", .name = "Cairo",
    .lettering = {.shade = "░", .top = {245, 205, 135}, .bottom = {245, 205, 135},
        .shadow = {110, 70, 160}}, // sandstone against a violet dusk
    .urban = 0.1,
    .ground = {{0.3, 0.22, 0.1}, {0.09, 0.15, 0.06}, {0.14, 0.12, 0.09}},
    // The Nile runs beside the groves.
    .drop = {.color = {0.03, 0.08, 0.1}, .depth = 4, .water = 1, .sides = {0, 2, 0}},
    .sky = {.dusk = {0.3, 0.13, 0.22}, .stars = 8, .aircraft = 2, .ridge_base = 0.006, .ridge_height = 0.015,
        .horizon = cairo_horizon, .heavens = cairo_heavens},
    .roadside = cairo_roadside, .no_rain = 1, .no_snow = 1};
