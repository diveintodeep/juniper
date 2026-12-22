// Las Vegas. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"

// Saguaro cactus: a column with two raised arms.
static void cactus(Frame *f, Pose pose, double scale) {
    static const Vec GREEN = {0.12, 0.3, 0.13};
    double h = 5 * scale, r = 0.32 * scale;
    box(f, pose, (Vec){-r, 0, -r}, (Vec){r, h, r}, GREEN, 0);
    for (int arm = -1; arm <= 1; arm += 2) {
        double out = arm * 1.3 * scale, low = h * (0.4 + 0.08 * arm), a = r * 0.75;
        box(f, pose, (Vec){fmin(0, out), low, -a}, (Vec){fmax(0, out), low + 2 * a, a}, GREEN, 0);
        box(f, pose, (Vec){out - a, low, -a}, (Vec){out + a, low + h * 0.35, a}, GREEN, 0);
    }
}

// Rock colors of the canyon, from the oldest layer up.
static const Vec STRATA[] = {
    {0.3, 0.1, 0.06}, {0.42, 0.2, 0.1}, {0.34, 0.13, 0.07}, {0.48, 0.27, 0.14}};

// Flat-topped rock standing alone, in three moonlit layers.
static void butte(Frame *f, Pose pose, double scale) {
    static const struct { double y, half; } TIER[] = {{0, 15}, {9, 10}, {18, 8.5}, {26, 8}};
    for (int k = 0; k < 3; k++)
        loft(f, pose, (Rect){{0, TIER[k].y * scale, 0}, TIER[k].half * scale, TIER[k].half * scale},
             (Rect){{0, TIER[k + 1].y * scale, 0}, TIER[k + 1].half * scale,
                    TIER[k + 1].half * scale}, STRATA[k + 1], 0.55);
}

// Las Vegas: red desert of cactus and buttes, in places with a canyon
// falling away on the right and its far wall across it, and the Strip:
// hotel towers behind palms and neon signs.
static void las_vegas_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle HOTEL = {
        .wall = {0.13, 0.1, 0.14}, .window = {1.0, 0.75, 0.4}, .half_width = 7, .half_depth = 7,
        .min_height = 18, .extra_height = 42, .lit = 0.7, .neon = 1};
    if (kind == TOWN && !falls_away(w, i, side)) {
        if (i % 6 == 0) building(f, w, beside(w, i, side, 19 + 5 * rnd(w, i, side, 6)), i, side, &HOTEL);
        if (i % 6 == 3) sign_board(f, w, i, side);
        if (i % 3 == 1) tree(f, &PALM, beside(w, i, side, 8.4), 0.8, rnd(w, i, side, 3), PALM_GREEN);
        if (i % 8 == 0) street_lamp(f, beside(w, i, side, 6.8), side);
        return;
    }
    if (!falls_away(w, i, side)) {
        if (rnd(w, i, side, 30) < 0.12)
            cactus(f, beside(w, i, side, 9 + 30 * rnd(w, i, side, 31)), 0.7 + 0.7 * rnd(w, i, side, 32));
        if (rnd(w, i, side, 33) < 0.025)
            butte(f, beside(w, i, side, 45 + 70 * rnd(w, i, side, 34)), 0.6 + 0.8 * rnd(w, i, side, 35));
        plant(f, w, i, side, &(Planting){&SHRUB, (Vec){0.2, 0.22, 0.14}, 1, 0.2, 9, 0});
        return;
    }
    deck_edge(f, w, i, side);
    // The far wall in four moonlit layers, and the plateau behind its rim.
    const double rim = 40, drop = w->scene->drop.depth, x = across(w, side, rim);
    Pose a = segment(w, i), b = segment(w, i + 1);
    for (int k = 0; k < 4; k++) {
        double low = -drop + k * drop / 4, high = low + drop / 4;
        quad(f, place(a, x, low, 0), place(b, x, low, 0), place(b, x, high, 0),
             place(a, x, high, 0), STRATA[k], 2.6);
    }
    // The plateau stays narrower than the tightest curve, or on a bend
    // toward the canyon its segments would cross and cover the wall.
    double far = across(w, side, rim + 50);
    quad(f, place(a, x, 0, 0), place(a, far, 0, 0), place(b, far, 0, 0), place(b, x, 0, 0),
         w->scene->ground[kind], 0);
}

// A pyramid of black glass, lit along its edges and up the corner that
// faces the road. The beam stands on its tip.
static int pyramid(double x, double up, Vec *color) {
    const double half_base = 0.085, height = 0.08;
    double half = half_base * (1 - up / height);
    if (up >= height || fabs(x) >= half) return 0;
    int edge = half - fabs(x) < 0.005 || fabs(x) < 0.002;
    // The face to the left of the corner catches the light of the Strip.
    *color = edge ? (Vec){1.5, 1.15, 0.55} : x < 0 ? (Vec){0.16, 0.12, 0.1} : (Vec){0.05, 0.045, 0.06};
    return 1;
}

// A slim tower on spread legs that flares into a pod of lit decks, with
// a mast and a red beacon over it.
static int pod_tower(double x, double up, double time, Vec *color) {
    const double pod_low = 0.17, pod_high = 0.198, mast_high = 0.245;
    double off = fabs(x);
    if (up >= mast_high) return 0;
    if (up < pod_low) { // the shaft
        if (off >= 0.0045 + 0.012 * pow(1 - up / pod_low, 5)) return 0;
        *color = (Vec){0.5, 0.5, 0.58};
    } else if (up < pod_high) { // the pod, widest a third of the way up
        double in_pod = (up - pod_low) / (pod_high - pod_low);
        if (off >= 0.006 + 0.012 * sin(pow(in_pod, 0.7) * 3.14159)) return 0;
        *color = fmod(in_pod * 3, 1) > 0.35 ? (Vec){1.5, 1.2, 0.7} : (Vec){0.3, 0.1, 0.4};
    } else { // the mast
        if (off >= 0.002) return 0;
        int beacon = up > mast_high - 0.006 && fmod(time, 1.6) < 0.8;
        *color = beacon ? (Vec){2.4, 0.4, 0.3} : (Vec){0.7, 0.7, 0.75};
    }
    return 1;
}

// A great wheel on its legs: a rim of colored light that turns slowly,
// cabins round it and thin spokes to the hub.
static int great_wheel(double x, double up, double time, Vec *color) {
    const double hub = 0.062, radius = 0.052;
    double from_hub = hypot(x, up - hub), angle = atan2(up - hub, x) + time * 0.04;
    if (from_hub < radius + 0.004) {
        double turn = angle / 6.28318 + 4;
        if (from_hub > radius - 0.004) { // the rim, a cabin in every other place
            *color = mul(NEON[(int)(turn * 4 + time * 0.3) % NEON_COUNT], fmod(turn * 28, 1) < 0.5 ? 1.7 : 0.8);
            return 1;
        }
        if (from_hub < 0.005 || fmod(turn * 14, 1) * from_hub < 0.0022) { // the hub and the spokes
            *color = (Vec){0.5, 0.5, 0.6};
            return 1;
        }
    }
    if (up < hub && fabs(fabs(x) - 0.4 * (hub - up)) < 0.002) { // two legs, apart at the ground
        *color = (Vec){0.4, 0.4, 0.48};
        return 1;
    }
    return 0;
}

// The Strip far off, in front of flat-topped tablelands in three heights:
// the pyramid under its beam, the wheel to one side of it, the tower to
// the other, and hotels between.
static int las_vegas_horizon(const SkyView *v, double *ridge, Vec *lit) {
    *ridge = v->sky->ridge_base + v->sky->ridge_height * floor(v->rolling * 3 + 0.5) / 3;
    return pyramid(v->across, v->up, lit) || great_wheel(v->across - 0.2, v->up, v->time, lit) ||
           pod_tower(v->across + 0.24, v->up, v->time, lit) || downtown(v->across, v->up, 0.4, 0.07, lit);
}

// A beam of light standing straight up from the Strip, and searchlights
// that sweep the sky from its casinos, each at a pace of its own.
static Vec las_vegas_heavens(const SkyView *v, Vec color) {
#define SWEEP .up = 0.03, .lean = 0.55, .reach = 0.55, .light = {0.45, 0.48, 0.6}
    static const Searchlight LIGHTS[] = {{.across = -0.3, .seconds = 20, .ahead = 0, SWEEP},
                                         {.across = 0.14, .seconds = 27, .ahead = 9, SWEEP},
                                         {.across = 0.36, .seconds = 16, .ahead = 5, SWEEP}};
#undef SWEEP
    double off = fabs(v->across) / 0.006;
    if (off < 1) color = add(color, mul((Vec){0.8, 0.85, 1.0}, (1 - off) * exp(-v->up * 2.5)));
    for (int k = 0; k < 3; k++) color = searchlight(&LIGHTS[k], v, color);
    return color;
}

// Ground colors are per Biome: wild, open, town.
Scene LAS_VEGAS = {
    .key = "lasvegas", .name = "Las Vegas",
    .lettering = {.shade = "▒", .top = {255, 250, 220}, .bottom = {255, 190, 40},
        .shadow = {210, 30, 45}}, // bulbs and gold on a red sign
    .urban = 0.1,
    .ground = {{0.24, 0.11, 0.06}, {0.26, 0.13, 0.07}, {0.09, 0.08, 0.09}},
    .drop = {.color = {0.1, 0.045, 0.03}, .depth = 40, .sides = {2, 0, 0}},
    .sky = {.dusk = {0.55, 0.22, 0.1}, .stars = 2, .aircraft = 6, .fireworks = 10, .ridge_base = 0.02, .ridge_height = 0.07,
        .horizon = las_vegas_horizon, .heavens = las_vegas_heavens},
    .roadside = las_vegas_roadside, .no_rain = 1, .no_snow = 1};
