// How a car is drawn. See cars.h.

#include "cars.h"

#include "carparts.h"

// Cross-sections of the body from tail to nose (length 4.78, width 1.92,
// height 1.62). From one station to the next the body has a lower side
// (bottom to belt line), widest at the waist and leaning in over a shoulder
// to the belt line, an upper side (belt to roof edge) and a top surface,
// which is glass where the flag says so. The tail ends in the flat
// face of the liftgate and the nose in the face under the light bar; what
// stands out from those, the bumpers and the spoiler, is added by trim().
typedef struct {
    double z, bottom, belt, roof, half_width, half_roof;
    int glass_top;
    double rake; // m the bottom lies behind the belt line: a face that leans back
    double shoulder; // m the belt line lies inside the widest of the body
} Station;

// The side windows, from the rear tip to the front one: how far up the upper
// side of the body the glass begins and ends at `z`, 0 at the belt line and
// 1 at the edge of the roof. What is left of the upper side is pillar.
typedef struct { double z, low, high; } Pane;

// The shape of a car: its body, its windows, where its wheels are and what
// is fitted to its two ends.
typedef struct Shape Shape;
struct Shape {
    const Station *stations;
    int count;
    const Pane *panes;
    int pane_count;
    double pillar_from, pillar_to; // the black pillar between the doors
    double rear_axle, front_axle, track; // `track`: from the middle to a wheel
    void (*fit)(Frame *f, Pose pose, const Shape *shape, Vec paint, Lamps lamps);
};
enum { MOST_STATIONS = 14 };
#define COUNT(table) (sizeof(table) / sizeof((table)[0]))

static void trim(Frame *f, Pose pose, const Shape *shape, Vec paint, Lamps lamps);
static void fittings(Frame *f, Pose pose, const Shape *shape, Vec paint, Lamps lamps);

// The self-driving car, after photographs of the real one.
static const Station JUNIPER_BODY[] = {
    {-2.275, 0.30, 1.14, 1.14, 0.80, 0.66, 0, 0, 0.03}, // liftgate face: the corners of the tail are rounded
    // The belt line rises toward the tail: the body is tall there, the glass low.
    // Over the rear wheel the body is at its widest and the cabin has drawn
    // in above it: the rear fender is a broad shoulder that runs to the tail light.
    {-2.180, 0.22, 1.15, 1.20, 0.915, 0.69, 1, 0, 0.10}, // base of the rear window
    {-1.750, 0.21, 1.15, 1.34, 0.965, 0.63, 1, 0, 0.17}, // the roof is one arc from the tail to
    {-1.250, 0.20, 1.13, 1.49, 0.965, 0.58, 1, 0, 0.16}, //   its peak over the front seats
    {-0.700, 0.20, 1.10, 1.57, 0.95, 0.62, 1, 0, 0.12},
    {-0.150, 0.20, 1.07, 1.595, 0.945, 0.63, 1, 0, 0.11}, // roof peak
    {0.300, 0.20, 1.05, 1.545, 0.945, 0.63, 1, 0, 0.10}, // top of the windshield, which lies back
    {0.700, 0.20, 1.035, 1.41, 0.95, 0.68, 1, 0, 0.10}, //   and is steeper further down
    // The hood is short. It goes on from the windshield with little of a
    // bend, and rolls down ever more steeply to the light bar.
    {1.360, 0.20, 0.98, 1.03, 0.96, 0.76, 0, 0, 0.14},  // base of the windshield
    {1.750, 0.21, 0.93, 0.96, 0.95, 0.80, 0, 0, 0.10},
    {2.070, 0.22, 0.86, 0.88, 0.94, 0.77, 0, 0, 0.07},
    {2.230, 0.22, 0.80, 0.82, 0.89, 0.72, 0, 0, 0.02},
    // The corners of the nose are rounded: the body narrows toward
    // the face. The light bar is the foremost of the car; under it the face
    // leans back.
    {2.320, 0.22, 0.745, 0.765, 0.80, 0.64, 0, 0.06, 0},
    {2.380, 0.22, 0.70, 0.715, 0.66, 0.54, 0, 0.12, 0},
};
// The pillars at the windshield and behind the rear window are in paint. The
// one at the windshield is slender: the glass of the door follows the edge of
// the windshield down to the mirror, where it ends upright. Toward the tail
// the glass keeps close under the roof, and behind the rear door its lower
// edge sweeps up to a point high over the rear wheel: behind it the pillar
// is broad.
static const Pane JUNIPER_GLASS[] = {
    {-1.62, 0.62, 0.70}, {-1.45, 0.28, 0.78}, {-1.25, 0.10, 0.88}, {-0.60, 0.05, 0.95},
    {0.35, 0.05, 0.96}, {0.80, 0.05, 0.95}, {1.00, 0.05, 0.80}};
static const Shape JUNIPER = {JUNIPER_BODY, COUNT(JUNIPER_BODY), JUNIPER_GLASS, COUNT(JUNIPER_GLASS),
                              -0.22, -0.08, -1.39, 1.50, 0.85, trim}; // wheelbase 2.89

// A sedan: lower, with a trunk behind the rear window and a painted roof.
static const Station SEDAN_BODY[] = {
    {-2.300, 0.32, 0.90, 0.92, 0.88, 0.78, 0, 0, 0.03}, // end of the trunk
    {-1.550, 0.24, 0.96, 0.99, 0.91, 0.74, 1, 0, 0.06}, // base of the rear window
    {-0.950, 0.22, 0.97, 1.40, 0.92, 0.58, 0, 0, 0.08}, // top of the rear window
    {-0.100, 0.22, 0.96, 1.45, 0.92, 0.57, 0, 0, 0.08}, // roof peak
    {0.450, 0.22, 0.95, 1.40, 0.92, 0.57, 1, 0, 0.08},  // top of the windshield
    {1.200, 0.22, 0.93, 0.96, 0.92, 0.76, 0, 0, 0.10},  // base of the windshield
    {2.050, 0.24, 0.80, 0.82, 0.90, 0.74, 0, 0, 0.04},  // hood
    {2.300, 0.28, 0.66, 0.68, 0.84, 0.70, 0, 0, 0},  // nose
};
static const Pane SEDAN_GLASS[] = {
    {-1.42, 0.30, 0.34}, {-1.00, 0.08, 0.84}, {0.40, 0.08, 0.84}, {0.98, 0.08, 0.14}};
static const Shape SEDAN = {SEDAN_BODY, COUNT(SEDAN_BODY), SEDAN_GLASS, COUNT(SEDAN_GLASS),
                            -0.25, -0.12, -1.35, 1.40, 0.80, fittings};

// A boxy sport utility vehicle: tall, with a flat roof and an upright tailgate.
static const Station SUV_BODY[] = {
    {-2.320, 0.34, 1.10, 1.12, 0.93, 0.82, 1, 0, 0.03}, // tailgate, under its window
    {-2.100, 0.26, 1.08, 1.70, 0.95, 0.68, 0, 0, 0.05}, // rear edge of the roof
    {0.300, 0.24, 1.05, 1.72, 0.95, 0.68, 1, 0, 0.05},  // top of the windshield
    {1.100, 0.24, 1.02, 1.08, 0.95, 0.80, 0, 0, 0.08},  // base of the windshield
    {2.000, 0.26, 0.98, 1.00, 0.94, 0.80, 0, 0, 0.04},  // hood
    {2.300, 0.30, 0.88, 0.90, 0.90, 0.76, 0, 0, 0},  // nose
};
static const Pane SUV_GLASS[] = {
    {-2.02, 0.10, 0.82}, {-1.20, 0.08, 0.84}, {0.22, 0.08, 0.84}, {0.92, 0.08, 0.14}};
static const Shape SUV = {SUV_BODY, COUNT(SUV_BODY), SUV_GLASS, COUNT(SUV_GLASS),
                          -0.32, -0.20, -1.40, 1.42, 0.84, fittings};
static const double GLASS_PROUD = 0.02; // m the side glass stands out of the panel it lies on

static const double CLADDING = 0.10; // black trim along the bottom of the body
static const double WAIST = 0.72, TUCK = 0.05; // under the waist the side tucks in this far at the sill
static const double CROWN = 0.04; // m the middle of a hood or a roof stands over its edges

static const Vec SIDE_GLASS = {0.06, 0.075, 0.10}; // framed by paint, so it can be darker
static const Vec PLASTIC = {0.1, 0.1, 0.11}; // unpainted: the lower bumpers and the sills

// The cross-section of the body of `shape` at `z`: the body runs smoothly
// through its stations.
static Station section(const Shape *shape, double z) {
    const Station *st = shape->stations;
    int k = 0, last = shape->count - 1;
    while (k + 2 <= last && z > st[k + 1].z) k++;
    const Station *p[4] = {&st[k > 0 ? k - 1 : 0], &st[k], &st[k + 1], &st[k + 2 <= last ? k + 2 : last]};
    double zs[4] = {p[0]->z, p[1]->z, p[2]->z, p[3]->z}, at = clamp(z, zs[1], zs[2]);
#define SMOOTH(field) smooth(zs, (double[4]){p[0]->field, p[1]->field, p[2]->field, p[3]->field}, at)
    return (Station){z, SMOOTH(bottom), SMOOTH(belt), SMOOTH(roof), SMOOTH(half_width),
                     SMOOTH(half_roof), p[1]->glass_top, SMOOTH(rake), SMOOTH(shoulder)};
#undef SMOOTH
}

// How far back a raked face stands, as a share of its rake, at `down` of the
// way from the belt line (0) to the bottom (1). Under the light bar the face
// goes in for the headlights, comes out again as the bumper, and only its
// bottom edge is tucked under.
static double set_back(double down) {
    static const double AT[][2] = {{0, 0}, {0.27, 0.35}, {0.42, 0.05}, {0.85, 0.15}, {1, 0.60}};
    down = clamp(down, 0, 1);
    int k = 0;
    while (down > AT[k + 1][0]) k++;
    return AT[k][1] + (down - AT[k][0]) / (AT[k + 1][0] - AT[k][0]) * (AT[k + 1][1] - AT[k][1]);
}
enum { RAKE_SLICES = 6 };

// Point on the lower side of the body at station `s`, at height `y`: where
// the station is raked, the lower it is the further back.
static Vec on_lower_side(Pose pose, Station s, double x, double y) {
    return place(pose, x, y, s.z - s.rake * set_back((s.belt - y) / (s.belt - s.bottom)));
}

// One end of a strip of the lower side: at station `s` and `x` from the
// middle, from the height `low` to `high`; at `low` it lies `tuck` m nearer
// the middle than at `high`.
typedef struct {
    Station s;
    double x, low, high, tuck;
} Edge;

// How far from the middle the end `e` is, `up` of the way from `low` to `high`.
static double edge_x(Edge e, double up) {
    return e.x - (e.x < 0 ? -1 : 1) * e.tuck * (1 - up);
}

// A strip of the lower side between two such ends. Where the body is raked
// the strip is laid in slices, so that it follows the curve of the face.
static void lower_side_strip(Frame *f, Pose pose, Edge a, Edge b, Vec color, double glow) {
    int slices = a.s.rake != 0 || b.s.rake != 0 ? RAKE_SLICES : 1;
    for (int k = 0; k < slices; k++) {
        double from = (double)k / slices, to = (double)(k + 1) / slices;
        double a0 = a.low + from * (a.high - a.low), a1 = a.low + to * (a.high - a.low);
        double b0 = b.low + from * (b.high - b.low), b1 = b.low + to * (b.high - b.low);
        quad(f, on_lower_side(pose, a.s, edge_x(a, from), a0), on_lower_side(pose, b.s, edge_x(b, from), b0),
             on_lower_side(pose, b.s, edge_x(b, to), b1), on_lower_side(pose, a.s, edge_x(a, to), a1),
             color, glow);
    }
}

// How finely the body is drawn: a car that is large in the picture gets a
// smooth skin, one that is small the fewest faces that keep its shape.
typedef struct {
    int along;  // slices from one station to the next
    int corner; // faces around the shoulder, and around the edge of the roof
    int lower;  // strips from the sill to the shoulder
    int top;    // strips from the edge of the roof to the middle
    int glass;  // strips from the bottom of a side window to its top
} Detail;
enum { MOST_ALONG = 3 };
static const Detail FINE = {MOST_ALONG, 3, 4, 4, 5}, COARSE = {1, 1, 2, 2, 2};
static const double FINE_FROM = 20; // samples of the picture to a meter of the car

// A point of the body's cross-section: `x` from the middle, `y` over the road.
typedef struct { double x, y; } Across;

static Across between(Across a, Across b, double t) {
    return (Across){a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)};
}

// Around a `corner` of the cross-section, from `from` to `to`.
static Across rounded(Across from, Across corner, Across to, double t) {
    return between(between(from, corner, t), between(corner, to, t), t);
}

// The top of the body at `s`, `x` from the middle: the middle stands CROWN
// over the edges.
static Across on_top(Station s, double x) {
    double across = x / s.half_roof;
    return (Across){x, s.roof + CROWN * (1 - across * across)};
}

// The body has no hard edges: its side turns into the glass at the belt
// line, and the glass into the roof, over SOFT meters to either side. This
// is that as a share of the upper side of `s`.
static const double SOFT = 0.045;
static double soft_share(Station s) {
    return fmin(SOFT / hypot(s.half_roof - (s.half_width - s.shoulder), s.roof - s.belt), 0.3);
}

// The lower side of the body at `s` and the height `y`. It is one curve,
// widest at the waist: under it the side tucks in toward the sill, over it
// the shoulder leans in to the belt line.
static Across lower_side(Station s, double y) {
    double sill = s.bottom + CLADDING, waist = fmin(WAIST, sill + 0.6 * (s.belt - sill));
    double down = clamp((waist - y) / (waist - sill), 0, 1), up = clamp((y - waist) / (s.belt - waist), 0, 1);
    return (Across){s.half_width - TUCK * down * down - s.shoulder * up * up, y};
}

// The upper side of the body at `s`, `up` of the way from the belt line (0)
// to the edge of the roof (1). Below 0 it goes on down the lower side and
// beyond 1 in over the top, as far as the surface is rounded.
static Across upper_side(Station s, double up) {
    Across belt = lower_side(s, s.belt), edge = {s.half_roof, s.roof};
    double soft = soft_share(s), reach = soft * hypot(edge.x - belt.x, edge.y - belt.y);
    if (up < soft)
        return rounded(lower_side(s, belt.y - reach), belt, between(belt, edge, soft),
                       (up + soft) / (2 * soft));
    if (up > 1 - soft)
        return rounded(between(belt, edge, 1 - soft), edge, on_top(s, edge.x - reach),
                       (up - 1 + soft) / (2 * soft));
    return between(belt, edge, up);
}

// A point of the cross-section of `s` on the car, on its left (-1) or right
// (+1) side, `proud` meters out from the skin.
static Vec skin(Pose pose, Station s, int side, Across p, double proud) {
    return on_lower_side(pose, s, side * (p.x + proud), p.y);
}

// Where the `i`th of the faces around the upper side begins: `corner` of
// them around the shoulder, one flat, `corner` around the edge of the roof.
static double upper_face(Station s, int i, int corner) {
    double soft = soft_share(s);
    return i <= corner ? soft * (2.0 * i / corner - 1) : 1 + soft * (2.0 * (i - corner - 1) / corner - 1);
}

// One side of a car, to draw on.
typedef struct {
    Frame *f;
    Pose pose;
    const Shape *shape;
    int side;
} Flank;

// The skin of one side of the body from `a` to `b`: the sill, the lower
// side, around the shoulder to the upper side, around the edge of the roof
// and over the top, which is in the color `top`.
static void skin_slice(const Flank *on, Station a, Station b, Vec paint, Vec top, const Detail *d) {
    Frame *f = on->f;
    Pose pose = on->pose;
    int side = on->side;
    double a_sill = a.bottom + CLADDING, b_sill = b.bottom + CLADDING;
    lower_side_strip(f, pose, (Edge){a, side * lower_side(a, a_sill).x, a.bottom, a_sill, 0},
                     (Edge){b, side * lower_side(b, b_sill).x, b.bottom, b_sill, 0}, PLASTIC, 0);
    double a_shoulder = upper_side(a, upper_face(a, 0, d->corner)).y;
    double b_shoulder = upper_side(b, upper_face(b, 0, d->corner)).y;
    for (int i = 0; i < d->lower; i++) {
        double from = (double)i / d->lower, to = (double)(i + 1) / d->lower;
        Across a0 = lower_side(a, a_sill + from * (a_shoulder - a_sill));
        Across a1 = lower_side(a, a_sill + to * (a_shoulder - a_sill));
        Across b0 = lower_side(b, b_sill + from * (b_shoulder - b_sill));
        Across b1 = lower_side(b, b_sill + to * (b_shoulder - b_sill));
        lower_side_strip(f, pose, (Edge){a, side * a1.x, a0.y, a1.y, a1.x - a0.x},
                         (Edge){b, side * b1.x, b0.y, b1.y, b1.x - b0.x}, paint, 0);
    }
    for (int i = 0; i < 2 * d->corner + 1; i++) {
        Across a0 = upper_side(a, upper_face(a, i, d->corner)), a1 = upper_side(a, upper_face(a, i + 1, d->corner));
        Across b0 = upper_side(b, upper_face(b, i, d->corner)), b1 = upper_side(b, upper_face(b, i + 1, d->corner));
        quad(f, skin(pose, a, side, a0, 0), skin(pose, b, side, b0, 0), skin(pose, b, side, b1, 0),
             skin(pose, a, side, a1, 0), paint, 0);
    }
    double a_rail = upper_side(a, upper_face(a, 2 * d->corner + 1, d->corner)).x;
    double b_rail = upper_side(b, upper_face(b, 2 * d->corner + 1, d->corner)).x;
    for (int i = 0; i < d->top; i++) {
        double from = 1 - (double)i / d->top, to = 1 - (double)(i + 1) / d->top;
        quad(f, skin(pose, a, side, on_top(a, a_rail * from), 0), skin(pose, b, side, on_top(b, b_rail * from), 0),
             skin(pose, b, side, on_top(b, b_rail * to), 0), skin(pose, a, side, on_top(a, a_rail * to), 0),
             top, 0);
    }
}

// The side glass of `shape` at `z`, which lies between its first and last pane.
static Pane pane_at(const Shape *shape, double z) {
    int k = 0;
    while (k + 2 < shape->pane_count && z > shape->panes[k + 1].z) k++;
    Pane a = shape->panes[k], b = shape->panes[k + 1];
    double t = (z - a.z) / (b.z - a.z);
    return (Pane){z, a.low + t * (b.low - a.low), a.high + t * (b.high - a.high)};
}

// A strip of the upper side in `color`, `proud` meters out of the skin,
// between the heights `a` and `b` give for its two ends; it is cut wherever
// the skin under it is.
static void upper_side_strip(const Flank *on, Pane a, Pane b, Vec color, double proud, const Detail *d) {
    Frame *f = on->f;
    Pose pose = on->pose;
    const Shape *shape = on->shape;
    int side = on->side;
    double cuts[MOST_STATIONS * MOST_ALONG + 2];
    int n = 0;
    cuts[n++] = a.z;
    for (int k = 0; k + 1 < shape->count; k++)
        for (int j = 1; j <= d->along; j++) {
            double from = shape->stations[k].z, to = shape->stations[k + 1].z;
            double z = from + (to - from) * j / d->along;
            if (z > a.z && z < b.z) cuts[n++] = z;
        }
    cuts[n++] = b.z;
    for (int k = 0; k + 1 < n; k++) {
        double t0 = (cuts[k] - a.z) / (b.z - a.z), t1 = (cuts[k + 1] - a.z) / (b.z - a.z);
        double low0 = a.low + t0 * (b.low - a.low), high0 = a.high + t0 * (b.high - a.high);
        double low1 = a.low + t1 * (b.low - a.low), high1 = a.high + t1 * (b.high - a.high);
        Station s0 = section(shape, cuts[k]), s1 = section(shape, cuts[k + 1]);
        for (int i = 0; i < d->glass; i++) {
            double from = (double)i / d->glass, to = (double)(i + 1) / d->glass;
            quad(f, skin(pose, s0, side, upper_side(s0, low0 + from * (high0 - low0)), proud),
                 skin(pose, s1, side, upper_side(s1, low1 + from * (high1 - low1)), proud),
                 skin(pose, s1, side, upper_side(s1, low1 + to * (high1 - low1)), proud),
                 skin(pose, s0, side, upper_side(s0, low0 + to * (high0 - low0)), proud), color, 0);
        }
    }
}

// Where a mirror of `shape` stands on its arm: the middle of the underside of
// its black band, at the front tip of the side windows and just over the belt
// line.
static const double MIRROR_OUT = 0.03;  // m from the widest of the body to the middle of the mirror
static const double MIRROR_HALF = 0.11; // half its width, and half its depth:
static const double MIRROR_DEEP = 0.06;
static const double MIRROR_BAND = 0.055; // m from the arm's underside to the top of the black band
static double tip_z(const Shape *shape) { return shape->panes[shape->pane_count - 1].z; }
static Vec mirror_place(const Shape *shape, int side) {
    Station door = section(shape, tip_z(shape));
    return (Vec){side * (door.half_width + MIRROR_OUT), door.belt + 0.02, tip_z(shape)};
}

// A corner of the level rectangle `r` of a mirror on the `side` of a car:
// `across` is -1 at its inner end and +1 at its outer end, which is swept
// back, and `along` -1 at its back and +1 at its front.
static const double MIRROR_SWEEP = 0.06; // m the outer end lies behind the inner one
static Vec mirror_corner(Pose pose, Rect r, int side, int across, int along) {
    return place(pose, r.center.x + side * across * r.half_x, r.center.y,
                 r.center.z + along * r.half_z - MIRROR_SWEEP * (across + 1) / 2);
}

// The faces of a mirror between two such rectangles, and its lid.
static void mirror_shell(Frame *f, Pose pose, Rect bottom, Rect top, int side, Vec color) {
    static const int ROUND[5][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
    for (int k = 0; k < 4; k++)
        quad(f, mirror_corner(pose, bottom, side, ROUND[k][0], ROUND[k][1]),
             mirror_corner(pose, bottom, side, ROUND[k + 1][0], ROUND[k + 1][1]),
             mirror_corner(pose, top, side, ROUND[k + 1][0], ROUND[k + 1][1]),
             mirror_corner(pose, top, side, ROUND[k][0], ROUND[k][1]), color, 0);
    quad(f, mirror_corner(pose, top, side, -1, -1), mirror_corner(pose, top, side, 1, -1),
         mirror_corner(pose, top, side, 1, 1), mirror_corner(pose, top, side, -1, 1), color, 0);
}

// A mirror at `m`, on the `side` of a car whose door is `door` from the
// middle there: a short black arm out of the door carries a housing that is
// wider than it is tall, black underneath and painted over that, rounded
// toward its top and swept back at its outer end, with the glass in its back.
static void mirror(Frame *f, Pose pose, Vec m, double door, int side, Vec paint) {
    double inner = m.x - side * 0.5 * MIRROR_HALF;
    box(f, pose, (Vec){fmin(door, inner), m.y, m.z - 0.04}, (Vec){fmax(door, inner), m.y + 0.035, m.z + 0.04},
        TRIM, 0);
    Rect foot = {{m.x, m.y + 0.03, m.z}, 0.085, 0.045};
    Rect band = {{m.x, m.y + MIRROR_BAND, m.z}, MIRROR_HALF, MIRROR_DEEP};
    Rect waist = {{m.x + side * 0.005, m.y + 0.125, m.z - 0.008}, 0.105, 0.055};
    Rect crown = {{m.x + side * 0.012, m.y + 0.17, m.z - 0.018}, 0.075, 0.035};
    mirror_shell(f, pose, foot, band, side, TRIM);
    mirror_shell(f, pose, band, waist, side, paint);
    mirror_shell(f, pose, waist, crown, side, paint);
    // The glass, just behind the back of the housing.
    Rect low = {{m.x, m.y + 0.07, m.z - MIRROR_DEEP - 0.006}, 0.085, 0}, high = low;
    high.center.y = m.y + 0.135;
    quad(f, mirror_corner(pose, low, side, -1, 0), mirror_corner(pose, low, side, 1, 0),
         mirror_corner(pose, high, side, 1, 0), mirror_corner(pose, high, side, -1, 0), SIDE_GLASS, 0);
}

static void body(Frame *f, Pose pose, const Shape *shape, Vec paint, const Detail *d) {
    for (int k = 0; k + 1 < shape->count; k++) {
        double from = shape->stations[k].z, to = shape->stations[k + 1].z;
        Vec top = shape->stations[k].glass_top ? GLASS : paint;
        for (int j = 0; j < d->along; j++) {
            Station a = section(shape, from + (to - from) * j / d->along);
            Station b = section(shape, from + (to - from) * (j + 1) / d->along);
            for (int side = -1; side <= 1; side += 2)
                skin_slice(&(Flank){f, pose, shape, side}, a, b, paint, top, d);
        }
    }
    Station tail = shape->stations[0], nose = shape->stations[shape->count - 1];
    box(f, pose, (Vec){-tail.half_width, tail.bottom, tail.z},
        (Vec){tail.half_width, tail.belt, tail.z + 0.01}, paint, 0);
    lower_side_strip(f, pose, (Edge){nose, -nose.half_width, nose.bottom, nose.belt, 0},
                     (Edge){nose, nose.half_width, nose.bottom, nose.belt, 0}, paint, 0);

    for (int side = -1; side <= 1; side += 2) {
        Flank flank = {f, pose, shape, side};
        for (int k = 0; k + 1 < shape->pane_count; k++)
            upper_side_strip(&flank, shape->panes[k], shape->panes[k + 1], SIDE_GLASS, GLASS_PROUD, d);
        upper_side_strip(&flank, pane_at(shape, shape->pillar_from), pane_at(shape, shape->pillar_to), TRIM,
                         1.5 * GLASS_PROUD, d);
        mirror(f, pose, mirror_place(shape, side), side * upper_side(section(shape, tip_z(shape)), 0).x, side,
               paint);
    }
}

// What stands out from the body and makes this model recognizable. At the
// back: the lip of the spoiler over a black band that holds the full-width
// tail light, the painted ledge of the bumper, and under it the black lower
// bumper that reaches furthest back, with the plate and a reflector at each
// corner. In front: the full-width light bar on the edge of the hood, the
// headlights as slits under its ends, with an air duct down each corner,
// the plate and the intake.
// A panel on the face of the nose, `half` m to each side of the middle and
// from `low` to `high` m over the road; it leans back as the face does.
static void face_panel(Frame *f, Pose pose, const Shape *shape, double half, double low, double high,
                       Vec color) {
    Station nose = shape->stations[shape->count - 1];
    nose.z += 0.012; // clear of the face
    lower_side_strip(f, pose, (Edge){nose, -half, low, high, 0}, (Edge){nose, half, low, high, 0}, color, 0);
}

// Heights `low` to `high`: over the road, where the band is level, or over
// the belt line, where it follows the edge of the hood.
typedef struct {
    double low, high;
    int over_belt;
} Span;

// A band around a corner of the nose or the tail between `z0` and `z1`, over `span` and
// `layers` thin layers out of the panel. The body must not bend between the
// two.
static void corner_band(const Flank *on, double z0, double z1, Span span, int layers, Vec color,
                        double glow) {
    Frame *f = on->f;
    Pose pose = on->pose;
    int side = on->side;
    Station a = section(on->shape, z0), b = section(on->shape, z1);
    double a_from = span.over_belt ? a.belt : 0, b_from = span.over_belt ? b.belt : 0;
    // Out from the panel sideways and toward that end of the car, so it
    // clears the panel at any angle.
    double out = layers * 0.012, endward = z0 + z1 > 0 ? out : -out;
    double ax = side * (a.half_width + out), bx = side * (b.half_width + out);
    a.z += endward;
    b.z += endward;
    Edge from = {a, ax, a_from + span.low, a_from + span.high, 0};
    Edge to = {b, bx, b_from + span.low, b_from + span.high, 0};
    Vec low0 = on_lower_side(pose, a, ax, from.low), low1 = on_lower_side(pose, b, bx, to.low);
    Vec high0 = on_lower_side(pose, a, ax, from.high);
    // A lamp shines out of its lens: seen from the side it is dim. Without
    // this the corner would flash as it turns edge-on to the camera.
    Vec out_of_lens = normalize(cross(sub(low1, low0), sub(high0, low0)));
    double facing = fabs(dot(out_of_lens, normalize(sub(f->eye, low0))));
    lower_side_strip(f, pose, from, to, color, glow * facing);
}
// The headlights are level slits, whatever the edge of the hood does over them.
static const Span HEADLIGHT_POCKET = {0.53, 0.61, 0}, HEADLIGHT = {0.55, 0.59, 0};
// Where the body of this model bends around the corners of its nose.
enum { NOSE_CORNER_CUTS = 3 };
static const double NOSE_CORNER[NOSE_CORNER_CUTS] = {2.23, 2.32, 2.38};
static const double TAIL_CORNER[2] = {-2.275, -2.18}; // and around the corners of its tail

// A small patch on the lower side of the body, from `z0` to `z1` along the
// car and over `span`.
static void side_patch(const Flank *on, double z0, double z1, Span span, Vec color, double glow) {
    Pose pose = on->pose;
    int side = on->side;
    Station a = section(on->shape, z0), b = section(on->shape, z1);
    double a_from = span.over_belt ? a.belt : 0, b_from = span.over_belt ? b.belt : 0;
    quad(on->f, skin(pose, a, side, lower_side(a, a_from + span.low), 0.012),
         skin(pose, b, side, lower_side(b, b_from + span.low), 0.012),
         skin(pose, b, side, lower_side(b, b_from + span.high), 0.012),
         skin(pose, a, side, lower_side(a, a_from + span.high), 0.012), color, glow);
}

static const double DOOR_HANDLE[2] = {0.02, -1.12}; // m along the car

static void trim(Frame *f, Pose pose, const Shape *shape, Vec paint, Lamps lamps) {
    double tail = tail_glow(lamps);
    box(f, pose, (Vec){-0.76, 1.10, -2.35}, (Vec){0.76, 1.17, -2.18}, paint, 0);    // spoiler lip
    box(f, pose, (Vec){-0.812, 0.96, -2.30}, (Vec){0.812, 1.09, -2.265}, TRIM, 0);  // light band
    box(f, pose, (Vec){-0.82, 1.01, -2.31}, (Vec){0.82, 1.05, -2.295}, TAIL_LIGHT, tail);
    for (int k = -3; k <= 3; k++) tail_halo(f, pose, (Vec){k * 0.27, 1.03, -2.31}, tail);
    box(f, pose, (Vec){-0.78, 0.55, -2.36}, (Vec){0.78, 0.63, -2.265}, paint, 0);   // bumper ledge
    // The lower bumper: narrower at its top, between painted corners.
    box(f, pose, (Vec){-0.76, 0.22, -2.395}, (Vec){0.76, 0.40, -2.265}, PLASTIC, 0);
    box(f, pose, (Vec){-0.60, 0.40, -2.395}, (Vec){0.60, 0.57, -2.265}, PLASTIC, 0);
    box(f, pose, (Vec){-0.26, 0.40, -2.40}, (Vec){0.26, 0.52, -2.39}, PLATE, 0);
    // The light bar is a thin line across the middle; its ends, around the
    // corners, are thicker and brighter.
    box(f, pose, (Vec){-0.67, 0.703, 2.37}, (Vec){0.67, 0.722, 2.40}, HEAD_LIGHT, 2);
    // The chin spans the nose under a narrower intake.
    box(f, pose, (Vec){-0.67, 0.17, 2.20}, (Vec){0.67, 0.24, 2.345}, PLASTIC, 0);
    face_panel(f, pose, shape, 0.45, 0.24, 0.32, TRIM);
    face_panel(f, pose, shape, 0.29, 0.345, 0.485, TRIM); // the plate in its frame
    box(f, pose, (Vec){-0.26, 0.36, 2.385}, (Vec){0.26, 0.47, 2.40}, PLATE, 0);
    for (int side = -1; side <= 1; side += 2) {
        int signalling = lamps.indicator == side;
        Flank flank = {f, pose, shape, side};
        // The band and both light bars wrap around the rounded corners.
        corner_band(&flank, TAIL_CORNER[0], TAIL_CORNER[1], (Span){0.96, 1.09, 0}, 1, TRIM, 0);
        corner_band(&flank, TAIL_CORNER[1], -2.08, (Span){0.96, 1.09, 0}, 1, TRIM, 0);
        corner_band(&flank, TAIL_CORNER[0], TAIL_CORNER[1], (Span){1.01, 1.05, 0}, 2, TAIL_LIGHT, tail);
        corner_band(&flank, TAIL_CORNER[1], -2.14, (Span){1.01, 1.05, 0}, 2, TAIL_LIGHT, tail);
        box(f, pose, (Vec){side * 0.69 - 0.09, 0.40, -2.385}, (Vec){side * 0.69 + 0.09, 0.57, -2.265},
            paint, 0); // corner of the bumper
        box(f, pose, (Vec){side * 0.50 - 0.09, 0.53, -2.40}, (Vec){side * 0.50 + 0.09, 0.56, -2.39},
            TAIL_LIGHT, 0.6); // reflector
        // Around each rounded corner of the nose go the end of the light
        // bar, which is what flashes to indicate, and, level under it, the slit of the headlight in its black pocket;
        // an air duct runs down the corner from there.
        for (int k = 0; k + 1 < NOSE_CORNER_CUTS; k++) {
            double z0 = NOSE_CORNER[k], z1 = NOSE_CORNER[k + 1];
            corner_band(&flank, z0, z1, (Span){-0.005, 0.035, 1}, 1,
                        signalling ? AMBER : HEAD_LIGHT, signalling ? INDICATOR_GLOW : 4);
            corner_band(&flank, z0, z1, HEADLIGHT_POCKET, 1, TRIM, 0);
            corner_band(&flank, z0, z1, HEADLIGHT, 2, HEAD_LIGHT, 3);
            corner_band(&flank, z0, z1, (Span){0.17, 0.26, 0}, 1, PLASTIC, 0); // chin
        }
        corner_band(&flank, 2.25, 2.30, (Span){0.30, HEADLIGHT_POCKET.low, 0}, 1, TRIM, 0);
        head_halo(f, pose, (Vec){side * 0.80, (HEADLIGHT.low + HEADLIGHT.high) / 2, NOSE_CORNER[NOSE_CORNER_CUTS - 1]});
        // The housing of the camera on the fender, behind the front wheel:
        // the side repeater is in it.
        side_patch(&flank, 1.14, 1.21, (Span){0.79, 0.83, 0}, signalling ? AMBER : TRIM,
                   signalling ? INDICATOR_GLOW : 0);
        // The door handles lie flush: a dark dash at the rear edge of each door.
        for (int door = 0; door < 2; door++)
            side_patch(&flank, DOOR_HANDLE[door] - 0.06, DOOR_HANDLE[door] + 0.06, (Span){0.95, 0.98, 0}, TRIM, 0);
        if (signalling) {
            // Behind, the lamp that wraps around the corner.
            indicator(f, pose, (Vec){side * 0.72, 1.03, -2.315}, (Vec){0.07, 0.03, 0.02});
            indicator(f, pose, (Vec){side * 0.92, 1.03, -2.21}, (Vec){0.02, 0.03, 0.06});
        }
    }
}

// What an ordinary car has at its two ends, placed by the shape of its
// body: a lamp at each corner, a plate and an unpainted bumper, and in
// front a grille between the headlights.
static void fittings(Frame *f, Pose pose, const Shape *shape, Vec paint, Lamps lamps) {
    (void)paint;
    Station tail = shape->stations[0], nose = shape->stations[shape->count - 1];
    double back = tail.z, front = nose.z;
    box(f, pose, (Vec){-tail.half_width, tail.bottom - 0.06, back - 0.07},
        (Vec){tail.half_width, tail.bottom + 0.16, back + 0.02}, PLASTIC, 0);
    box(f, pose, (Vec){-0.26, tail.bottom + 0.22, back - 0.02},
        (Vec){0.26, tail.bottom + 0.34, back}, PLATE, 0);
    box(f, pose, (Vec){-nose.half_width, nose.bottom - 0.06, front - 0.02},
        (Vec){nose.half_width, nose.bottom + 0.12, front + 0.06}, PLASTIC, 0);
    box(f, pose, (Vec){-nose.half_width + 0.36, nose.belt - 0.20, front},
        (Vec){nose.half_width - 0.36, nose.belt - 0.05, front + 0.02}, TRIM, 0); // grille
    box(f, pose, (Vec){-0.26, nose.bottom + 0.14, front}, (Vec){0.26, nose.bottom + 0.26, front + 0.03},
        PLATE, 0);
    for (int side = -1; side <= 1; side += 2) {
        double rear = side * (tail.half_width - 0.17), fore = side * (nose.half_width - 0.18);
        tail_lamp(f, pose, (Vec){rear - 0.15, tail.belt - 0.20, back - 0.02},
                  (Vec){rear + 0.15, tail.belt - 0.06, back}, lamps);
        head_lamp(f, pose, (Vec){fore - 0.14, nose.belt - 0.17, front},
                  (Vec){fore + 0.14, nose.belt - 0.07, front + 0.02});
        if (lamps.indicator == side) {
            indicator(f, pose, (Vec){rear, tail.belt - 0.25, back - 0.02}, (Vec){0.13, 0.03, 0.02});
            indicator(f, pose, (Vec){fore, nose.belt - 0.21, front + 0.02}, (Vec){0.12, 0.03, 0.02});
        }
    }
}

// A car of `shape`: its body, what is fitted to it, and four wheels.
static void shaped_car(Frame *f, Pose pose, const Shape *shape, Vec paint, double wheel_roll,
                       Lamps lamps) {
    double away = fmax(1, length(sub(f->eye, pose.pos)));
    body(f, pose, shape, paint, f->focal / away > FINE_FROM ? &FINE : &COARSE);
    shape->fit(f, pose, shape, paint, lamps);
    for (int side = -1; side <= 1; side += 2) {
        wheel_at(f, pose, side, shape->track, shape->rear_axle, wheel_roll);
        wheel_at(f, pose, side, shape->track, shape->front_axle, wheel_roll);
    }
}

void car(Frame *f, Pose pose, Vec paint, double wheel_roll, Lamps lamps) {
    shaped_car(f, pose, &JUNIPER, paint, wheel_roll, lamps);
}

void sedan(Frame *f, Pose pose, Vec paint, double wheel_roll, Lamps lamps) {
    shaped_car(f, pose, &SEDAN, paint, wheel_roll, lamps);
}

void suv(Frame *f, Pose pose, Vec paint, double wheel_roll, Lamps lamps) {
    shaped_car(f, pose, &SUV, paint, wheel_roll, lamps);
}
