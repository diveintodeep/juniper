// Nairobi. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"

// Acacia: a bare trunk under a wide, flat crown.
static void acacia(Frame *f, Pose pose, double scale, double variety, Vec color) {
    static const Ring CROWN[] = {{3.5, 0.0}, {3.8, 3.3}, {4.4, 3.7}, {4.9, 2.4}, {5.1, 0.0}};
    static const Ring TRUNK[] = {{0, 0.28}, {3.7, 0.16}};
    lathe(f, pose, TRUNK, 2, scale, 0, BARK);
    lathe(f, pose, CROWN, 5, scale, variety * TWO_PI, shade(color, variety));
}

static void giraffe(Frame *f, Pose pose) {
    static const Vec HIDE = {0.62, 0.45, 0.18};
    for (int leg = 0; leg < 4; leg++) {
        double x = leg % 2 ? 0.35 : -0.35, z = leg / 2 ? 0.75 : -0.75;
        box(f, pose, (Vec){x - 0.12, 0, z - 0.12}, (Vec){x + 0.12, 1.9, z + 0.12}, HIDE, 0);
    }
    box(f, pose, (Vec){-0.45, 1.9, -1.0}, (Vec){0.45, 2.8, 1.0}, HIDE, 0);
    loft(f, pose, (Rect){{0, 2.7, 0.8}, 0.22, 0.26}, (Rect){{0, 5.1, 1.7}, 0.15, 0.18}, HIDE, 0);
    box(f, pose, (Vec){-0.18, 5.0, 1.5}, (Vec){0.18, 5.4, 2.3}, HIDE, 0);
}

static void elephant(Frame *f, Pose pose) {
    static const Vec SKIN = {0.36, 0.34, 0.33};
    for (int leg = 0; leg < 4; leg++) {
        double x = leg % 2 ? 0.65 : -0.65, z = leg / 2 ? 1.0 : -1.1;
        box(f, pose, (Vec){x - 0.3, 0, z - 0.3}, (Vec){x + 0.3, 1.5, z + 0.3}, SKIN, 0);
    }
    box(f, pose, (Vec){-1.0, 1.4, -1.6}, (Vec){1.0, 3.1, 1.4}, SKIN, 0);
    box(f, pose, (Vec){-0.7, 1.9, 1.4}, (Vec){0.7, 3.2, 2.4}, SKIN, 0);
    box(f, pose, (Vec){-0.2, 0.4, 2.4}, (Vec){0.2, 2.3, 2.8}, SKIN, 0);
    box(f, pose, (Vec){-1.5, 2.0, 1.3}, (Vec){1.5, 3.1, 1.5}, SKIN, 0); // ears
}

// Nairobi: the dry grassland at the city's edge, with acacias, giraffes and
// elephants and now and then a thatched lodge; the city stands on the horizon.
static void nairobi_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle LODGE = {
        .wall = {0.3, 0.2, 0.1}, .roof = {0.42, 0.33, 0.14}, .window = {1.0, 0.75, 0.4},
        .half_width = 4, .half_depth = 4.5, .min_height = 3, .extra_height = 0.5, .roof_height = 3,
        .roof_inset = 0.9, .lit = 0.6};
    static const Vec ACACIA_GREEN = {0.17, 0.25, 0.07}, DRY_GRASS = {0.3, 0.26, 0.1};
    plant(f, w, i, side, &(Planting){acacia, ACACIA_GREEN, 2, kind == WILD ? 0.3 : 0.07, 10, 0});
    plant(f, w, i, side, &(Planting){shrub, DRY_GRASS, 1, 0.25, 8.5, 10});
    if (kind == TOWN) {
        if (i % 9 == 0) building(f, w, beside(w, i, side, 18 + 8 * rnd(w, i, side, 6)), i, side, &LODGE);
        return;
    }
    if (rnd(w, i, side, 30) < 0.06) {
        Pose spot = beside(w, i, side, 10 + 38 * rnd(w, i, side, 31));
        spot = turned(spot, TWO_PI * rnd(w, i, side, 32));
        if (rnd(w, i, side, 33) < 0.55) giraffe(f, spot);
        else elephant(f, spot);
    }
}

static int nairobi_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    return downtown(v->across - 0.42, v->up, 0.3, 0.1, lit);
}

// A big red sun resting on the horizon.
static Vec nairobi_heavens(const SkyView *v, Vec color) {
    if (hypot(v->across, v->up - 0.035) > 0.075) return color;
    return lerp((Vec){1.6, 0.25, 0.05}, (Vec){1.8, 0.75, 0.15}, v->up / 0.11);
}

// Ground colors are per Biome: wild, open, town.
Scene NAIROBI = {
    .key = "nairobi", .name = "Nairobi",
    .lettering = {.top = {255, 220, 100}, .bottom = {230, 90, 40}}, // dry grass over red earth
    .left_hand = 1, .urban = -0.6,
    .ground = {{0.2, 0.17, 0.06}, {0.24, 0.2, 0.07}, {0.2, 0.17, 0.06}},
    .sky = {.dusk = {0.9, 0.35, 0.1}, .stars = 10, .ridge_base = 0.01, .ridge_height = 0.025,
        .horizon = nairobi_horizon, .heavens = nairobi_heavens},
    .roadside = nairobi_roadside, .no_snow = 1};
