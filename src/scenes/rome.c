// Rome. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"
#include "../scenery.h"

static const Vec PINE_GREEN = {0.08, 0.2, 0.09}, MARBLE = {0.6, 0.56, 0.48};

// Stone pine: a tall bare trunk under a wide crown like an umbrella.
static void stone_pine(Frame *f, Pose pose, double scale, double variety, Vec color) {
    static const Ring CROWN[] = {{6.4, 0.0}, {6.6, 3.4}, {7.4, 3.6}, {8.3, 2.4}, {8.7, 0.0}};
    static const Ring TRUNK[] = {{0, 0.3}, {6.6, 0.18}};
    lathe(f, pose, TRUNK, 2, scale, 0, BARK);
    lathe(f, pose, CROWN, 5, scale, variety * TWO_PI, shade(color, variety));
}

// Cypress: a dark, narrow flame of a tree.
static void cypress(Frame *f, Pose pose, double scale, double variety, Vec color) {
    static const Ring FLAME[] = {{0, 0.3}, {1.0, 0.9}, {4.5, 0.8}, {9, 0.0}};
    lathe(f, pose, FLAME, 4, scale, variety * TWO_PI, shade(color, variety));
}

// A column left standing from a temple, whole or broken off.
static void column(Frame *f, Pose pose, double height) {
    box(f, pose, (Vec){-0.6, 0, -0.6}, (Vec){0.6, 0.4, 0.6}, MARBLE, 0.3);
    lathe(f, pose, (Ring[]){{0.4, 0.42}, {height, 0.36}}, 2, 1, 0, MARBLE);
}

// A temple: a row of columns on a platform, under a gable, before a hall.
static void temple(Frame *f, Pose pose, int side) {
    const double front = -side * 5.0; // the columns face the road
    box(f, pose, (Vec){-6, 0, -8}, (Vec){6, 1, 8}, MARBLE, 0.3);
    box(f, pose, (Vec){fmin(front * 0.4, -front), 1, -6.5}, (Vec){fmax(front * 0.4, -front), 8, 6.5},
        (Vec){0.4, 0.36, 0.3}, 0.2);
    for (int k = 0; k < 6; k++)
        lathe(f, pose_at(place(pose, front, 1, -6.5 + 2.6 * k), pose.heading), (Ring[]){{0, 0.5}, {7, 0.42}},
              2, 1, 0, MARBLE);
    box(f, pose, (Vec){-5.6, 8, -7.3}, (Vec){5.6, 8.8, 7.3}, MARBLE, 0.3);
    loft(f, pose, (Rect){{0, 8.8, 0}, 5.6, 7.3}, (Rect){{0, 11.2, 0}, 5.6, 0.1}, MARBLE, 0.3);
}

// One segment of an aqueduct that runs along the road: tall piers, an
// arch between each pair, and the water channel on top.
static void aqueduct(Frame *f, World *w, int i, int side) {
    static const Vec STONE = {0.42, 0.33, 0.22};
    enum { BAY = 3 }; // segments from pier to pier
    Pose a = beside(w, i, side, 30);
    int k = i % BAY;
    box(f, a, (Vec){-1.2, 12.5, 0}, (Vec){1.2, 15, SEGMENT}, STONE, 0.3);
    if (k == 0) box(f, a, (Vec){-1.2, 0, -0.9}, (Vec){1.2, 12.5, 0.9}, STONE, 0.3);
    // The arch is rounded off with a block in each corner under the channel.
    if (k == 0) box(f, a, (Vec){-1.2, 10.5, 0.9}, (Vec){1.2, 12.5, 2.2}, STONE, 0.3);
    if (k == BAY - 1) box(f, a, (Vec){-1.2, 10.5, 0.8}, (Vec){1.2, 12.5, 2.1}, STONE, 0.3);
}

// A triumphal arch standing across the road, one opening over each
// carriageway; `pose` is on the centerline.
static void triumphal_arch(Frame *f, const World *w, Pose pose) {
    double left = across(w, -1, 8.2), right = across(w, 1, 8.2);
    double median = median_side(w) * OPPOSITE_ROAD / 2;
    double pier[3] = {left, median, right}, half[3] = {1.6, 1.0, 1.6};
    for (int k = 0; k < 3; k++)
        box(f, pose, (Vec){pier[k] - half[k], 0, -2}, (Vec){pier[k] + half[k], 9.5, 2}, MARBLE, 0.35);
    box(f, pose, (Vec){left - 1.6, 9.5, -2}, (Vec){right + 1.6, 14, 2}, MARBLE, 0.35);
    box(f, pose, (Vec){left - 2, 14, -2.3}, (Vec){right + 2, 14.6, 2.3}, MARBLE, 0.35);
}

// An obelisk on a pedestal.
static void obelisk(Frame *f, Pose pose) {
    static const Vec GRANITE = {0.45, 0.3, 0.24};
    box(f, pose, (Vec){-1, 0, -1}, (Vec){1, 2, 1}, MARBLE, 0.3);
    loft(f, pose, (Rect){{0, 2, 0}, 0.7, 0.7}, (Rect){{0, 14, 0}, 0.4, 0.4}, GRANITE, 0.3);
    loft(f, pose, (Rect){{0, 14, 0}, 0.4, 0.4}, (Rect){{0, 15, 0}, 0.02, 0.02}, GRANITE, 0.3);
}

// A fountain: a round basin and a lit jet of water.
static void fountain(Frame *f, Pose pose) {
    lathe(f, pose, (Ring[]){{0, 2.6}, {0.8, 2.8}, {0.8, 2.4}, {0.5, 0.5}, {1.8, 0.4}, {1.8, 1.0}, {2.0, 0.0}},
          7, 1, 0, MARBLE);
    box(f, pose, (Vec){-0.12, 2, -0.12}, (Vec){0.12, 4.2, 0.12}, (Vec){0.6, 0.85, 1.0}, 2);
}

// Rome: stone pines along the road; ochre houses under tiled roofs, with
// obelisks and fountains before them; among cypresses a temple and the
// columns of others; an aqueduct along the far side of the road; and now
// and then a triumphal arch across it. The Colosseum and a great dome
// stand on the horizon.
static void rome_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle PALAZZO = {
        .wall = {0.42, 0.27, 0.13}, .roof = {0.4, 0.16, 0.08}, .window = {1.0, 0.8, 0.45},
        .half_width = 5.5, .half_depth = 7, .min_height = 11, .extra_height = 7, .roof_height = 1.6,
        .roof_inset = 0.5, .lit = 0.4};
    if (i % 4 == 1) stone_pine(f, beside(w, i, side, 8.8), 0.95, rnd(w, i, side, 3), PINE_GREEN);
    if (i % 200 == 100 && side < 0) triumphal_arch(f, w, segment(w, i));
    if (side < 0 && kind != TOWN) aqueduct(f, w, i, side);
    if (kind == WILD) { // ruins among cypresses
        plant(f, w, i, side, &(Planting){cypress, PINE_GREEN, 2, 0.3, 12, 0});
        if (i % 60 == 40 && side > 0) temple(f, beside(w, i, side, 21), side);
        if (i % 30 < 8 && i % 2 == 0) // a row of columns, some broken off
            column(f, beside(w, i, side, 14), rnd(w, i, side, 30) < 0.6 ? 8 : 2 + 4 * rnd(w, i, side, 31));
    } else if (kind == OPEN) {
        plant(f, w, i, side, &(Planting){stone_pine, PINE_GREEN, 2, 0.3, 14, 0});
        plant(f, w, i, side, &(Planting){cypress, PINE_GREEN, 1, 0.15, 12, 20});
    } else {
        if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
        if (side > 0 && i % 2) return; // fewer roofs toward the Colosseum
        if (i % 4 == 0) building(f, w, beside(w, i, side, 17 + 4 * rnd(w, i, side, 6)), i, side, &PALAZZO);
        if (i % 48 == 14) obelisk(f, beside(w, i, side, 9.6));
        if (i % 48 == 38) fountain(f, beside(w, i, side, 10));
    }
}

// The Colosseum, lit from within. Its outer wall is four stories: three of
// arches between half-columns, each under a cornice, and a plain attic of
// pilasters, small windows and corbels. It still stands on one side only,
// where it ends in a sloping brick buttress; beyond that the lower inner
// wall shows, a ring further in and darker, with arches of its own.
static int colosseum(double x, double up, Vec *color) {
    static const Vec STONE = {0.6, 0.48, 0.33}, BRICK = {0.5, 0.3, 0.2};
    static const Vec GLOW = {1.3, 0.75, 0.25}, UNLIT = {0.1, 0.07, 0.04};
    const double half = 0.15, steps = 0.002, story = 0.019;
    const double outer_top = steps + 4 * story, inner_top = steps + 2.7 * story;
    const double wall_end = 0.03, buttress_lean = 0.22; // the buttress is wider at its foot
    if (fabs(x) >= half || up > outer_top) return 0;
    double buttress_end = wall_end + (outer_top - up) * buttress_lean;
    int outer = x < wall_end, buttress = !outer && x < buttress_end;
    if (!outer && !buttress && up > inner_top) return 0;
    double turn = asin(x / half); // the wall curves away toward its ends
    double facing = 0.45 + 0.55 * cos(turn);
    if (up < steps) {
        *color = mul(STONE, 0.5 * facing);
        return 1;
    }
    if (buttress) {
        *color = mul(BRICK, 0.7 * facing);
        return 1;
    }
    // The inner wall has three lower stories, and its bays do not line up
    // with those of the outer wall.
    double height = outer ? story : (inner_top - steps) / 3, shade = outer ? 1 : 0.7;
    double bay = turn / (TWO_PI / 4) * (outer ? 13 : 11) + (outer ? 0 : 0.5);
    double off_middle = fabs(bay - floor(bay) - 0.5);
    double level = (up - steps) / height, in_story = level - floor(level);
    int attic = outer && level >= 3;
    Vec stone = mul(STONE, shade * facing);
    if (in_story > 0.88) { // cornice; under the top one a row of corbels
        int corbel = attic && fmod(bay * 4, 1) < 0.5;
        *color = mul(stone, corbel ? 0.85 : 1.3);
    } else if (off_middle > 0.42) { // a half-column, or on the attic a pilaster
        *color = mul(stone, 1.18);
    } else if (attic) { // a small window in every other bay
        int window = (int)floor(bay) % 2 == 0 && off_middle < 0.12 && in_story > 0.35 && in_story < 0.6;
        *color = window ? UNLIT : stone;
    } else {
        double arch_width = in_story < 0.5 ? 0.3 : 0.3 * sqrt(fmax(0, 1 - pow((in_story - 0.5) / 0.28, 2)));
        int opening = in_story > 0.1 && in_story < 0.78 && off_middle < arch_width;
        int dark = scatter(floor(bay) + 40 * outer, floor(level)) < 0.12; // not every arch is lit
        *color = !opening ? stone : dark ? UNLIT : mul(GLOW, shade);
    }
    return 1;
}

// A great dome on a drum, with a lantern on top.
static int great_dome(double x, double up, Vec *color) {
    const double drum = 0.03;
    int on_drum = fabs(x) < 0.032 && up < drum;
    int on_dome = pow(x / 0.03, 2) + pow((up - drum) / 0.04, 2) < 1 && up >= drum;
    int on_lantern = fabs(x) < 0.004 && up < 0.085;
    *color = mul((Vec){0.62, 0.66, 0.7}, on_drum ? 0.7 : 1 - 0.5 * fabs(x) / 0.03);
    return on_drum || on_dome || on_lantern;
}

static int rome_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    return colosseum(v->across / 1.4, v->up / 1.4, lit) || great_dome(v->across - 0.34, v->up, lit);
}

// Ground colors are per Biome: wild, open, town.
Scene ROME = {
    .key = "rome", .name = "Rome",
    .lettering = {.top = {255, 200, 120}, .bottom = {170, 50, 40}}, // ochre over brick red
    .urban = 0.2,
    .ground = {{0.09, 0.13, 0.06}, {0.08, 0.13, 0.05}, {0.1, 0.09, 0.08}},
    .sky = {.dusk = {0.5, 0.24, 0.14}, .stars = 5, .ridge_base = 0.01, .ridge_height = 0.025,
        .horizon = rome_horizon},
    .roadside = rome_roadside};
