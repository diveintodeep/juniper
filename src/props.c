// Parts that more than one scene is built from. See props.h.

#include "props.h"

#include <stddef.h>

#include "scenery.h"

// What kind of surroundings segment `i` runs through.
Biome biome(const World *w, int i) {
    double n = sin(i / 90.0 + w->phase[5]) + 0.5 * sin(i / 37.0 + w->phase[6]) - w->scene->urban;
    return n > 0.25 ? WILD : n < -0.35 ? TOWN : OPEN;
}

// Whether the land on one side of segment `i` (-1 left, +1 right) falls away.
int falls_away(const World *w, int i, int side) {
    return w->scene->drop.sides[biome(w, i)] & (side < 0 ? 1 : 2);
}

// Repeatable random number in [0, 1) for item `k` on one side of segment `i`.
double rnd(const World *w, int i, int side, int k) {
    return hash(w, i, 2 * k + (side > 0));
}

// Another random number in [0, 1) out of one that was used to choose among
// `parts` things, and is as good as independent of that choice.
static double another(double pick, double parts) {
    return pick * parts - floor(pick * parts);
}

// Spot beside segment `i`, `away` meters from the middle of the road.
Pose beside(World *w, int i, int side, double away) {
    return road_pose(w, i * SEGMENT, across(w, side, away));
}

// Trees. `variety` in [0, 1) turns the tree and shifts the shade of `color`.

Vec shade(Vec color, double variety) { return mul(color, 0.75 + 0.5 * variety); }

// Conifer: four drooping tiers of branches, each wider than the top of
// the tier below it, ending in a point.
const Tree CONIFER = {.trunk = {{0, 0.22}, {1.6, 0.16}}, .trunk_rings = 2,
                      .crown = {{1.0, 2.2}, {2.6, 0.9}, {2.4, 1.8}, {4.0, 0.7}, {3.8, 1.4}, {5.4, 0.5},
                                {5.2, 1.0}, {7.5, 0.0}},
                      .crown_rings = 8, .rough = 0.15, .fronds = 0.3};
// Broadleaf tree: a bare trunk under a rounded crown of clumps of leaves.
const Tree BROADLEAF = {.trunk = {{0, 0.3}, {1.0, 0.2}, {2.6, 0.16}}, .trunk_rings = 3,
                        .crown = {{1.9, 0.0}, {2.3, 1.5}, {3.2, 2.3}, {4.3, 2.4}, {5.2, 1.7}, {5.8, 0.8},
                                  {6.0, 0.0}},
                        .crown_rings = 7, .rough = 0.3};
// Palm: a tall bare trunk under a crown of drooping fronds.
const Tree PALM = {.trunk = {{0, 0.26}, {8.3, 0.16}}, .trunk_rings = 2,
                   .crown = {{6.2, 0.0}, {6.6, 3.2}, {7.8, 2.8}, {8.8, 1.5}, {9.1, 0.0}}, .crown_rings = 5,
                   .rough = 0.2, .fronds = 0.55};
const Tree SHRUB = {.crown = {{0, 0.9}, {0.5, 1.2}, {1.1, 0.9}, {1.4, 0.0}}, .crown_rings = 4, .rough = 0.3};

// Foliage is no smooth solid. Each point of the outline stands a little in
// or out of it, so that the faces between them catch the light each its own
// way, and each face is a shade of its own: clumps of leaves, some in
// shadow. No two trees are rough the same way: `variety` tells them apart.
// Fronds and boughs stand out one by one: every other point around the
// outline is drawn in toward the trunk.
static const double DAPPLE = 0.35; // how far apart the shades of two faces may be, as a share
enum { CROWN_SIDES = 8 };

static void crown(Frame *f, const Tree *kind, Pose pose, double scale, double variety, Vec leaf) {
    double which = floor(variety * 1000);
    Vec point[MOST_CROWN_RINGS][CROWN_SIDES + 1];
    for (int r = 0; r < kind->crown_rings; r++) {
        for (int k = 0; k < CROWN_SIDES; k++) {
            double around = (variety + (double)k / CROWN_SIDES) * TWO_PI;
            double radius = kind->crown[r].radius * scale * (k % 2 ? 1 - kind->fronds : 1) *
                            (1 + kind->rough * (2 * scatter(which + r * CROWN_SIDES + k, 41) - 1));
            point[r][k] = place(pose, radius * cos(around), kind->crown[r].y * scale, radius * sin(around));
        }
        point[r][CROWN_SIDES] = point[r][0];
    }
    for (int r = 0; r + 1 < kind->crown_rings; r++)
        for (int k = 0; k < CROWN_SIDES; k++) {
            double shadow = 1 - DAPPLE * scatter(which + r * CROWN_SIDES + k, 43);
            quad(f, point[r][k], point[r][k + 1], point[r + 1][k + 1], point[r + 1][k], mul(leaf, shadow), 0);
        }
}

void tree(Frame *f, const Tree *kind, Pose pose, double scale, double variety, Vec color) {
    if (kind->trunk_rings) lathe(f, pose, kind->trunk, kind->trunk_rings, scale, 0, BARK);
    crown(f, kind, pose, scale, variety, shade(color, variety));
}

void plant(Frame *f, World *w, int i, int side, const Planting *p) {
    for (int row = 0; row < p->rows; row++) {
        int key = p->salt + 4 * row;
        if (rnd(w, i, side, key) > p->density) continue;
        double away = p->nearest + 26 * row + 24 * rnd(w, i, side, key + 1);
        tree(f, p->tree, beside(w, i, side, away), 0.7 + 0.8 * rnd(w, i, side, key + 2),
                rnd(w, i, side, key + 3), p->color);
    }
}

// Buildings. `side` is -1 left of the road, +1 right. Windows face the
// road and the oncoming driver.

const Vec NEON[NEON_COUNT] = {
    {1.0, 0.2, 0.6}, {0.2, 0.9, 1.0}, {1.0, 0.15, 0.1}, {1.0, 0.75, 0.15}, {0.3, 1.0, 0.4}};

static const double NEON_GLOW = 2.2;
static const double NEON_FLOWS = 0.1, NEON_STUTTERS = 0.1;  // share of the signs that do
static const double FLOW_SECONDS = 3;                       // a flowing sign stays one color this long
static const double STUTTER_EVERY = 6, STUTTER_SECONDS = 1.2, STUTTER_DIP = 0.3; // s, s, and s a dip lasts
static const double STUTTER_GLOW = 0.3;                     // of its light, in a dip

Vec flowing_neon(const World *w, int which) {
    return NEON[((int)(w->time / FLOW_SECONDS) + which) % NEON_COUNT];
}

Neon neon_sign(World *w, int i, int side, int k) {
    double pick = rnd(w, i, side, k), manner = another(pick, NEON_COUNT); // its color, and how it burns
    Neon sign = {NEON[(int)(pick * NEON_COUNT)], NEON_GLOW};
    if (manner < NEON_FLOWS) sign.color = flowing_neon(w, i);
    else if (manner < NEON_FLOWS + NEON_STUTTERS) {
        // Every few seconds, at a moment of its own, the tube dips twice.
        double since = fmod(w->time + i * 1.7, STUTTER_EVERY);
        if (since < STUTTER_SECONDS && fmod(since, 2 * STUTTER_DIP) < STUTTER_DIP) sign.glow *= STUTTER_GLOW;
    }
    return sign;
}

// A window: the one of segment `i` on `side` that is drawn with `k`, in a
// building of style `b`. Returns whether it is lit, and with what `light`.
// Most windows stay as they are; in a few somebody comes home or goes to
// bed every so often, each at a moment of its own, and as many are lit as
// before. Rooms are not lit alike either: most have the light the place is
// known for, and a few a white tube or a bluish one.
static const double WINDOWS_CHANGE = 0.2, WINDOW_SECONDS = 9; // share of them that do; s from one change to the next
static const double WHITE_TUBES = 0.15, BLUISH_TUBES = 0.1;   // share of the rooms that have one
static const Vec WHITE_TUBE = {0.92, 0.94, 0.9}, BLUISH_TUBE = {0.68, 0.84, 1.0};
static const double TUBE = 0.65; // how far the light of a tube is from the usual light toward its own color

static int window(World *w, int i, int side, int k, const BuildingStyle *b, Vec *light) {
    double pick = rnd(w, i, side, k), manner = another(pick, 97), lamp = another(manner, 89);
    int lit = pick < b->lit;
    if (manner < WINDOWS_CHANGE)
        lit = scatter(pick * 1000, floor(w->time / WINDOW_SECONDS + manner / WINDOWS_CHANGE)) < b->lit;
    *light = lamp < WHITE_TUBES                  ? lerp(b->window, WHITE_TUBE, TUBE)
             : lamp < WHITE_TUBES + BLUISH_TUBES ? lerp(b->window, BLUISH_TUBE, TUBE)
                                                 : b->window;
    return lit;
}

void building(Frame *f, World *w, Pose pose, int i, int side, const BuildingStyle *b) {
    double half_x = b->half_width * (0.8 + 0.4 * rnd(w, i, side, 20)), half_z = b->half_depth;
    double tall = rnd(w, i, side, 21), height = b->min_height + b->extra_height * tall * tall;
    box(f, pose, (Vec){-half_x, 0, -half_z}, (Vec){half_x, height, half_z}, b->wall, b->glow);
    if (b->roof_height > 0)
        loft(f, pose, (Rect){{0, height, 0}, half_x + 0.3, half_z + 0.3},
             (Rect){{0, height + b->roof_height, 0}, half_x * (1 - b->roof_inset),
                    half_z * (1 - 0.5 * b->roof_inset)}, b->roof, b->glow);

    double road_x = -side * (half_x + 0.05), back_z = -half_z - 0.05;
    int floors = height / 3;
    for (int floor_no = 0; floor_no < floors; floor_no++) {
        double y = 1.2 + 3 * floor_no;
        for (int col = 0; col < 4; col++) {
            double z = -half_z + (col + 0.3) * half_z / 2, x = -half_x + (col + 0.3) * half_x / 2;
            int road_window = 100 + floor_no * 8 + col, back_window = road_window + 4;
            Vec light;
            if (window(w, i, side, road_window, b, &light))
                quad(f, place(pose, road_x, y, z), place(pose, road_x, y, z + half_z / 4),
                     place(pose, road_x, y + 1.6, z + half_z / 4),
                     place(pose, road_x, y + 1.6, z), light, 1.6);
            if (window(w, i, side, back_window, b, &light))
                quad(f, place(pose, x, y, back_z), place(pose, x + half_x / 4, y, back_z),
                     place(pose, x + half_x / 4, y + 1.6, back_z),
                     place(pose, x, y + 1.6, back_z), light, 1.6);
        }
    }
    if (b->neon && height > 7) {
        double x = -side * (half_x + 0.5), z = (rnd(w, i, side, 22) - 0.5) * half_z;
        Neon sign = neon_sign(w, i, side, 23);
        box(f, pose, (Vec){x - 0.4, 3, z - 0.15}, (Vec){x + 0.4, fmin(height - 1, 11), z + 0.15}, sign.color,
            sign.glow);
    }
}

// A neon sign board reaching over the pavement beside segment `i`.
void sign_board(Frame *f, World *w, int i, int side) {
    double y = 7 + 6 * rnd(w, i, side, 7);
    Neon sign = neon_sign(w, i, side, 8);
    box(f, beside(w, i, side, 9), (Vec){-2.2, y, -0.15}, (Vec){2.2, y + 1.6, 0.15}, sign.color, sign.glow);
}

static const double LAMP_HALO = 1.1, LAMP_HALO_SHARE = 0.07; // m, and of the lamp's light
void lamp_head(Frame *f, Pose pose, Vec low, Vec high, Vec color, double glow) {
    box(f, pose, low, high, color, glow);
    halo(f, place(pose, (low.x + high.x) / 2, low.y - 0.05, (low.z + high.z) / 2),
         mul(color, glow * LAMP_HALO_SHARE), LAMP_HALO);
}

void street_lamp(Frame *f, Pose pose, int side) {
    Vec steel = {0.25, 0.25, 0.27};
    double reach = -side * 2.2;
    box(f, pose, (Vec){-0.08, 0, -0.08}, (Vec){0.08, 7, 0.08}, steel, 0);
    box(f, pose, (Vec){fmin(0, reach), 6.9, -0.06}, (Vec){fmax(0, reach), 7.0, 0.06}, steel, 0);
    lamp_head(f, pose, (Vec){reach - 0.3, 6.75, -0.2}, (Vec){reach + 0.3, 6.9, 0.2},
              (Vec){1.0, 0.75, 0.4}, 6);
}

// One segment of the edge of the road over water: a railing and the
// side of the deck.
void deck_edge(Frame *f, World *w, int i, int side) {
    Pose a = segment(w, i);
    double x = across(w, side, DECK_EDGE);
    box(f, a, (Vec){x - 0.15, 0.95, 0}, (Vec){x + 0.05, 1.1, SEGMENT}, STEEL, 0);
    box(f, a, (Vec){x - 0.15, -1.6, 0}, (Vec){x + 0.15, 0, SEGMENT}, CONCRETE, 0);
}

// River cruise boat lying along the river, floodlit: white hull, two
// decks of lit windows and a string of colored lights along the rail.
static void ferry(Frame *f, Pose pose, Vec lights) {
    static const Vec WHITE = {0.85, 0.87, 0.9};
    box(f, pose, (Vec){-4, 0, -18}, (Vec){4, 2.2, 18}, WHITE, 1.0);
    box(f, pose, (Vec){-3.4, 2.2, -13}, (Vec){3.4, 5, 11}, WHITE, 0.6);
    box(f, pose, (Vec){-2.8, 5, -9}, (Vec){2.8, 7.4, 5}, WHITE, 0.6);
    box(f, pose, (Vec){-3.45, 2.9, -12}, (Vec){3.45, 4.3, 10}, WARM_LIGHT, 1.6);
    box(f, pose, (Vec){-2.85, 5.6, -8}, (Vec){2.85, 6.8, 4}, WARM_LIGHT, 1.6);
    box(f, pose, (Vec){-4.05, 1.8, -18}, (Vec){4.05, 2.2, 18}, lights, 1.8);
}

// Now and then, with the given chance per berth, a cruise boat lies on the
// water off this side of segment `i`.
void boats(Frame *f, World *w, int i, int side, double chance) {
    if (i % 40 != 0 || rnd(w, i, side, 40) >= chance) return;
    Pose berth = beside(w, i, side, 22 + 40 * rnd(w, i, side, 41));
    berth.pos.y -= w->scene->drop.depth;
    ferry(f, berth, NEON[(int)(rnd(w, i, side, 42) * NEON_COUNT)]);
}

// Lattice tower lit up: four legs sweeping up into a
// spire, an open arch between the legs, two platforms and a beacon.
// `across` is the angle from its axis, `up` the elevation.
// It is painted in `paint`, or with `bands` in that and white by turns.
int tower(double across, double up, double time, Vec paint, int bands, Vec *color) {
    const double half_base = 0.07;
    double t = up / TOWER_HEIGHT;
    if (t >= 1) return 0;
    double half = half_base * (0.035 + 0.965 * pow(1 - t, 2.4));
    if (fabs(across) > half) return 0;
    if (t < 0.17 && fabs(across) < half * 0.62 * sqrt(1 - t * t / (0.17 * 0.17))) return 0;

    int platform = (t > 0.17 && t < 0.2) || (t > 0.36 && t < 0.385);
    // Each leg is bright along its edges and cross-braced between them.
    double off = fabs(across) / half, panel = t * 26 - floor(t * 26);
    int brace = off > 0.8 || fabs(off - fabs(2 * panel - 1)) < 0.2;
    double lattice = brace ? 1.1 : 0.42;
    int rail = platform && fmod(fabs(across) * 260, 1) < 0.5; // lamps along a platform
    double twinkle = sin(floor(across * 800) * 127.1 + floor(up * 800) * 311.7 +
                         floor(time * 6) * 74.7) * 43758.5453;
    if (bands && (int)(t * 7) % 2) paint = (Vec){0.9, 0.9, 0.85};
    *color = rail ? (Vec){1.9, 1.7, 1.2} : mul(paint, platform ? 1.4 : lattice);
    if (twinkle - floor(twinkle) < 0.05 || t > 0.97) *color = (Vec){2.5, 2.5, 2.3};
    return 1;
}

// Apartment blocks on the far bank, as a band of lit windows along the
// horizon. Returns whether the direction hits one.
int skyline(double azimuth, double up, Vec *color) {
    double along = azimuth * 55, block = floor(along), across = along - block;
    double pick = sin(block * 91.7) * 43758.5453;
    double height = 0.022 + 0.03 * (pick - floor(pick));
    if (across > 0.82 || up > height) return 0;
    double window = sin(floor(across * 7) * 12.9 + floor(up * 450) * 78.2 + block) * 43758.5453;
    int lit = window - floor(window) < 0.45;
    *color = lit ? (Vec){0.8, 0.72, 0.55} : (Vec){0.035, 0.035, 0.045};
    return 1;
}

// The towers of a city's center on the horizon, `half_width` radians to
// either side of `across` 0 and up to `tallest` radians high in the middle.
// Returns whether the direction hits one.
int downtown(double across, double up, double half_width, double tallest, Vec *color) {
    if (fabs(across) >= half_width) return 0;
    double along = across * 90, block = floor(along), within = along - block;
    double middle = 1 - pow((block + 0.5) / (90 * half_width), 2);
    double height = tallest * (0.25 + 0.75 * scatter(block, 7)) * middle;
    if (within > 0.8 || up > height) return 0;
    int lit = scatter(floor(within * 6) + 13 * block, floor(up * 500)) < 0.4;
    *color = lit ? (Vec){0.8, 0.72, 0.55} : (Vec){0.035, 0.035, 0.045};
    return 1;
}

// The horizon is a row of berths, a few of which hold a boat, somewhere
// along the berth. A lamp is no narrower than a column of a small picture
// and no lower than a row of one, or it would come and go between them.
static const double BERTHS = 30, BOATS = 0.3;                   // a radian; share of the berths with a boat
static const double LAMP_WIDTH = 0.008, LAMP_HEIGHT = 0.014;    // rad
static const double LAMP_SECONDS = 7;                           // from one swell of a lamp to the next
static const Vec BOAT_LAMP = {1.0, 0.78, 0.3};

int boat_lamps(const SkyView *v, Vec *color) {
    if (v->up > LAMP_HEIGHT) return 0;
    double along = v->azimuth * BERTHS, berth = floor(along), pick = scatter(berth, 71);
    if (pick >= BOATS) return 0;
    double at = (0.2 + 0.6 * another(pick, 53)) / BERTHS; // where in the berth, clear of its ends
    if (fabs(along / BERTHS - berth / BERTHS - at) > LAMP_WIDTH / 2) return 0;
    *color = mul(BOAT_LAMP, 1.1 + 0.5 * sin(v->time * TWO_PI / LAMP_SECONDS + berth * 2.4));
    return 1;
}

// The lit part of the moon is what lies beyond the terminator: half an
// ellipse from pole to pole, as wide as the phase makes it. The moon leans
// over, as it does when it stands low.
static const double MOON_RADIUS = 0.032, MOON_LEAN = 0.5; // rad
static const Vec MOONSHINE = {1.7, 1.63, 1.3};

Vec moon(double x, double y, double phase, Vec color) {
    if (fabs(x) > MOON_RADIUS || fabs(y) > MOON_RADIUS) return color;
    double across = x * cos(MOON_LEAN) + y * sin(MOON_LEAN), along = y * cos(MOON_LEAN) - x * sin(MOON_LEAN);
    double edge = MOON_RADIUS * MOON_RADIUS - along * along;
    if (across * across > edge) return color;
    return across > cos(TWO_PI / 2 * phase) * sqrt(edge) ? MOONSHINE : color;
}

// Fireworks over a city: every few seconds a shell may burst somewhere ahead,
// throwing out a ring of sparks that spreads, sinks and fades. Where the
// sky has the most fireworks, one launch in five goes off.
static const double SHELL_SECONDS = 4.0, SHELL_LIFE = 2.6, SHELL_CHANCE = 0.2;
static const double SHELL_RADIUS = 0.13; // rad, when fully spread
enum { SHELL_LAUNCHERS = 2 };
// No two shells are alike: one throws a few heavy sparks, another many fine
// ones, and each spark is thick at its head and thins out along its tail.
static const double SPARKS_FEWEST = 10, SPARKS_MORE = 14; // around a burst
static const double SPARK_FINEST = 0.1, SPARK_HEAVIER = 0.3; // half-width at the head, of the gap between sparks

Vec fireworks(const SkyView *v, Vec color) {
    for (int launcher = 0; launcher < SHELL_LAUNCHERS; launcher++) {
        double clock = v->time / SHELL_SECONDS + launcher * 0.5;
        double shell = floor(clock) * SHELL_LAUNCHERS + launcher;
        double age = (clock - floor(clock)) * SHELL_SECONDS / SHELL_LIFE;
        if (age > 1 || scatter(shell, 1) > SHELL_CHANCE * share_of(v->sky->fireworks)) continue;
        double spread = SHELL_RADIUS * (0.6 + 0.4 * scatter(shell, 2)) * (1 - pow(1 - age, 3));
        // Somewhere ahead of the car, to either side of where it is heading.
        double x = v->across + LANDMARK_SIDE - (scatter(shell, 3) - 0.5) * 1.0;
        double y = v->up - (0.13 + 0.12 * scatter(shell, 4)) + 0.04 * age * age; // sparks sink
        double sparks = floor(SPARKS_FEWEST + SPARKS_MORE * scatter(shell, 6));
        double weight = SPARK_FINEST + SPARK_HEAVIER * scatter(shell, 7);
        double away = hypot(x, y), around = atan2(y, x) / TWO_PI * sparks;
        double off_spoke = fabs(around - floor(around + 0.5));
        // A spark is a short streak behind the edge of the burst.
        double tail = spread * (0.55 + 0.4 * age), along = (away - tail) / (spread - tail); // 0 tail, 1 head
        int on_streak = away < spread && away > tail && off_spoke < weight * (0.25 + 0.75 * along);
        int flash = age < 0.08 && away < 0.02;
        if (!on_streak && !flash) continue;
        Vec tint = NEON[(int)(scatter(shell, 5) * NEON_COUNT)];
        double fade = pow(1 - age, 1.5) * (0.6 + 0.4 * scatter(floor(around + 0.5) + shell, v->time));
        color = add(color, mul(lerp((Vec){1, 1, 1}, tint, fmin(1, age * 4)), 3 * fade));
    }
    return color;
}

Vec beam(Beam b, double x, double y, Vec color) {
    double along = x * b.toward_x + y * b.toward_y;
    if (along <= 0 || along >= b.reach) return color;
    double off = fabs(x * b.toward_y - y * b.toward_x) / (0.002 + 0.02 * along);
    return off < 1 ? add(color, mul(b.light, (1 - off) * (1 - along / b.reach))) : color;
}

// This is asked for every bit of sky, so it keeps to what is cheap: the
// beam swings at an even pace, and its direction is as good as of length 1.
Vec searchlight(const Searchlight *s, const SkyView *v, Vec color) {
    double x = v->across - s->across, y = v->up - s->up;
    if (fabs(x) >= s->reach || y <= 0 || y >= s->reach) return color;
    double turn = (v->time + s->ahead) / s->seconds, swing = s->lean * (4 * fabs(turn - floor(turn) - 0.5) - 1);
    return beam((Beam){swing, 1 - swing * swing / 2, s->reach, s->light}, x, y, color);
}

// Aircraft over a city: time goes by in stretches, and in some of them an
// airplane crosses the sky ahead. It is high and far: a point of light, the
// red beacon that warns other aircraft, which swells and fades about once a
// second, and it takes its time over the crossing.
static const double FLIGHT_SECONDS = 60, FLIGHT_CHANCE = 0.9; // a stretch; of one in it where the sky has the most
static const double FLIGHT_SPAN = 0.7;       // rad to either side of ahead that it crosses in a stretch
// It flies over the towers on the horizon, which reach TOWER_HEIGHT: about
// the top of what the camera behind the car sees of the sky, and beyond it,
// where only a camera that looks up finds it.
static const double FLIGHT_FLOOR = 0.21, FLIGHT_CEILING = 0.30; // rad: none flies lower, none higher
// No lower than a row of a small picture is tall, or it would come and go
// between the rows.
static const double BEACON_WIDTH = 0.008, BEACON_HEIGHT = 0.012; // rad
static const double BEACON_SECONDS = 1.2;    // from one swell of the beacon to the next
static const Vec BEACON = {1.0, 0.12, 0.08};

Vec aircraft(const SkyView *v, Vec color) {
    if (v->up > FLIGHT_CEILING) return color; // most of the sky is above them all
    double clock = v->time / FLIGHT_SECONDS, flight = floor(clock), gone = clock - flight;
    if (scatter(flight, 61) > FLIGHT_CHANCE * share_of(v->sky->aircraft)) return color;
    double way = (2 * gone - 1) * FLIGHT_SPAN * (scatter(flight, 63) < 0.5 ? 1 : -1); // to the right, or to the left
    double height = FLIGHT_FLOOR + (FLIGHT_CEILING - FLIGHT_FLOOR - BEACON_HEIGHT) * scatter(flight, 64);
    double x = v->across + LANDMARK_SIDE - way, y = v->up - height;
    if (fabs(x) > BEACON_WIDTH / 2 || fabs(y) > BEACON_HEIGHT / 2) return color;
    double swell = 0.5 + 0.5 * sin(v->time * TWO_PI / BEACON_SECONDS);
    return add(color, mul(BEACON, 0.2 + 2.2 * swell * swell * swell));
}
