// Neon City: a city of the far future. See scenes.h.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"
#include "../scenery.h"

static const Vec CYAN = {0.2, 0.95, 1.0}, MAGENTA = {1.0, 0.15, 0.85}, VIOLET = {0.5, 0.25, 1.0};

// A sheet of light hanging in the air: a hologram drawn in scan lines,
// which changes color every few seconds.
static void hologram(Frame *f, World *w, int i, int side) {
    enum { LINES = 9 };
    Pose pose = beside(w, i, side, 10.5);
    Vec color = NEON[((int)(w->time / 3) + i) % NEON_COUNT];
    double low = 9 + 8 * rnd(w, i, side, 7), flicker = 1.6 + 0.6 * sin(w->time * 9 + i);
    for (int line = 0; line < LINES; line++) {
        if ((line + (int)(w->time * 4) + i) % 5 == 0) continue; // a line drops out now and then
        double y = low + 1.1 * line;
        box(f, pose, (Vec){-0.05, y, -3.5}, (Vec){0.05, y + 0.6, 3.5}, color, flicker);
    }
}

// One segment of a track that hangs in the air beside the road on a line
// of light, and the train that runs along it.
static void maglev(Frame *f, World *w, int i, int side) {
    const double height = 12, lap = 540, length = 84, speed = 75;
    Pose a = beside(w, i, side, 13);
    box(f, a, (Vec){-0.6, height - 0.25, 0}, (Vec){0.6, height, SEGMENT}, VIOLET, 1.4);
    double behind = fmod(i * SEGMENT - w->time * speed, lap); // of the train's nose
    if (behind < 0) behind += lap;
    if (behind > length) return;
    box(f, a, (Vec){-1.3, height + 0.2, 0}, (Vec){1.3, height + 2.8, SEGMENT}, (Vec){0.75, 0.8, 0.9}, 0.5);
    box(f, a, (Vec){-1.35, height + 1.5, 0.3}, (Vec){1.35, height + 2.2, SEGMENT - 0.3}, CYAN, 2.2);
}

// A grid of light on the ground: one line across and three along the road.
static void ground_grid(Frame *f, World *w, int i, int side) {
    Pose a = segment(w, i);
    double near = across(w, side, 8.5), far = across(w, side, 48);
    if (i % 3 == 0)
        box(f, a, (Vec){fmin(near, far), 0.02, 0}, (Vec){fmax(near, far), 0.07, 0.14}, CYAN, 0.9);
    for (int line = 1; line <= 3; line++) {
        double x = across(w, side, 8.5 + 13 * line);
        box(f, a, (Vec){x - 0.07, 0.02, 0}, (Vec){x + 0.07, 0.07, SEGMENT}, CYAN, 0.9);
    }
}

// A bridge of glass from tower to tower, high over the road; `pose` is on
// the centerline.
static void skybridge(Frame *f, const World *w, Pose pose, Vec color) {
    double left = across(w, -1, 17), right = across(w, 1, 17);
    box(f, pose, (Vec){left, 22, -1.2}, (Vec){right, 24.6, 1.2}, (Vec){0.06, 0.07, 0.11}, 0);
    box(f, pose, (Vec){left, 22.9, -1.25}, (Vec){right, 23.7, 1.25}, color, 2);
}

// Neon City: towers too tall to see the top of, edged with light; holograms
// hanging over the pavement; bridges of glass across the road; a train on a
// line of light; and a glowing grid over the ground.
static void neon_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    static const BuildingStyle MEGATOWER = {
        .wall = {0.045, 0.05, 0.09}, .window = {0.3, 0.9, 1.0}, .half_width = 7, .half_depth = 7,
        .min_height = 55, .extra_height = 110, .lit = 0.3, .neon = 1};
    static const BuildingStyle SPIRE = {
        .wall = {0.06, 0.04, 0.1}, .roof = {0.9, 0.2, 0.8}, .window = {1.0, 0.3, 0.9},
        .half_width = 4, .half_depth = 4, .min_height = 30, .extra_height = 40, .roof_height = 26,
        .roof_inset = 1, .lit = 0.35};
    ground_grid(f, w, i, side);
    if (side < 0) maglev(f, w, i, side);
    if (i % 5 == 1) { // a pylon of light at the kerb
        Vec color = (i / 5) % 2 ? CYAN : MAGENTA;
        box(f, beside(w, i, side, 7.4), (Vec){-0.08, 0, -0.08}, (Vec){0.08, 9, 0.08}, color, 2.4);
    }
    if (i % 60 == 30 && side < 0) skybridge(f, w, segment(w, i), (i / 60) % 2 ? CYAN : MAGENTA);
    if (i % 12 == 6) hologram(f, w, i, side);
    if (kind == WILD) { // a quarter of slim spires
        if (i % 4 == 0) building(f, w, beside(w, i, side, 20 + 14 * rnd(w, i, side, 6)), i, side, &SPIRE);
        return;
    }
    if (i % (side > 0 ? 10 : 5) != 0) return; // gaps on the right, toward the globe
    Pose plot = beside(w, i, side, 21 + 5 * rnd(w, i, side, 6));
    building(f, w, plot, i, side, &MEGATOWER);
    // Light runs up the corner of the tower that faces the road.
    box(f, plot, (Vec){-side * 7.6 - 0.15, 0, -7.6}, (Vec){-side * 7.6 + 0.15, 70, -7.3},
        NEON[(int)(rnd(w, i, side, 9) * NEON_COUNT)], 2.2);
}

// A wall of towers all the way round, far taller than any city's of today:
// each edged with a line of light, its windows cyan or magenta, a beacon
// blinking on top.
static int megacity(const SkyView *v, Vec *lit) {
    double along = v->azimuth * 34, block = floor(along), within = along - block;
    double height = 0.1 + 0.3 * scatter(block, 3);
    if (within > 0.72 || v->up > height) return 0;
    if (v->up > height - 0.006 && fabs(within - 0.36) < 0.06) {
        *lit = mul((Vec){1.0, 0.1, 0.1}, sin(v->time * 3 + block) > 0 ? 2.5 : 0.3);
    } else if (within < 0.045) {
        *lit = mul(NEON[(int)(scatter(block, 5) * NEON_COUNT)], 1.3);
    } else {
        int on = scatter(floor(within * 12) + 17 * block, floor(v->up * 320)) < 0.28;
        *lit = on ? mul(scatter(block, 9) < 0.5 ? CYAN : MAGENTA, 0.75) : (Vec){0.025, 0.025, 0.055};
    }
    return 1;
}

// A globe of light turning slowly over the city, drawn as its lines of
// latitude and longitude, on a beam from the ground.
static int holo_globe(const SkyView *v, Vec *lit) {
    const double radius = 0.1, middle = 0.25;
    double x = v->across, y = v->up - middle, off = hypot(x, y);
    *lit = mul(CYAN, (int)(v->up * 600 + v->time * 5) % 3 ? 1.5 : 0.8); // scan lines
    if (fabs(x) < 0.002 && v->up < middle - radius) return 1;
    if (off > radius) return 0;
    double longitude = atan2(x, sqrt(radius * radius - off * off)) + v->time * 0.35;
    double latitude = asin(y / radius);
    return off > radius - 0.004 || fabs(remainder(longitude, TWO_PI / 14)) < 0.03 ||
           fabs(remainder(latitude, TWO_PI / 18)) < 0.025;
}

static int neon_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    return holo_globe(v, lit) || megacity(v, lit);
}

// Lanes of flying cars crossing the sky, white lights one way and red the
// other, over clouds lit from below.
static Vec neon_heavens(const SkyView *v, Vec color) {
    static const struct { double up, speed; } LANE[] = {{0.5, 0.11}, {0.62, -0.08}, {0.78, 0.06}};
    color = add(color, mul(VIOLET, 0.1 * (0.5 + 0.5 * sin(v->azimuth * 5 + v->up * 9 + v->time * 0.05))));
    for (int k = 0; k < 3; k++) {
        double wave = LANE[k].up + 0.012 * sin(v->azimuth * 3 + k);
        if (fabs(v->up - wave) > 0.0035) continue;
        double along = (v->azimuth + v->time * LANE[k].speed) * 22;
        if (along - floor(along) < 0.1 && scatter(floor(along), k) < 0.7)
            return LANE[k].speed > 0 ? (Vec){1.8, 1.8, 1.6} : (Vec){1.8, 0.25, 0.2};
    }
    return color;
}

// Ground colors are per Biome: wild, open, town.
Scene NEON_CITY = {
    .key = "neon", .name = "Neon City",
    .lettering = {.shade = "▒", .top = {255, 40, 220}, .bottom = {0, 240, 255},
        .shadow = {70, 20, 160}}, // magenta into cyan
    .urban = 0.6,
    .ground = {{0.025, 0.025, 0.05}, {0.025, 0.025, 0.05}, {0.025, 0.025, 0.05}},
    .sky = {.dusk = {0.5, 0.08, 0.5}, .stars = 1, .horizon = neon_horizon, .heavens = neon_heavens},
    .roadside = neon_roadside, .no_snow = 1};
