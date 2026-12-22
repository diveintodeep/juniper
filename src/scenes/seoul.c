// Seoul. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"
#include "../scenery.h"

// One segment of one side of a bridge: a lit steel arch with hangers over
// the pavement and, under the start of each arch, a pier standing in the
// water `drop` meters below.
static void bridge_arch(Frame *f, World *w, int i, int side, double drop) {
    enum { SPAN = 24 }; // segments per arch
    const double rise = 13, x = across(w, side, 6.9);
    Pose a = segment(w, i), b = segment(w, i + 1);
    int k = i % SPAN;
    double from = rise * 4.0 * k * (SPAN - k) / (SPAN * SPAN);
    double to = rise * 4.0 * (k + 1) * (SPAN - k - 1) / (SPAN * SPAN);
    quad(f, place(a, x, from, 0), place(b, x, to, 0), place(b, x, to + 0.8, 0),
         place(a, x, from + 0.8, 0), NEON[i / SPAN % NEON_COUNT], 1.2);
    if (k % 2 == 0)
        box(f, a, (Vec){x - 0.08, 0, -0.08}, (Vec){x + 0.08, from, 0.08}, STEEL, 0);
    if (k == 0 && side < 0)
        box(f, a, (Vec){across(w, -1, 6.5), -drop, -1.5}, (Vec){across(w, 1, 6.5), -1.6, 1.5},
            CONCRETE, 0);
}

// Seoul: a riverside expressway with the Han River on the right and
// apartment blocks on the left, crossing the river on a bridge now and
// then. Cruise boats lie on the water.
static void seoul_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    // Slab apartment blocks, side by side, most windows lit.
    static const BuildingStyle APARTMENT = {
        .wall = {0.3, 0.3, 0.31}, .window = {1.0, 0.9, 0.7}, .half_width = 5.5, .half_depth = 13,
        .min_height = 38, .extra_height = 22, .lit = 0.6};
    const double drop = w->scene->drop.depth;
    if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
    if (!falls_away(w, i, side)) {
        plant(f, w, i, side, &(Planting){&BROADLEAF, LEAF, 1, 0.2, 9, 0});
        for (int row = 0; row < 2; row++)
            if (i % 12 == 6 * row)
                building(f, w, beside(w, i, side, 28 + 28 * row), i + row, side, &APARTMENT);
        return;
    }
    deck_edge(f, w, i, side);
    if (kind == WILD) bridge_arch(f, w, i, side, drop);
    boats(f, w, i, side, 0.2);
}

// A round hill with a broadcasting tower on top: a concrete shaft, a round
// pod of lit decks, and over it a red and white mast with a beacon. Its
// lights slowly change color. Sets `outline` to the hill's elevation;
// returns whether the direction hits the tower.
static int hill_tower(double across, double up, double time, double *outline, Vec *color) {
    const double top = 0.075, pod_low = 0.05, pod_high = 0.08, mast_high = 0.15;
    *outline = top * fmax(0, 1 - across * across / (0.3 * 0.3));
    double above = up - top, off = fabs(across);
    if (above <= 0 || above >= mast_high) return 0;
    double phase = time * 0.2;
    Vec glow = {0.6 + 0.4 * sin(phase), 0.6 + 0.4 * sin(phase + 2.1), 0.6 + 0.4 * sin(phase + 4.2)};
    if (above < pod_low) { // the shaft, lit from below
        if (off >= 0.0055) return 0;
        *color = mul(glow, 0.45 + 0.5 * above / pod_low);
    } else if (above < pod_high) { // the pod: widest in the middle, a dark band between its decks
        double in_pod = (above - pod_low) / (pod_high - pod_low);
        if (off >= 0.008 + 0.013 * sin(in_pod * 3.14159)) return 0;
        int deck = fmod(in_pod * 3, 1) > 0.3;
        *color = deck ? mul(glow, 1.7) : (Vec){0.06, 0.06, 0.08};
    } else { // the mast, thinner toward the tip
        double in_mast = (above - pod_high) / (mast_high - pod_high);
        if (off >= 0.004 - 0.0025 * in_mast) return 0;
        *color = in_mast > 0.93 ? (Vec){2.4, 0.5, 0.4} // the beacon
               : (int)(in_mast * 6) % 2 ? (Vec){0.85, 0.85, 0.8} : (Vec){0.9, 0.2, 0.12};
    }
    return 1;
}

// A very tall tower far up the river: glass that tapers in a curve to a
// lit crown, with a seam of light up its middle.
static int tall_tower(double across, double up, Vec *color) {
    const double height = 0.2, half_base = 0.014;
    double t = up / height;
    if (t >= 1) return 0;
    double half = half_base * (1 - 0.8 * pow(t, 1.7));
    if (fabs(across) >= half) return 0;
    int seam = fabs(across) < 0.0012, floors = scatter(floor(up * 300), floor(across / half * 3)) < 0.5;
    *color = t > 0.9 ? (Vec){1.5, 1.6, 1.8} : seam ? (Vec){1.0, 1.1, 1.3}
           : floors ? (Vec){0.38, 0.46, 0.62} : (Vec){0.07, 0.09, 0.14};
    return 1;
}

static int seoul_horizon(const SkyView *v, double *ridge, Vec *lit) {
    static const double TALL_TOWER_SIDE = 0.62; // rad, to the right of the hill
    double hill;
    if (hill_tower(v->across, v->up, v->time, &hill, lit)) return 1;
    *ridge = fmax(*ridge, hill);
    if (skyline(v->azimuth, v->up, lit)) return 1;
    return tall_tower(v->across - TALL_TOWER_SIDE, v->up, lit);
}

// Ground colors are per Biome: wild, open, town.
Scene SEOUL = {
    .key = "seoul", .name = "Seoul",
    .lettering = {.top = {255, 75, 90}, .bottom = {70, 150, 255}}, // red over blue
    .ground = {{0.05, 0.12, 0.06}, {0.05, 0.12, 0.06}, {0.05, 0.12, 0.06}},
    .drop = {.color = {0.03, 0.08, 0.17}, .depth = 11, .water = 1, .sides = {3, 2, 2}},
    .sky = {.dusk = {0.3, 0.16, 0.2}, .stars = 2, .aircraft = 4, .fireworks = 10, .ridge_base = 0.02, .ridge_height = 0.05,
        .horizon = seoul_horizon},
    .roadside = seoul_roadside};
