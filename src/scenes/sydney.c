// Sydney. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"
#include "../scenery.h"

static const Vec GUM_GREEN = {0.17, 0.26, 0.17};

// One segment of one side of the harbor bridge: a great steel arch that
// the road runs through. Each side has an upper and a lower chord braced
// together, the deck hangs from it, and beams tie the two sides overhead.
// A stone pylon stands at each end of the span, in the water `drop` meters
// below.
static void harbour_bridge(Frame *f, World *w, int i, int side, double drop) {
    enum { SPAN = 80 }; // segments from pylon to pylon
    static const Vec GIRDER = {0.5, 0.52, 0.55}, STONE = {0.4, 0.34, 0.26};
    const double rise = 42, depth = 5, x = across(w, side, DECK_EDGE + 0.6);
    Pose a = segment(w, i), b = segment(w, i + 1);
    int k = i % SPAN;
    double from = rise * 4.0 * k * (SPAN - k) / (SPAN * SPAN);
    double to = rise * 4.0 * (k + 1) * (SPAN - k - 1) / (SPAN * SPAN);
    for (int chord = 0; chord < 2; chord++) { // the upper chord, then the lower
        double lift = chord ? 0 : depth;
        quad(f, place(a, x, from + lift, 0), place(b, x, to + lift, 0), place(b, x, to + lift + 0.9, 0),
             place(a, x, from + lift + 0.9, 0), GIRDER, 1.2);
    }
    box(f, a, (Vec){x - 0.15, from, -0.15}, (Vec){x + 0.15, from + depth, 0.15}, GIRDER, 0.3);
    if (k % 3 == 0) // a hanger down to the deck
        box(f, a, (Vec){x - 0.07, 0, -0.07}, (Vec){x + 0.07, from, 0.07}, GIRDER, 0);
    if (side < 0 && k % 4 == 0 && from > 9) // a beam overhead, from one arch to the other
        box(f, a, (Vec){across(w, -1, DECK_EDGE + 0.6), from, -0.3},
            (Vec){across(w, 1, DECK_EDGE + 0.6), from + 0.7, 0.3}, GIRDER, 0.3);
    if (k == 0) {
        box(f, a, (Vec){x - 3, -drop, -4}, (Vec){x + 3, 30, 4}, STONE, 0.3);
        box(f, a, (Vec){x - 2.2, 30, -3}, (Vec){x + 2.2, 34, 3}, STONE, 0.3);
    }
}

// Sydney: gum trees, terraced houses under iron roofs, towers of glass, the
// harbor on the right with its ferries, and the bridge that carries the
// road over it. The opera house stands across the water.
static void sydney_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle TERRACE = {
        .wall = {0.3, 0.2, 0.15}, .roof = {0.25, 0.27, 0.3}, .window = {1.0, 0.85, 0.6},
        .half_width = 5, .half_depth = 5.5, .min_height = 6, .extra_height = 3, .roof_height = 1.5,
        .roof_inset = 0.5, .lit = 0.5};
    static const BuildingStyle GLASS_TOWER = {
        .wall = {0.08, 0.11, 0.14}, .window = {0.8, 0.9, 1.0}, .half_width = 5.5, .half_depth = 6,
        .min_height = 18, .extra_height = 40, .lit = 0.5};
    if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
    if (falls_away(w, i, side)) {
        deck_edge(f, w, i, side);
        if (kind == WILD) harbour_bridge(f, w, i, side, w->scene->drop.depth);
        boats(f, w, i, side, 0.5);
    } else if (kind == OPEN) {
        if (i % 4 == 0) building(f, w, beside(w, i, side, 16 + 4 * rnd(w, i, side, 6)), i, side, &TERRACE);
        plant(f, w, i, side, &(Planting){&BROADLEAF, GUM_GREEN, 1, 0.15, 28, 0});
        plant(f, w, i, side, &(Planting){&SHRUB, GUM_GREEN, 1, 0.3, 8.5, 20});
    } else if (i % 5 == 0) {
        building(f, w, beside(w, i, side, 17 + 5 * rnd(w, i, side, 6)), i, side, &GLASS_TOWER);
    }
}

// The Opera House from the side, on its wide podium of steps: three shells
// like sails that lean toward the harbor, each higher than the one before
// it, and a fourth that leans back toward the city and meets the highest
// foot to foot. A shell is ribbed with tiles from its foot to its ridge,
// bright along its rim, and closed under its lip by a wall of lit glass.
typedef struct { double at, height, facing; } Sail; // where its lip is, and which way that points

// Whether (x, up) is on `sail`, standing on the podium, and its color there.
static int on_sail(Sail sail, double x, double up, Vec *color) {
    static const Vec TILE = {1.25, 1.2, 1.1}, GLASS = {1.1, 0.7, 0.3}, MULLION = {0.25, 0.17, 0.1};
    double h = sail.height, along = (x - sail.at) * sail.facing;
    double back = 0.8 * h, front = 0.2 * h; // a long curved ridge behind the lip, a steep drop before it
    if (up > h || along <= -back || along >= front) return 0;
    double top = along < 0 ? h * sqrt(1 - along * along / (back * back)) : h * (1 - along / front);
    if (up > top) return 0;
    if (up > top - 0.004) { // the rim
        *color = TILE;
    } else if (along > -0.22 * h && up < 0.72 * h) { // the glass under the lip
        *color = fmod(along / h * 24 + 8, 1) < 0.25 ? MULLION : GLASS;
    } else { // tiles, in ribs that fan out from the foot of the shell
        double fan = atan2(up, along + back) * 12;
        *color = mul(TILE, fan - floor(fan) < 0.2 ? 0.47 : 0.6);
    }
    return 1;
}

static int opera_house(double x, double up, Vec *color) {
    // The highest first: where two overlap, the lip of the higher is in front.
    static const Sail SAILS[] = {{-0.016, 0.085, -1}, {-0.061, 0.058, -1}, {-0.096, 0.036, -1}, {0.092, 0.052, 1}};
    static const Vec GRANITE = {0.42, 0.33, 0.27}, DOORS = {1.0, 0.7, 0.35};
    const double podium = 0.012, half = 0.14;
    if (fabs(x) >= half || up > podium + 0.085) return 0;
    if (up < podium) { // steps across the middle, lit doors at the ends, a sea wall below
        int step = fabs(x) < 0.07 && fmod(up / podium * 6, 1) < 0.3;
        int door = up > 0.3 * podium && up < 0.7 * podium && fabs(x) > 0.075 && fmod(fabs(x) * 160, 1) < 0.45;
        *color = door ? DOORS : mul(GRANITE, up < 0.2 * podium ? 0.5 : step ? 1.25 : 0.85);
        return 1;
    }
    for (int k = 0; k < 4; k++)
        if (on_sail(SAILS[k], x, up - podium, color)) return 1;
    return 0;
}

static int sydney_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    return opera_house(v->across / 1.3, v->up / 1.3, lit) || boat_lamps(v, lit) ||
           downtown(v->across - 0.45, v->up, 0.25, 0.09, lit);
}

// Ground colors are per Biome: wild, open, town.
Scene SYDNEY = {
    .key = "sydney", .name = "Sydney",
    .lettering = {.top = {255, 255, 255}, .bottom = {60, 170, 230}}, // sails over harbor blue
    .left_hand = 1, .urban = 0.1,
    .ground = {{0.07, 0.12, 0.07}, {0.07, 0.12, 0.07}, {0.08, 0.08, 0.09}},
    // The harbor: under the bridge, then on the right.
    .drop = {.color = {0.03, 0.08, 0.16}, .depth = 30, .water = 1, .sides = {3, 2, 0}},
    .sky = {.dusk = {0.3, 0.16, 0.25}, .stars = 5, .aircraft = 4, .fireworks = 10, .ridge_base = 0.008, .ridge_height = 0.02,
        .horizon = sydney_horizon},
    .roadside = sydney_roadside, .no_snow = 1};
