// Drawing a world of triangles into a picture: the vectors, where things
// stand, the picture itself and the shapes that are drawn into it.
#ifndef JUNIPER_DRAW_H
#define JUNIPER_DRAW_H

#include <math.h>
#include <stdatomic.h>

typedef struct { double x, y, z; } Vec; // a point, a direction or an RGB color

static inline Vec add(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline Vec sub(Vec a, Vec b) { return (Vec){a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline Vec mul(Vec a, double s) { return (Vec){a.x * s, a.y * s, a.z * s}; }
static inline double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec cross(Vec a, Vec b) {
    return (Vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static inline double length(Vec a) { return sqrt(dot(a, a)); }
static inline Vec normalize(Vec a) { return mul(a, 1.0 / length(a)); }
static inline Vec lerp(Vec a, Vec b, double t) { return add(mul(a, 1 - t), mul(b, t)); }
static inline double clamp(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline Vec heading_forward(double h) { return (Vec){sin(h), 0, cos(h)}; }
static inline Vec heading_right(double h) { return (Vec){cos(h), 0, -sin(h)}; }

static const double TWO_PI = 6.283185307179586;

// A value that runs smoothly through `v` at the places `z`, at `at` between
// the middle two. It never goes beyond its neighbors, so it has no
// bump or hollow that the values do not have.
static inline double smooth(const double z[4], const double v[4], double at) {
    double slope[3], through[2];
    for (int k = 0; k < 3; k++) slope[k] = z[k + 1] > z[k] ? (v[k + 1] - v[k]) / (z[k + 1] - z[k]) : 0;
    for (int k = 0; k < 2; k++) // the slope at each of the middle two: level where the value turns
        through[k] = slope[k] * slope[k + 1] <= 0
                         ? 0 : 2 * slope[k] * slope[k + 1] / (slope[k] + slope[k + 1]);
    double h = z[2] - z[1], t = (at - z[1]) / h, t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * v[1] + (t3 - 2 * t2 + t) * h * through[0] +
           (3 * t2 - 2 * t3) * v[2] + (t3 - t2) * h * through[1];
}

// Where something stands and which way it faces. `right` and `forward`
// follow from `heading`: make a pose with pose_at() and turn it with turned().
typedef struct { Vec pos; double heading; Vec right, forward; } Pose;

static inline Pose pose_at(Vec pos, double heading) {
    return (Pose){pos, heading, heading_right(heading), heading_forward(heading)};
}

static inline Pose turned(Pose pose, double by) { return pose_at(pose.pos, pose.heading + by); }

// Point given in the local frame of `pose`: x right, y up, z forward.
static inline Vec place(Pose pose, double x, double y, double z) {
    Vec p = add(mul(pose.right, x), mul(pose.forward, z));
    return add(pose.pos, (Vec){p.x, y, p.z});
}

// The color of a sample of the picture: as a Vec, in half the memory.
typedef struct { float r, g, b; } Rgb;
static inline Rgb as_rgb(Vec color) { return (Rgb){color.x, color.y, color.z}; }
static inline Vec as_vec(Rgb s) { return (Vec){s.r, s.g, s.b}; }

// A triangle that has been drawn and waits to be painted into the picture.
typedef struct Waiting Waiting;
// Rows of the picture, from `top` to `bottom`.
typedef struct { int top, bottom; } Rows;

// The air a lamp lights up around itself: a round glow that fades out
// `radius` meters from `at`.
typedef struct { Vec at, color; double radius; } Halo;

// What a sample of the picture shows, as far as a wet road cares.
typedef enum {
    SCENERY, // lit by the moon and the headlights
    ROAD,    // lit the same, and wet in the rain: the road and the ground beside it
    WATER,   // lit the same, and a mirror in any weather: a river, a harbor, the sea
    LIGHT,   // shines by itself
} Surface;

typedef enum { SKY_UNKNOWN, SKY_BEING_WORKED_OUT, SKY_KNOWN } SkyKnown;
enum { FADED_AWAY = 255 };

typedef struct {
    int width, height;    // in samples
    double focal;         // horizontal samples per unit of tangent
    float *inverse_depth; // 0 means nothing drawn
    Rgb *color;
    Waiting *waiting;     // what paint() has still to fill in
    Rows *waiting_rows;   // and the rows of the picture that each of those may touch
    int waiting_count, waiting_room;
    unsigned char *kind;  // a Surface: what was drawn there
    double fading;        // how far what is drawn next has faded out, from 0, all there, to 1, gone
    unsigned char *faded; // how far what was drawn there has faded out, from 0 to FADED_AWAY
    Halo *halos;          // what light_halos() has still to lay over the picture
    int halo_count, halo_room;
    Rgb *glare;           // the light of the halos over each sample, where `glaring`
    float *glare_inverse_depth; // and how far the nearest lamp is whose halo lies there; 0 for none
    int glaring;          // whether any halo shows in this frame
    Vec eye, right, up, forward;
    Vec was_right, was_up, was_forward; // the camera's directions a frame ago
    int sky_exposures;    // times the sky is looked at over the frame, to blur a turning camera
    Vec *sky;             // the sky behind each sample as the camera sees it now, where sky_known
    atomic_uchar *sky_known; // a SkyKnown: whether `sky` has been worked out for this frame
    Vec beam_pos, beam_dir; // headlights of the self-driving car
    double surface_gain;    // brightness of lit surfaces; below 1 mutes the scenery
} Frame;

// A halo of `color` around a lamp at `at`, `radius` meters wide in clear air.
// It is as faint as the frame's `fading` makes what is drawn now.
void halo(Frame *f, Vec at, Vec color, double radius);
// Lay the halos drawn so far into the frame's `glare`, each `spread` times
// as wide as in clear air, or none of them if `spread` is 0, as by day. A
// halo shows unless something that has been painted hides its lamp: call it
// after paint().
void light_halos(Frame *f, double spread);
// The light that the halos add to sample (x, y).
Vec glare_on(const Frame *f, int x, int y);
// Add `share` of the glare over sample `from` to that over sample `to`, as
// what lies at `to` throws it back. Call it after light_halos(). A halo hangs
// in the air by its lamp, whatever is seen behind it: glare_inverse_depth
// says how far away that is.
void mirror_glare(Frame *f, int from, int to, double share);

// Make the picture `width` by `height` samples. What was drawn is lost.
void frame_resize(Frame *f, int width, int height);
// Give back the memory of a picture that is no longer drawn into.
void frame_free(Frame *f);

// Where the middle of the sample in column `x`, row `y` lies in the picture,
// as tangents of the angles to the right of and above the way the camera
// faces. A sample is twice as tall as it is wide, like half a terminal cell.
static inline void sample_tangents(const Frame *f, int x, int y, double *right, double *up) {
    *right = (x + 0.5 - f->width / 2.0) / f->focal;
    *up = (f->height / 2.0 - (y + 0.5)) * 2 / f->focal;
}

// The point of the world that the sample in column `x`, row `y` shows, if
// what it shows lies at 1/depth `inverse_depth`.
static inline Vec sample_point(const Frame *f, int x, int y, double inverse_depth) {
    double right, up;
    sample_tangents(f, x, y, &right, &up);
    Vec ray = add(f->forward, add(mul(f->right, right), mul(f->up, up)));
    return add(f->eye, mul(ray, 1 / inverse_depth));
}

// The row of the picture whose samples show `point`, which may be a row
// above or below the picture. The point must lie ahead of the camera.
static inline double row_showing(const Frame *f, Vec point) {
    Vec from_eye = sub(point, f->eye);
    return f->height / 2.0 - dot(from_eye, f->up) / dot(from_eye, f->forward) * f->focal / 2 - 0.5;
}

// Draw a world-space triangle of `kind`; a LIGHT shines with strength `glow`.
// What is drawn shows in the picture after the next paint().
void surface(Frame *f, Vec a, Vec b, Vec c, Vec color, Surface kind, double glow);

// A triangle or a quad of scenery, or with `glow` > 0 a light of that strength.
void triangle(Frame *f, Vec a, Vec b, Vec c, Vec color, double glow);
void quad(Frame *f, Vec a, Vec b, Vec c, Vec d, Vec color, double glow);

// Box between local corners `lo` and `hi` (no bottom face).
void box(Frame *f, Pose pose, Vec lo, Vec hi, Vec color, double glow);

// Surface of revolution around the local y axis: `profile` lists (height,
// radius) pairs from bottom to top and each pair of neighbors becomes a
// ring of faces. `turn` rotates the whole shape.
typedef struct { double y, radius; } Ring;
void lathe(Frame *f, Pose pose, const Ring *profile, int rings, double scale, double turn,
           Vec color);

// A level rectangle around `center`, for the two ends of a loft: four
// slanted faces and a lid between two of them.
typedef struct { Vec center; double half_x, half_z; } Rect;
void loft(Frame *f, Pose pose, Rect bottom, Rect top, Vec color, double glow);

// Fill in what has been drawn since the last time, on as many threads as
// the machine has processors. The camera must not have moved in between.
void paint(Frame *f);

#endif
