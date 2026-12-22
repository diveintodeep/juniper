// Wheels and lamps. See carparts.h.

#include "carparts.h"

static const double RIM_RADIUS = 0.30, WHEEL_X = 0.85;
static const Vec RIM = {0.32, 0.33, 0.36}, RIM_GAP = {0.13, 0.13, 0.15};

// The air lit up around a lamp behind: red, and stronger with the lamp's
// `glow`, so that braking shows.
static const double TAIL_HALO = 0.36, TAIL_HALO_SHARE = 0.3; // m, and of the lamp's light
void tail_halo(Frame *f, Pose pose, Vec lamp, double glow) {
    halo(f, place(pose, lamp.x, lamp.y, lamp.z - 0.05), mul(TAIL_LIGHT, glow * TAIL_HALO_SHARE), TAIL_HALO);
}

// The air lit up in front of a headlight: a faint round haze at the lamp,
// fainter seen from the side, and the start of its beam: wider and thinner
// haze a little way ahead, each HEAD_HALO_FADE of the one before.
static const double HEAD_HALO = 0.55, HEAD_HALO_SHARE = 0.35;
static const double HEAD_HALO_STEP = 0.8, HEAD_HALO_WIDEN = 0.12, HEAD_HALO_FADE = 0.5; // m, m, share
enum { HEAD_HALOS = 3 };
void head_halo(Frame *f, Pose pose, Vec lamp) {
    Vec ahead = sub(place(pose, 0, 0, 1), place(pose, 0, 0, 0));
    double share = HEAD_HALO_SHARE;
    for (int k = 0; k < HEAD_HALOS; k++, share *= HEAD_HALO_FADE) {
        Vec at = place(pose, lamp.x, lamp.y, lamp.z + 0.12 + k * HEAD_HALO_STEP);
        double facing = fmax(0, dot(ahead, normalize(sub(f->eye, at))));
        halo(f, at, mul(HEAD_LIGHT, share * (0.3 + 0.7 * facing)), HEAD_HALO + k * HEAD_HALO_WIDEN);
    }
}

static const double TAIL_GLOW = 2.5, BRAKE_GLOW = 7, HEAD_GLOW = 5;
double tail_glow(Lamps lamps) { return lamps.braking ? BRAKE_GLOW : TAIL_GLOW; }

void tail_lamp(Frame *f, Pose pose, Vec low, Vec high, Lamps lamps) {
    box(f, pose, low, high, TAIL_LIGHT, tail_glow(lamps));
    tail_halo(f, pose, (Vec){(low.x + high.x) / 2, (low.y + high.y) / 2, low.z}, tail_glow(lamps));
}

void head_lamp(Frame *f, Pose pose, Vec low, Vec high) {
    box(f, pose, low, high, HEAD_LIGHT, HEAD_GLOW);
    head_halo(f, pose, (Vec){(low.x + high.x) / 2, (low.y + high.y) / 2, high.z});
}

// One indicator lamp: a box of half-size `half` around `center`.
void indicator(Frame *f, Pose pose, Vec center, Vec half) {
    box(f, pose, sub(center, half), add(center, half), AMBER, INDICATOR_GLOW);
}

// Point on the circle of a wheel centered at height WHEEL_RADIUS.
static Vec wheel_point(Pose pose, double x, double z, double radius, double angle,
                       double floor_y) {
    return place(pose, x, fmax(floor_y, WHEEL_RADIUS + radius * cos(angle)),
                 z + radius * sin(angle));
}

// `roll` is how far the wheel has turned; it moves the three spokes.
static void wheel(Frame *f, Pose pose, int side, double z, double roll) {
    double inner = side * (WHEEL_X - 0.13), outer = side * (WHEEL_X + 0.13);
    double arch = side * (WHEEL_X + 0.115); // just proud of the body side
    Vec hub = place(pose, outer, WHEEL_RADIUS, z), arch_center = place(pose, arch, 0.5, z);
    for (int k = 0; k < 12; k++) {
        double a0 = k * TWO_PI / 12, a1 = (k + 1) * TWO_PI / 12;
        // Dark wheel arch behind the wheel, cut off at the bottom of the body.
        triangle(f, arch_center, wheel_point(pose, arch, z, 0.39, a0, 0.2),
                 wheel_point(pose, arch, z, 0.39, a1, 0.2), TRIM, 0);
        quad(f, wheel_point(pose, inner, z, WHEEL_RADIUS, a0, 0),
             wheel_point(pose, outer, z, WHEEL_RADIUS, a0, 0),
             wheel_point(pose, outer, z, WHEEL_RADIUS, a1, 0),
             wheel_point(pose, inner, z, WHEEL_RADIUS, a1, 0), TRIM, 0);
        quad(f, wheel_point(pose, outer, z, RIM_RADIUS, a0, 0),
             wheel_point(pose, outer, z, WHEEL_RADIUS, a0, 0),
             wheel_point(pose, outer, z, WHEEL_RADIUS, a1, 0),
             wheel_point(pose, outer, z, RIM_RADIUS, a1, 0), TRIM, 0);
        triangle(f, hub, wheel_point(pose, outer, z, RIM_RADIUS, a0 + roll, 0),
                 wheel_point(pose, outer, z, RIM_RADIUS, a1 + roll, 0),
                 k % 4 < 2 ? RIM : RIM_GAP, 0);
    }
}

// A wheel like the car's, `track` meters from the middle of the vehicle.
void wheel_at(Frame *f, Pose pose, int side, double track, double z, double roll) {
    pose.pos = place(pose, side * (track - WHEEL_X), 0, 0);
    wheel(f, pose, side, z, roll);
}
