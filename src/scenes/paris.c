// Paris. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"

static void paris_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    // Six floors of cream stone under a steep slate roof, wall to wall.
    static const BuildingStyle HAUSSMANN = {
        .wall = {0.36, 0.33, 0.27}, .roof = {0.1, 0.12, 0.17}, .window = {1.0, 0.82, 0.5},
        .half_width = 4.5, .half_depth = 7.4, .min_height = 19, .extra_height = 2,
        .roof_height = 3.2, .roof_inset = 0.3, .lit = 0.35};
    if (i % 6 == 3) street_lamp(f, beside(w, i, side, 6.8), side);
    if (side > 0) { // a lawn with clipped hedges, open toward the tower
        plant(f, w, i, side, &(Planting){&SHRUB, PLANE_GREEN, 2, 0.3, 9, 0});
    } else if (kind == TOWN) {
        if (i % 5 == 0) building(f, w, beside(w, i, side, 15.5), i, side, &HAUSSMANN);
        if (i % 4 == 1) // a row of plane trees along the pavement
            tree(f, &BROADLEAF, beside(w, i, side, 8.3), 0.95, rnd(w, i, side, 3), PLANE_GREEN);
    } else { // park
        plant(f, w, i, side, &(Planting){&BROADLEAF, PLANE_GREEN, 2, 0.55, 8.5, 0});
    }
}

static const double TOWER_SCALE = 1.25; // how much larger it stands here than a tower does elsewhere

static int paris_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    return tower(v->across / TOWER_SCALE, v->up / TOWER_SCALE, v->time, (Vec){1.0, 0.62, 0.18}, 0,
                 lit); // wrought iron, in gold
}

// The light on the tip of the tower: a thin beam that reaches out to one
// side, draws back, and reaches out to the other as the lamp turns.
static Vec paris_heavens(const SkyView *v, Vec color) {
    static const Vec BEAM = {0.5, 0.47, 0.38};
    double turn = cos(v->time * 0.45), reach = 0.6 * fabs(turn), along = turn < 0 ? -v->across : v->across;
    if (along <= 0 || along >= reach) return color;
    double off = fabs(v->up - TOWER_SCALE * TOWER_HEIGHT) / (0.002 + 0.02 * along);
    return off < 1 ? add(color, mul(BEAM, (1 - off) * (1 - along / reach))) : color;
}

// Ground colors are per Biome: wild, open, town.
Scene PARIS = {
    .key = "paris", .name = "Paris",
    .lettering = {.top = {255, 240, 190}, .bottom = {225, 165, 50}}, // the tower lit in gold
    .urban = 1.0,
    .ground = {{0.06, 0.13, 0.05}, {0.06, 0.13, 0.05}, {0.1, 0.1, 0.11}},
    .sky = {.dusk = {0.45, 0.2, 0.15}, .stars = 4, .fireworks = 10, .ridge_base = 0.008, .ridge_height = 0.02,
        .horizon = paris_horizon, .heavens = paris_heavens},
    .roadside = paris_roadside};
