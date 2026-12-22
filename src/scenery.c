// The road, what stands beside it and the sky. See scenery.h.

#include "scenery.h"

#include <string.h>

#include "scenes/scenes.h"
#include "props.h"

#define POINTED_AT(scene) &scene,
Scene *const SCENES[] = {SCENE_LIST(POINTED_AT)};
#undef POINTED_AT
const int SCENE_COUNT = sizeof(SCENES) / sizeof(SCENES[0]);

int find_scene(const char *key) {
    for (int i = 0; i < SCENE_COUNT; i++)
        if (!strcmp(SCENES[i]->key, key)) return i;
    return -1;
}

// A number from 0 to 1 that stays the same for the same `n` and `salt`.
double scatter(double n, double salt) {
    double x = sin(n * 127.1 + salt * 311.7) * 43758.5453;
    return x - floor(x);
}

void scenery(Frame *f, World *w, int i) {
    Biome kind = biome(w, i);
    int highway = !w->scene->one_way;
    double median = median_side(w) * OPPOSITE_ROAD / 2; // a barrier runs down the middle of it
    if (highway)
        box(f, segment(w, i), (Vec){median - 0.3, 0, 0}, (Vec){median + 0.3, 0.8, SEGMENT},
            CONCRETE, 0);
    for (int side = -1; side <= 1; side += 2) {
        if (highway && i % 4 == 0) { // reflector post
            Pose post = beside(w, i, side, 6.3);
            box(f, post, (Vec){-0.05, 0, -0.05}, (Vec){0.05, 0.9, 0.05}, (Vec){0.5, 0.5, 0.5}, 0);
            box(f, post, (Vec){-0.06, 0.7, -0.06}, (Vec){0.06, 0.85, 0.06},
                (Vec){1.0, 0.45, 0.1}, 1.2);
        }
        w->scene->roadside(f, w, i, side, kind);
    }
}

// A strip of the road's surface, running along it out to `edge` meters from
// the middle on the median's side; a strip begins where the one before ends.
typedef struct { double edge; Vec color; double y; } Strip;

static const Vec ASPHALT = {0.07, 0.07, 0.08}, PAINT = {0.75, 0.75, 0.7};
static const Vec PAVEMENT = {0.13, 0.13, 0.14};
static const double LINE = 0.075; // half the width of a painted line

// The strips of a carriageway around `middle`, from the line along one edge
// to the line along the other, with lane lines that are `dashed` or left out.
static int carriageway(Strip *strips, double middle, int dashed) {
    double half = LANES * LANE_WIDTH / 2;
    int n = 0;
    strips[n++] = (Strip){middle - half, PAINT, 0};
    for (int lane = 1; lane < LANES; lane++) {
        double lane_edge = middle - half + lane * LANE_WIDTH;
        strips[n++] = (Strip){lane_edge - LINE, ASPHALT, 0};
        strips[n++] = (Strip){lane_edge + LINE, dashed ? PAINT : ASPHALT, 0};
    }
    strips[n++] = (Strip){middle + half, ASPHALT, 0};
    strips[n++] = (Strip){middle + half + 2 * LINE, PAINT, 0};
    return n;
}

// One segment of road surface: both carriageways and the median between
// them (or the only carriageway of a one-way road), and the ground beside. Where a side falls away the ground lies
// lower, beyond a pavement.
void road_segment(Frame *f, World *w, int i) {
    enum { OUTSIDE, MEDIAN_SIDE };
    double shoulder = LANES * LANE_WIDTH / 2 + 2 * LINE, deck[2], level[2];
    int toward_median = median_side(w);
    Vec land[2];
    for (int k = 0; k < 2; k++) {
        int low = falls_away(w, i, k == MEDIAN_SIDE ? toward_median : -toward_median);
        land[k] = low ? w->scene->drop.color : w->scene->ground[biome(w, i)];
        level[k] = low ? -w->scene->drop.depth : 0;
        deck[k] = low ? DECK_EDGE : shoulder;
    }
    Strip strips[4 * LANES + 9];
    int n = 0;
    strips[n++] = (Strip){-60, land[OUTSIDE], level[OUTSIDE]};
    strips[n++] = (Strip){-deck[OUTSIDE], land[OUTSIDE], level[OUTSIDE]};
    strips[n++] = (Strip){-shoulder, PAVEMENT, 0};
    n += carriageway(strips + n, 0, i % 4 < 2);
    double last = opposite_road(w); // the middle of the carriageway farthest that way
    if (last > 0) {
        strips[n++] = (Strip){last - shoulder, PAVEMENT, 0};
        n += carriageway(strips + n, last, i % 4 < 2);
    }
    strips[n++] = (Strip){last + deck[MEDIAN_SIDE], PAVEMENT, 0};
    strips[n++] = (Strip){last + 60, land[MEDIAN_SIDE], level[MEDIAN_SIDE]};
    strips[n++] = (Strip){last + 300, land[MEDIAN_SIDE], level[MEDIAN_SIDE]};

    Pose a = segment(w, i), b = segment(w, i + 1);
    double from = -300 * toward_median;
    for (int k = 0; k < n; k++) {
        double to = strips[k].edge * toward_median, y = strips[k].y;
        Vec corner[4] = {place(a, from, y, 0), place(a, to, y, 0), place(b, to, y, 0),
                         place(b, from, y, 0)};
        surface(f, corner[0], corner[1], corner[2], strips[k].color, ROAD, 0);
        surface(f, corner[0], corner[2], corner[3], strips[k].color, ROAD, 0);
        from = to;
    }
}

// What is seen where nothing was drawn: dusk glow, mountains, stars and
// what the place's sky is known for.
Vec sky(const World *w, Vec dir) {
    static const Vec SNOW = {0.22, 0.24, 0.3};
    const Sky *s = &w->scene->sky;
    if (dir.y < 0) return w->weather->haze;
    double azimuth = atan2(dir.x, dir.z);
    Vec dusk = mul(s->dusk,
                   exp(-dir.y * 12) * (0.2 + 0.8 * (0.5 + 0.5 * cos(azimuth - w->phase[6]))));

    // Most of the sky is above the highest that the hills can be, and there
    // their outline need not be worked out: the highest stands in for it.
    static const double RIPPLE = 0.008;
    double rolling = 1, ridge = s->ridge_base + s->ridge_height + RIPPLE;
    if (dir.y <= ridge) {
        rolling = 0.5 + 0.3 * sin(azimuth * 3 + w->phase[7]) + 0.2 * sin(azimuth * 7 + w->phase[5]);
        double jagged = 0.6 * (1 - fabs(sin(azimuth * 5 + w->phase[7]))) +
                        0.4 * (1 - fabs(sin(azimuth * 13 + w->phase[5])));
        ridge = s->ridge_base + s->ridge_height * (rolling + s->sharpness * (jagged - rolling)) +
                RIPPLE * sin(azimuth * 19);
    }
    SkyView view = {s, azimuth, dir.y, remainder(azimuth - w->landmark_azimuth, TWO_PI), rolling,
                    w->time};
    Vec lit;
    if (s->horizon && s->horizon(&view, &ridge, &lit)) return lit;
    if (dir.y < ridge) {
        int snowy = s->snow_line > 0 && dir.y > s->snow_line + 0.012 * sin(azimuth * 45);
        return snowy ? SNOW : mul(dusk, 0.12); // otherwise a dark silhouette
    }

    // The sky is a grid of cells, a few of which hold a star. Where the
    // night is darkest a star fills its cell; the fainter the stars of the
    // place, the smaller the dot in the middle of the cell that is left.
    static const double STAR_CELLS = 70, STAR_SHARE = 0.015, STAR_LEAST = 0.15; // a radian, of cells, of a cell
    double across = azimuth * STAR_CELLS, up = asin(dir.y) * STAR_CELLS, u = floor(across), v = floor(up);
    double bright = share_of(s->stars), half = (STAR_LEAST + (1 - STAR_LEAST) * bright) / 2;
    int star = s->stars > 0 && scatter(u, v) < STAR_SHARE && fabs(across - u - 0.5) <= half &&
               fabs(up - v - 0.5) <= half;
    Vec color = star ? add(dusk, mul((Vec){0.6, 0.6, 0.7}, bright)) : dusk;
    if (s->fireworks > 0) color = fireworks(&view, color);
    // Lightning lights the whole sky from behind the clouds, which let a
    // share of it through; hills and skyline stand dark before it.
    static const Vec BOLT = {5.5, 6.0, 8.0};
    if (w->flash > 0) color = add(color, mul(BOLT, w->flash));
    return s->heavens ? s->heavens(&view, color) : color;
}
