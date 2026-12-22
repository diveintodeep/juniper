// The endless road and the place it runs through.
#ifndef JUNIPER_WORLD_H
#define JUNIPER_WORLD_H

#include "draw.h"
#include "text.h"

enum { RING = 256, LANES = 3 };
static const double SEGMENT = 3.0;      // length of one road segment
static const double LANE_WIDTH = 3.6;
static const double DECK_EDGE = 7.2;    // from the centerline to the edge over water
static const double MAX_CURVATURE = 0.009;

typedef struct World World;

// Stretches of road alternate between three kinds of surroundings.
typedef enum { WILD, OPEN, TOWN } Biome;

typedef struct Sky Sky;

// One direction looked at in the sky.
typedef struct {
    const Sky *sky;
    double azimuth, up; // compass angle and elevation
    double across;      // angle from the place's landmark, which stays ahead of the car
    double rolling;     // 0 to 1: height of the rolling hills this way; 1 above all of them
    double time;
} SkyView;

// How much a place has of something: 0 for none, up to LEVEL_MOST.
typedef int Level;
enum { LEVEL_MOST = 10 };
static inline double share_of(Level level) { return (double)level / LEVEL_MOST; }

struct Sky {
    Vec dusk;                         // color of the glow on the horizon
    double ridge_base, ridge_height;  // mountains on the horizon, as elevation angles
    double sharpness;                 // 0 rolling hills, 1 jagged peaks
    double snow_line;                 // elevation above which mountains are white; 0 = none
    Level stars;                      // how bright and how large the stars are over the place:
                                      // the lights of a city drown them
    Level fireworks;                  // how often a shell bursts over the place
    Level aircraft;                   // how often an airplane crosses its sky
    // Where its moon stands, as SkyView.across and .up; up 0 for no moon.
    // `phase` is how much of it is lit, a sliver near 0 to 1 for a full
    // moon; 0 for whatever the night brings, which differs from run to run.
    struct { double across, up, phase; } moon;
    // What the place's horizon is known for, or NULL: may raise or reshape
    // `ridge`, the elevation of the mountains' outline, and returns whether
    // something lit stands this way, with its color. Looking above the
    // highest that the hills can be, it is given that height as `ridge` and
    // 1 as SkyView.rolling: it may only raise the ridge, or shape it from
    // `rolling` no higher than `ridge_base + ridge_height`.
    int (*horizon)(const SkyView *v, double *ridge, Vec *lit);
    // What shows in its open sky, or NULL: the color to see in place of `color`.
    Vec (*heavens)(const SkyView *v, Vec color);
};

// A place to drive through: what the land, the roadside and the sky look like.
typedef struct {
    const char *key, *name;
    Lettering lettering;
    int left_hand;   // traffic keeps left, so overtaking is on the right
    double urban;    // shifts the mix of surroundings: above 0 more town, below 0 more wild
    Vec ground[3];   // per Biome
    struct { // where the land beside the road falls away: to water, or into a canyon
        Vec color;
        double depth; // how far it lies below the road
        int water;    // it is water down there, which mirrors the lights and the sky
        int sides[3]; // per Biome: 0 neither side, 1 the left, 2 the right, 3 both
    } drop;
    Sky sky;
    void (*roadside)(Frame *f, World *w, int i, int side, Biome kind);
    // The road is one carriageway and nothing else: no carriageway the other
    // way with its traffic, no barrier between them and no marker posts.
    int one_way;
    // Every vehicle on the road is of the self-driving car's own kind, in
    // one of its factory paints.
    int same_cars;
    // It never rains here, or never snows, whatever weather was asked for:
    // snow comes down as rain then, and rain not at all.
    int no_rain, no_snow;
} Scene;

// Rain or snow: drops that fall, wander and leave a streak.
typedef struct {
    int count;       // in the air around the camera; 0 for dry weather
    double fall;     // m/s
    double sway;     // m of sideways wander
    double exposure; // s: how long a streak it leaves
    double width;    // m
    Vec color;
    double glow;
} Drops;

typedef struct {
    const char *key, *name;
    double visibility; // m: how far things can be seen before they fade into the haze
    Vec haze;          // color that far things and an overcast sky fade into
    double overcast;   // 0 to 1: how much of the sky the clouds hide
    Drops falling;
    double wet;        // 0 to 1: how much the road shines and how much the wheels throw up
    double glare;      // how wide the air spreads the halo of a lamp, clear air being 1; 0: no halos
    double lightning;  // 0 to 1: how likely lightning is in any few seconds
} Weather;

struct World {
    unsigned seed;
    const Scene *scene;
    const Weather *weather;
    double phase[8];
    double moon; // how much of the moon is lit tonight, where the place does not say
    Pose ring[RING]; // centerline pose at the start of each generated segment
    int generated;
    double time;             // seconds the journey has lasted
    double flash;            // 0 to 1: how bright lightning lights the sky now
    double landmark_azimuth; // where the place's landmark stands on the horizon
};

// Repeatable random number in [0, 1) for item `k` of segment `i`.
static inline double hash(const World *w, int i, int k) {
    unsigned h = w->seed ^ (unsigned)i * 0x9E3779B1u ^ (unsigned)k * 0x85EBCA77u;
    h ^= h >> 16; h *= 0x7FEB352Du;
    h ^= h >> 15; h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h / 4294967296.0;
}

// The salt of every random choice: the `k` it is drawn with, so that two
// choices made for the same `i` are not one choice. They are all listed
// here to keep them apart. Two of them may share a number only where their
// `i` counts different things, and so hardly ever meets.
enum {
    // `i` is a segment of the road. rnd() in props.h takes two salts for
    // each of its `k`, from 0 up; those are told apart where they are used.
    SALT_PARTICLES = 700, // and the 8 after it
    // `i` is a vehicle put on the road.
    SALT_SPAWN_LANE = 100, SALT_SPAWN_COLOR = 102, SALT_SPAWN_KIND = 103,
    // `i` is a stretch of time. Each takes a salt for every traffic car.
    SALT_MOOD = 200, SALT_WHIM = 300, SALT_WHIM_SIDE = 400,
    SALT_LIGHTNING = 500, SALT_LIGHTNING_WHEN = 501,
    // `i` is a place in a line of oncoming traffic. Each takes a salt for
    // every lane.
    SALT_ONCOMING_PLACE = 300, SALT_ONCOMING_KIND = 310, SALT_ONCOMING_COLOR = 320,
    // `i` is a card dealt from a deck.
    SALT_SCENES = 900, SALT_WEATHERS = 901, SALT_SHOTS = 902,
};
_Static_assert(LANES <= SALT_ONCOMING_KIND - SALT_ONCOMING_PLACE, "a salt for every lane");

static inline double curvature(const World *w, double s) {
    double bends = 0.6 * sin(s / 140 + w->phase[0]) + 0.4 * sin(s / 53 + w->phase[1]);
    double straights = 0.5 + 0.5 * sin(s / 400 + w->phase[2]);
    return MAX_CURVATURE * bends * straights;
}

static inline double hill(const World *w, double s) {
    return 4 * sin(s / 120 + w->phase[3]) + 2 * sin(s / 47 + w->phase[4]);
}

static inline World make_world(unsigned seed, const Scene *scene, const Weather *weather) {
    World w = {.seed = seed, .scene = scene, .weather = weather, .generated = 1};
    for (int k = 0; k < 8; k++) w.phase[k] = hash(&w, -1, k) * TWO_PI;
    w.moon = 0.2 + 0.8 * hash(&w, -1, 8); // never so new that there is nothing to see
    w.ring[0] = pose_at((Vec){0, hill(&w, 0), 0}, 0);
    return w;
}

// Centerline pose at the start of segment `i`, generating the road up to it.
// Only the last RING segments are kept.
static inline Pose segment(World *w, int i) {
    while (w->generated <= i) {
        Pose p = w->ring[(w->generated - 1) % RING];
        double s = w->generated * SEGMENT;
        p = turned(p, curvature(w, s) * SEGMENT);
        p.pos = add(p.pos, mul(p.forward, SEGMENT));
        p.pos.y = hill(w, s);
        w->ring[w->generated++ % RING] = p;
    }
    return w->ring[i % RING];
}

// Pose on the road at distance `s` along it, `lateral` meters right of center.
static inline Pose road_pose(World *w, double s, double lateral) {
    int i = (int)floor(s / SEGMENT);
    double t = s / SEGMENT - i;
    Pose a = segment(w, i), b = segment(w, i + 1);
    Pose p = pose_at(lerp(a.pos, b.pos, t), a.heading + (b.heading - a.heading) * t);
    p.pos = add(p.pos, mul(p.right, lateral));
    return p;
}

static inline double lane_offset(int lane) { return (lane - (LANES - 1) / 2.0) * LANE_WIDTH; }

// The road is a dual carriageway: beyond a median, on the side that
// overtaking traffic keeps to, lies the carriageway of those coming the
// other way. Distances across the road are measured from the middle of the
// carriageway that the journey is on.
static const double OPPOSITE_ROAD = 12.4; // m from the middle of one carriageway to the other's

// How far the other carriageway's middle lies from this one's; 0 on a
// one-way road, which has none.
static inline double opposite_road(const World *w) { return w->scene->one_way ? 0 : OPPOSITE_ROAD; }
static inline int median_side(const World *w) { return w->scene->left_hand ? 1 : -1; }

// How far to the right of the middle a spot lies that is `away` m clear of
// it on one side (-1 left, +1 right): on the median's side it is that far
// from the middle of the other carriageway, so both have the same roadside.
static inline double across(const World *w, int side, double away) {
    return side * (away + (side == median_side(w) ? opposite_road(w) : 0));
}

static inline int lane_at(double lateral) {
    return (int)clamp(floor(lateral / LANE_WIDTH + LANES / 2.0), 0, LANES - 1);
}

#endif
