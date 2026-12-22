// Parts that more than one scene is built from: trees, buildings, street
// furniture, the edge of a road over water, and what stands on a horizon.
// `side` is -1 left of the road, +1 right.
#ifndef JUNIPER_PROPS_H
#define JUNIPER_PROPS_H

#include "draw.h"
#include "world.h"

// What kind of surroundings segment `i` runs through.
Biome biome(const World *w, int i);
// Whether the land on one side of segment `i` falls away.
int falls_away(const World *w, int i, int side);
// Repeatable random number in [0, 1) for item `k` on one side of segment `i`.
double rnd(const World *w, int i, int side, int k);
// Spot beside segment `i`, `away` meters from the middle of the road.
Pose beside(World *w, int i, int side, double away);

// Colors.
static const Vec BARK = {0.2, 0.13, 0.07};
static const Vec PINE = {0.06, 0.22, 0.09}, SNOWY_PINE = {0.13, 0.27, 0.22};
static const Vec LEAF = {0.14, 0.28, 0.06}, BUSH_GREEN = {0.07, 0.2, 0.08};
static const Vec PLANE_GREEN = {0.2, 0.32, 0.1}, CHERRY = {0.8, 0.4, 0.52};
static const Vec PALM_GREEN = {0.2, 0.4, 0.12};
static const Vec AUTUMN[] = {{0.65, 0.12, 0.04}, {0.72, 0.36, 0.05}, {0.66, 0.55, 0.08}};
static const Vec WARM_LIGHT = {1.0, 0.8, 0.45};
static const Vec STEEL = {0.3, 0.32, 0.36}, CONCRETE = {0.2, 0.2, 0.21};
enum { NEON_COUNT = 5 };
extern const Vec NEON[NEON_COUNT];

// A kind of tree: its outline turned around its axis. A trunk, if it has
// one, and a crown.
enum { MOST_TRUNK_RINGS = 3, MOST_CROWN_RINGS = 8 };
typedef struct {
    Ring trunk[MOST_TRUNK_RINGS];
    int trunk_rings; // 0: no trunk shows
    Ring crown[MOST_CROWN_RINGS];
    int crown_rings;
    double rough; // how far, as a share of its radius, the foliage stands in and out of the outline
    double fronds; // how far, as a share of its radius, the crown is drawn in between its fronds or boughs
} Tree;
extern const Tree CONIFER, BROADLEAF, PALM, SHRUB;

// A tree of a `kind`, `scale` times as large. `variety` in [0, 1) turns it
// and shifts the shade of `color`.
void tree(Frame *f, const Tree *kind, Pose pose, double scale, double variety, Vec color);
Vec shade(Vec color, double variety);

// One kind of tree growing beside the road: `rows` rows starting `nearest`
// meters out, a tree in each with chance `density`. `salt` keeps two
// plantings on the same segment apart.
typedef struct {
    const Tree *tree;
    Vec color;
    int rows;
    double density, nearest;
    int salt;
} Planting;
void plant(Frame *f, World *w, int i, int side, const Planting *p);

// Buildings. Windows face the road and the oncoming driver.
typedef struct {
    Vec wall, roof, window;
    double half_width, half_depth;   // across and along the road
    double min_height, extra_height; // height = min + extra * random^2
    double roof_height, roof_inset;  // 0 height = flat; inset 0 steep sides, 1 pointed
    double lit;                      // share of the windows that are lit
    int neon;                        // hang a neon sign on the street side
    double glow;                     // of the walls and roof, so that their color shows at night
} BuildingStyle;
void building(Frame *f, World *w, Pose pose, int i, int side, const BuildingStyle *b);

// A neon sign board reaching over the pavement beside segment `i`.
void sign_board(Frame *f, World *w, int i, int side);
void street_lamp(Frame *f, Pose pose, int side);
// The lit head of a lamp over a road, a box from `low` to `high` as box()
// takes them, and the air it lights up under it.
void lamp_head(Frame *f, Pose pose, Vec low, Vec high, Vec color, double glow);

// One segment of the edge of the road over water: a railing and the side
// of the deck.
void deck_edge(Frame *f, World *w, int i, int side);
// Now and then, with the given chance per berth, a cruise boat lies on the
// water off this side of segment `i`.
void boats(Frame *f, World *w, int i, int side, double chance);

// On the horizon; each returns whether the direction hits it, with its color.
// A lattice tower `across` radians from its axis, in `paint`, or with
// `bands` in that and white by turns.
int tower(double across, double up, double time, Vec paint, int bands, Vec *color);
static const double TOWER_HEIGHT = 0.2; // rad, to its tip
// Apartment blocks all the way round, as a band of lit windows.
int skyline(double azimuth, double up, Vec *color);
// The towers of a city's center, `half_width` radians to either side of
// `across` 0 and up to `tallest` radians high in the middle.
int downtown(double across, double up, double half_width, double tallest, Vec *color);

// The lamps of fishing boats far out on the water, on the line where it
// meets the sky: points of yellow light that stay where they are and swell
// and fade slowly. Returns whether the direction hits one.
int boat_lamps(const SkyView *v, Vec *color);

// The moon, (x, y) radians from its middle, with a share `phase` of it lit:
// a sliver near 0, half at 0.5, full at 1. The color to see in place of
// `color`.
Vec moon(double x, double y, double phase, Vec color);

// Fireworks in the sky ahead: the color to see in place of `color`.
Vec fireworks(const SkyView *v, Vec color);
// An airplane, high and far, crossing the sky ahead: a point of light that
// swells and fades. The color to see in place of `color`.
Vec aircraft(const SkyView *v, Vec color);
// A beam of light in the sky: it points the way (toward_x, toward_y), a
// direction of length 1, widens as it goes and is spent after `reach`
// radians.
typedef struct { double toward_x, toward_y, reach; Vec light; } Beam;
// The color to see in place of `color`, (x, y) radians from the beam's lamp.
Vec beam(Beam b, double x, double y, Vec color);
// A lamp on the horizon, `across` radians from the middle and `up`, whose
// beam sweeps from side to side of straight up: as far as `lean` (well
// under 1) and back once in `seconds`, `ahead` seconds ahead of the clock.
typedef struct { double across, up, seconds, ahead, lean, reach; Vec light; } Searchlight;
Vec searchlight(const Searchlight *s, const SkyView *v, Vec color);

// The light of a neon sign: most burn steadily, a few move on to another
// color every few seconds, and a few have a tube that stutters now and then.
typedef struct { Vec color; double glow; } Neon;
// The sign of segment `i` on `side` whose color is drawn with `k`.
Neon neon_sign(World *w, int i, int side, int k);
// A neon color that moves on to the next every few seconds; `which` tells
// one light from another.
Vec flowing_neon(const World *w, int which);

#endif
