// Wormhole: a road through curved space, as a physicist draws a field. See
// scenes.h.
//
// A gravitational field is often drawn as a mesh: a sheet of grid lines
// that sinks where a mass lies on it. Here the road hangs over such a
// sheet, with stars and a black hole resting in its wells, and runs down
// the inside of a tunnel of the same mesh, which turns, breathes and
// narrows to a throat: the way through a wormhole. Outside the tunnel
// specks of light fly past.

#include "scenes.h"

#include <stddef.h>

#include "../props.h"
#include "../scenery.h"

static const Vec CYAN = {0.2, 0.9, 1.0}, WHITE = {1.0, 1.0, 1.0};

// A color of the rainbow; `hue` goes round once from 0 to 1.
static Vec rainbow(double hue) {
    return (Vec){0.5 + 0.5 * cos(TWO_PI * hue), 0.5 + 0.5 * cos(TWO_PI * (hue - 1.0 / 3)),
                 0.5 + 0.5 * cos(TWO_PI * (hue - 2.0 / 3))};
}

// The tunnel: a mesh of rings and of lines running along the road.
enum { TUNNEL_LINES = 18 };
static const double TUNNEL_LIFT = 2; // m: its axis above the road

// How far the tunnel has narrowed to a throat at segment `i`, 0 to 1.
static double throat(int i) { return pow(0.5 + 0.5 * sin(i * 0.021), 4); }

// The tunnel breathes: a slow wave runs along it.
static double tunnel_radius(const World *w, int i) {
    return 20 + 3 * sin(i * 0.07 - w->time * 1.2) - 7 * throat(i);
}

// The mesh turns about the road, more with every segment.
static double tunnel_twist(const World *w, int i) { return i * 0.035 + w->time * 0.25; }

// A point of the tunnel wall at segment pose `at`.
static Vec on_wall(Pose at, double radius, double angle) {
    return place(at, radius * cos(angle), TUNNEL_LIFT + radius * sin(angle), 0);
}

// One segment of the tunnel. Its color runs through the rainbow, slowly,
// along the road, around the tunnel and with time, and pales in a throat;
// pulses of light run down it.
static void tunnel(Frame *f, World *w, int i) {
    const double step = TWO_PI / TUNNEL_LINES, thick = 0.012; // rad: a line's width seen from the axis
    Pose a = segment(w, i), b = segment(w, i + 1);
    double from = tunnel_radius(w, i), to = tunnel_radius(w, i + 1);
    double turn_a = tunnel_twist(w, i), turn_b = tunnel_twist(w, i + 1);
    double glow = 0.9 + 2 * pow(fmax(0, sin(i * 0.25 - w->time * 5)), 6) + 1.5 * throat(i);
    for (int k = 0; k < TUNNEL_LINES; k++) {
        double at_a = turn_a + k * step, at_b = turn_b + k * step;
        double hue = i * 0.012 - w->time * 0.12 + 0.35 * k / TUNNEL_LINES;
        Vec color = lerp(rainbow(hue), WHITE, 0.5 * throat(i));
        quad(f, on_wall(a, from, at_a), on_wall(b, to, at_b), on_wall(b, to, at_b + thick),
             on_wall(a, from, at_a + thick), color, glow);
        if (i % 2) continue; // a ring at every other segment
        quad(f, on_wall(a, from, at_a), on_wall(a, from, at_a + step),
             on_wall(a, from - 0.35, at_a + step), on_wall(a, from - 0.35, at_a), color, glow);
    }
}

// The sheet under the road: a grid that sinks into a well every WELL_PITCH
// meters, around a mass lying WELL_AWAY meters from the road.
static const double WELL_PITCH = 180, WELL_AWAY = 42;
enum { SHEET_LINES = 6 };
static const double SHEET_PITCH = 12; // m from line to line

// Where along the road the well nearest to `along` lies, on one side.
static double well_at(double along, int side) {
    double shift = side > 0 ? WELL_PITCH / 2 : 0;
    return WELL_PITCH * floor((along - shift) / WELL_PITCH + 0.5) + shift;
}

// Height of the sheet `away` meters from the road at `along` meters down
// it: deep in a well, and rippling a little as waves cross it.
static double sheet_height(const World *w, int side, double away, double along) {
    double dz = along - well_at(along, side), dx = away - WELL_AWAY;
    return -7 - 34 / (1 + (dx * dx + dz * dz) / 160) + 1.2 * sin(along * 0.05 + away * 0.1 - w->time);
}

static Vec on_sheet(World *w, int i, int side, double away) {
    return place(segment(w, i), across(w, side, away), sheet_height(w, side, away, i * SEGMENT), 0);
}

// One segment of the sheet on one side: its lines along the road and, at
// every fourth segment, the lines across. It glows more the deeper it sinks.
static void sheet(Frame *f, World *w, int i, int side) {
    static const Vec GRID = {0.15, 0.55, 0.8};
    Vec wide = sub(place(segment(w, i), 0.35, 0, 0), segment(w, i).pos); // a line's width
    Vec deep = sub(place(segment(w, i), 0, 0, 0.35), segment(w, i).pos);
    for (int line = 0; line < SHEET_LINES; line++) {
        double away = 12 + SHEET_PITCH * line;
        Vec here = on_sheet(w, i, side, away), ahead = on_sheet(w, i + 1, side, away);
        double glow = 0.6 + 1.6 * fmax(0, -here.y + segment(w, i).pos.y - 10) / 30;
        quad(f, here, ahead, add(ahead, wide), add(here, wide), GRID, glow);
        if (i % 4 == 0 && line + 1 < SHEET_LINES) {
            Vec beside_it = on_sheet(w, i, side, away + SHEET_PITCH);
            quad(f, here, beside_it, add(beside_it, deep), add(here, deep), GRID, glow);
        }
    }
}

// A ball of light, or of darkness, `radius` meters across the middle.
static void orb(Frame *f, Pose pose, double radius, Vec color, double glow) {
    enum { BANDS = 6, SIDES = 12 };
    for (int band = 0; band < BANDS; band++) {
        double low = -TWO_PI / 4 + band * TWO_PI / 2 / BANDS, high = low + TWO_PI / 2 / BANDS;
        for (int k = 0; k < SIDES; k++) {
            double a0 = k * TWO_PI / SIDES, a1 = a0 + TWO_PI / SIDES;
            quad(f, place(pose, radius * cos(low) * cos(a0), radius * sin(low), radius * cos(low) * sin(a0)),
                 place(pose, radius * cos(low) * cos(a1), radius * sin(low), radius * cos(low) * sin(a1)),
                 place(pose, radius * cos(high) * cos(a1), radius * sin(high), radius * cos(high) * sin(a1)),
                 place(pose, radius * cos(high) * cos(a0), radius * sin(high), radius * cos(high) * sin(a0)),
                 color, glow);
        }
    }
}

// What lies at the bottom of the well at segment `i`: a star, a planet or
// a black hole inside a disk of glowing gas.
static void mass(Frame *f, World *w, int i, int side) {
    Pose pose = beside(w, i, side, WELL_AWAY);
    pose.pos.y += sheet_height(w, side, WELL_AWAY, i * SEGMENT) + 5;
    int kind = (int)(rnd(w, i, side, 3) * 3);
    if (kind == 0) orb(f, pose, 5, (Vec){1.0, 0.85, 0.5}, 2.6);
    if (kind == 1) orb(f, pose, 4, (Vec){0.2, 0.7, 0.6}, 0.9);
    if (kind < 2) return;
    orb(f, pose, 4, (Vec){0, 0, 0}, 0);
    enum { PIECES = 20 };
    for (int k = 0; k < PIECES; k++) { // the disk, hotter toward the hole
        double a0 = k * TWO_PI / PIECES + w->time, a1 = a0 + TWO_PI / PIECES;
        quad(f, place(pose, 6 * cos(a0), 0, 6 * sin(a0)), place(pose, 6 * cos(a1), 0, 6 * sin(a1)),
             place(pose, 13 * cos(a1), 0, 13 * sin(a1)), place(pose, 13 * cos(a0), 0, 13 * sin(a0)),
             (Vec){1.0, 0.5, 0.15}, 1.4 + 1.2 * (k % 2));
    }
}

// Specks of white light outside the tunnel, flying past the other way so
// fast that each is drawn out into a streak.
static void particles(Frame *f, World *w, int i) {
    enum { TRIES = 3 };
    const double speed = 140, streak = 9, thick = 0.12; // m/s, m, m
    double run = w->time * speed / SEGMENT;             // segments they have flown
    int n = i + (int)floor(run) + 1;                    // which specks are in this segment now
    double z = SEGMENT * (1 - (run - floor(run)));
    Pose a = segment(w, i);
    for (int k = 0; k < TRIES; k++) {
        if (hash(w, n, SALT_PARTICLES + 3 * k) > 0.4) continue;
        double angle = TWO_PI * hash(w, n, SALT_PARTICLES + 3 * k + 1);
        double radius = 30 + 45 * hash(w, n, SALT_PARTICLES + 3 * k + 2);
        double x = radius * cos(angle), y = TUNNEL_LIFT + radius * sin(angle);
        quad(f, place(a, x - thick, y, z), place(a, x + thick, y, z), place(a, x + thick, y, z + streak),
             place(a, x - thick, y, z + streak), WHITE, 3);
        quad(f, place(a, x, y - thick, z), place(a, x, y + thick, z), place(a, x, y + thick, z + streak),
             place(a, x, y - thick, z + streak), WHITE, 3);
    }
}

static void wormhole_roadside(Frame *f, World *w, int i, int side, Biome kind) {
    (void)kind;
    Pose a = segment(w, i);
    double edge = across(w, side, DECK_EDGE);
    box(f, a, (Vec){edge - 0.1, 0.02, 0}, (Vec){edge + 0.1, 0.14, SEGMENT}, CYAN, 1.6); // the road's edge
    if (side < 0) tunnel(f, w, i), particles(f, w, i);
    sheet(f, w, i, side);
    if (fabs(i * SEGMENT - well_at(i * SEGMENT, side)) < SEGMENT / 2) mass(f, w, i, side);
}

// The far mouth of the wormhole, as angles in the sky: how high its middle
// stands, how wide its darkness and the ring of light around that are, and
// how far the disk across it and the dark around it reach.
static const double MOUTH_UP = 0.22, MOUTH_DARK = 0.085, MOUTH_RING = 0.1, MOUTH_DISK = 0.22,
                    MOUTH_CLEAR = 0.13;

// The far mouth of the wormhole: a ring of bent light around darkness,
// brighter on the side that turns toward us, crossed by a thin disk.
static int wormhole_horizon(const SkyView *v, double *ridge, Vec *lit) {
    (void)ridge;
    double x = v->across, y = v->up - MOUTH_UP, off = hypot(x, y);
    if (off < MOUTH_DARK) {
        *lit = (Vec){0, 0, 0};
        return 1;
    }
    int on_ring = off < MOUTH_RING, on_disk = fabs(y) < 0.005 && fabs(x) < MOUTH_DISK;
    *lit = mul((Vec){1.5, 0.9, 0.45}, 1 - 0.5 * x / MOUTH_DISK);
    return on_ring || on_disk;
}

// Clouds of gas, and stars drawn out into streaks that fly outward from
// the mouth of the wormhole.
static Vec wormhole_heavens(const SkyView *v, Vec color) {
    double x = v->across, y = v->up - MOUTH_UP, off = hypot(x, y);
    double cloud = 0.5 + 0.5 * sin(v->azimuth * 3 + 2 * sin(v->up * 5) + v->time * 0.03);
    color = add(color, add(mul((Vec){0.25, 0.05, 0.4}, 0.35 * cloud),
                           mul((Vec){0.0, 0.3, 0.35}, 0.25 * (1 - cloud) * v->up)));
    double spoke = floor(atan2(y, x) * 45);
    if (off < MOUTH_CLEAR || scatter(spoke, 1) > 0.3) return color;
    double along = off * 2.5 - v->time * 0.5 + scatter(spoke, 2);
    return along - floor(along) < 0.12 ? add(color, (Vec){0.9, 1.0, 1.3}) : color;
}

// Ground colors are per Biome: wild, open, town. There is no ground: the
// land "falls away" on both sides, to darkness far below the sheet.
Scene WORMHOLE = {
    .key = "wormhole", .name = "Wormhole",
    .lettering = {.top = {235, 255, 255}, .bottom = {170, 70, 255}}, // light bent toward violet
    .ground = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
    .drop = {.color = {0.0, 0.0, 0.012}, .depth = 90, .sides = {3, 3, 3}},
    .sky = {.dusk = {0.16, 0.05, 0.3}, .stars = 10, .horizon = wormhole_horizon, .heavens = wormhole_heavens},
    .roadside = wormhole_roadside, .one_way = 1, .same_cars = 1, .no_rain = 1, .no_snow = 1};
