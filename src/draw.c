// Drawing a world of triangles into a picture. See draw.h.

#include "draw.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "parallel.h"

// Light
static const double AMBIENT = 0.3, MOONLIGHT = 0.5;
static const double BEAM_POWER = 5.0, BEAM_RANGE = 70.0;
static const double BEAM_NARROW = 2.0, BEAM_SPREAD = 0.3; // m wide at the lamp, and wider per m
static const Vec MOON = {0.35, 0.85, -0.4};
static const double NEAR_PLANE = 0.2;

static double edge(Vec a, Vec b, double px, double py) {
    return (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
}

// Where the triangle a, b, c crosses the row of samples at height `py`: the
// columns from `*first` to `*last`, a sample more than it needs on each side.
static void row_span(Vec a, Vec b, Vec c, double py, int *first, int *last) {
    const Vec corner[4] = {a, b, c, a};
    double lo = 1e300, hi = -1e300;
    for (int k = 0; k < 3; k++) {
        Vec p = corner[k], q = corner[k + 1];
        if (fmin(p.y, q.y) - 1e-6 > py || fmax(p.y, q.y) + 1e-6 < py) continue;
        double t = p.y == q.y ? 0 : clamp((py - p.y) / (q.y - p.y), 0, 1);
        double x = p.x + t * (q.x - p.x), other = p.y == q.y ? q.x : x;
        lo = fmin(lo, fmin(x, other));
        hi = fmax(hi, fmax(x, other));
    }
    *first = (int)clamp(floor(lo) - 1, -1e9, 1e9); // the row may lie outside the triangle
    *last = (int)clamp(ceil(hi) + 1, -1e9, 1e9);
}

// Whether the headlight beam, a cone that widens and fades with distance,
// can fall on anything within `radius` of `center`.
static int beam_reaches(const Frame *f, Vec center, double radius) {
    Vec from_lamp = sub(center, f->beam_pos);
    double along = dot(from_lamp, f->beam_dir);
    if (along + radius <= 0 || along - radius >= BEAM_RANGE) return 0;
    double off_axis = dot(from_lamp, from_lamp) - along * along; // squared
    double reach = radius + BEAM_NARROW + BEAM_SPREAD * (along + radius);
    return off_axis < reach * reach;
}

// The beam as the camera sees it. The point seen in a sample lies at
// eye + depth * ray, and ray = right * sx + up * sy + forward for the sample's
// place (sx, sy) in the picture; so the distance of that point along the beam
// and from the lamp follow from a few numbers that are the same for a frame.
typedef struct {
    double along_eye, along_x, along_y, along_forward; // of the eye and of the ray, along the beam
    double eye_eye, eye_x, eye_y, eye_forward;         // of the eye from the lamp, with itself and the ray
} BeamView;

static BeamView beam_view(const Frame *f) {
    Vec eye = sub(f->eye, f->beam_pos);
    return (BeamView){dot(eye, f->beam_dir), dot(f->right, f->beam_dir), dot(f->up, f->beam_dir),
                      dot(f->forward, f->beam_dir), dot(eye, eye), dot(eye, f->right),
                      dot(eye, f->up), dot(eye, f->forward)};
}

// How strongly the beam falls on what the sample at column x, row y shows at 1/depth `inv`.
static double beam_on_sample(const Frame *f, const BeamView *v, int x, int y, double inv) {
    double depth = 1 / inv;
    double sx, sy;
    sample_tangents(f, x, y, &sx, &sy);
    double along = v->along_eye + depth * (v->along_x * sx + v->along_y * sy + v->along_forward);
    if (along <= 0 || along >= BEAM_RANGE) return 0;
    double from_lamp = v->eye_eye + 2 * depth * (v->eye_x * sx + v->eye_y * sy + v->eye_forward) +
                       depth * depth * (sx * sx + sy * sy + 1); // squared
    double off_axis = from_lamp - along * along, reach = BEAM_NARROW + BEAM_SPREAD * along;
    if (off_axis >= reach * reach) return 0;
    return BEAM_POWER * (1 - sqrt(fmax(off_axis, 0)) / reach) * (1 - along / BEAM_RANGE);
}

// How a surface is painted: its color as the sky lights it, what the full
// headlight beam adds to that, and its kind. The beam is worked out sample by
// sample: lit once for a whole triangle, the road in front of the car would
// flash as its pieces pass through the beam.
typedef struct {
    Vec color, in_beam;
    int beamed; // whether the beam reaches it
    Surface kind;
    unsigned char faded; // as Frame.faded
} Coat;

struct Waiting { Vec a, b, c; Coat coat; };

// Fill the rows from `top_row` up to `end_row` of a triangle: a, b, c hold
// screen x, y and 1/depth. A sample is inside where its three weights, each
// an edge function over the area, are not negative; a weight has the sign of
// its edge function, which is tried before the division.
static void fill_triangle(Frame *f, const Waiting *w, const BeamView *beam, int top_row, int end_row) {
    Vec a = w->a, b = w->b, c = w->c;
    Coat coat = w->coat;
    double area = edge(a, b, c.x, c.y);
    if (fabs(area) < 1e-9) return;
    double left = fmin(a.x, fmin(b.x, c.x)), right = fmax(a.x, fmax(b.x, c.x));
    double top = fmin(a.y, fmin(b.y, c.y)), bottom = fmax(a.y, fmax(b.y, c.y));
    if (right < 0 || left > f->width || bottom < top_row || top > end_row) return; // out of these rows
    int x0 = clamp(floor(left), 0, f->width - 1), x1 = clamp(ceil(right), 0, f->width - 1);
    int y0 = clamp(floor(top), top_row, end_row - 1), y1 = clamp(ceil(bottom), top_row, end_row - 1);
    int negative = area < 0;
    for (int y = y0; y <= y1; y++) {
        int first, last;
        row_span(a, b, c, y + 0.5, &first, &last);
        if (first < x0) first = x0;
        if (last > x1) last = x1;
        for (int x = first; x <= last; x++) {
            double ea = edge(b, c, x + 0.5, y + 0.5), eb = edge(c, a, x + 0.5, y + 0.5);
            if ((ea != 0 && (ea < 0) != negative) || (eb != 0 && (eb < 0) != negative)) continue;
            double wa = ea / area, wb = eb / area, wc = 1 - wa - wb;
            if (wc < 0) continue;
            float inv = wa * a.z + wb * b.z + wc * c.z;
            int at = y * f->width + x;
            if (inv > f->inverse_depth[at]) {
                f->inverse_depth[at] = inv;
                f->color[at] = as_rgb(!coat.beamed ? coat.color
                                                   : add(coat.color, mul(coat.in_beam, beam_on_sample(f, beam, x, y, inv))));
                f->kind[at] = coat.kind;
                f->faded[at] = coat.faded;
            }
        }
    }
}

static Vec to_view(const Frame *f, Vec p) {
    Vec d = sub(p, f->eye);
    return (Vec){dot(d, f->right), dot(d, f->up), dot(d, f->forward)};
}

static Vec to_screen(const Frame *f, Vec v) {
    // A sample is twice as tall as it is wide, like a terminal cell.
    return (Vec){f->width / 2.0 + f->focal * v.x / v.z,
                 f->height / 2.0 - f->focal / 2 * v.y / v.z, 1 / v.z};
}

// Light of the sky falling on a surface: ambient and the moon.
static double skylight(const Frame *f, Vec center, Vec normal) {
    if (dot(normal, sub(f->eye, center)) < 0) normal = mul(normal, -1);
    return AMBIENT + MOONLIGHT * fmax(0, dot(normal, normalize(MOON)));
}

void surface(Frame *f, Vec a, Vec b, Vec c, Vec color, Surface kind, double glow) {
    Vec normal = cross(sub(b, a), sub(c, a));
    double size = length(normal);
    if (size < 1e-12) return;

    // Clip against the near plane; a triangle becomes at most a quad.
    Vec v[3] = {to_view(f, a), to_view(f, b), to_view(f, c)}, poly[4];
    int n = 0;
    for (int i = 0; i < 3; i++) {
        Vec cur = v[i], next = v[(i + 1) % 3];
        int cur_in = cur.z >= NEAR_PLANE, next_in = next.z >= NEAR_PLANE;
        if (cur_in) poly[n++] = to_screen(f, cur);
        if (cur_in != next_in)
            poly[n++] = to_screen(f, lerp(cur, next, (NEAR_PLANE - cur.z) / (next.z - cur.z)));
    }
    // Most of the world is behind the camera or beside the picture: that is
    // found out before working out how it is lit.
    int left = 1, right = 1, above = 1, below = 1;
    for (int k = 0; k < n; k++) {
        left &= poly[k].x < 0;
        right &= poly[k].x > f->width;
        above &= poly[k].y < 0;
        below &= poly[k].y > f->height;
    }
    if (n < 3 || left || right || above || below) return;

    Vec center = mul(add(a, add(b, c)), 1.0 / 3);
    Coat coat = {.kind = kind, .faded = (unsigned char)(f->fading * FADED_AWAY + 0.5)};
    if (kind == LIGHT) {
        coat.color = mul(color, glow);
    } else {
        Vec to_a = sub(a, center), to_b = sub(b, center), to_c = sub(c, center);
        double reach = sqrt(fmax(dot(to_a, to_a), fmax(dot(to_b, to_b), dot(to_c, to_c))));
        coat.color = mul(color, f->surface_gain * skylight(f, center, mul(normal, 1 / size)));
        coat.in_beam = mul(color, f->surface_gain);
        coat.beamed = beam_reaches(f, center, reach);
    }
    if (f->waiting_count + 2 > f->waiting_room) {
        f->waiting_room = 2 * f->waiting_room + 1024;
        f->waiting = realloc(f->waiting, sizeof(Waiting) * f->waiting_room);
        f->waiting_rows = realloc(f->waiting_rows, sizeof(Rows) * f->waiting_room);
    }
    for (int k = 1; k + 1 < n; k++) {
        // Never fewer rows than the triangle touches: far outside the
        // picture is held to just outside it.
        double top = fmin(poly[0].y, fmin(poly[k].y, poly[k + 1].y));
        double bottom = fmax(poly[0].y, fmax(poly[k].y, poly[k + 1].y));
        f->waiting_rows[f->waiting_count] = (Rows){(int)floor(fmin(f->height + 1, fmax(top, -1))),
                                                   (int)ceil(fmax(-1, fmin(bottom, f->height + 1)))};
        f->waiting[f->waiting_count++] = (Waiting){poly[0], poly[k], poly[k + 1], coat};
    }
}

// The picture is painted in bands of rows, which the threads take one after
// another: in each band the triangles are filled in the order they were
// drawn, so the picture is the same however many threads there are.
enum { BANDS_EACH = 4 };

typedef struct {
    Frame *f;
    BeamView beam;
    int bands;
    atomic_int next; // band
} Painting;

static void *paint_bands(void *arg) {
    Painting *p = arg;
    Frame *f = p->f;
    for (int band; (band = atomic_fetch_add(&p->next, 1)) < p->bands;) {
        int top = f->height * band / p->bands, end = f->height * (band + 1) / p->bands;
        // A band looks at every triangle, and there are many bands: which
        // rows a triangle touches is kept apart from the triangle, small
        // enough to run through quickly.
        for (int k = 0; k < f->waiting_count; k++) {
            Rows rows = f->waiting_rows[k];
            if (rows.bottom < top || rows.top > end) continue;
            fill_triangle(f, &f->waiting[k], &p->beam, top, end);
        }
    }
    return NULL;
}

void paint(Frame *f) {
    Painting painting = {f, beam_view(f), threads_used() * BANDS_EACH, 0};
    on_every_processor(paint_bands, &painting);
    f->waiting_count = 0;
}

void halo(Frame *f, Vec at, Vec color, double radius) {
    if (f->halo_count == f->halo_room) {
        f->halo_room = 2 * f->halo_room + 64;
        f->halos = realloc(f->halos, sizeof(Halo) * f->halo_room);
    }
    f->halos[f->halo_count++] = (Halo){at, mul(color, 1 - f->fading), radius};
}

// A halo narrower than HALO_LEAST samples is too small to show, and one
// wider than HALO_MOST of the picture's width is held to that: close up, a
// lamp would otherwise light the whole picture. However many halos overlap,
// the light they add stays below GLARE_MOST.
static const double HALO_LEAST = 1.5, HALO_MOST = 0.1, GLARE_MOST = 0.6;

void light_halos(Frame *f, double spread) {
    if (f->glaring) {
        memset(f->glare, 0, sizeof(Rgb) * f->width * f->height);
        memset(f->glare_inverse_depth, 0, sizeof(float) * f->width * f->height);
    }
    f->glaring = 0;
    for (int k = 0; spread > 0 && k < f->halo_count; k++) {
        Halo h = f->halos[k];
        Vec seen = to_view(f, h.at);
        if (seen.z < NEAR_PLANE) continue;
        Vec p = to_screen(f, seen);
        int x = (int)floor(p.x), y = (int)floor(p.y);
        if (x < 0 || x >= f->width || y < 0 || y >= f->height) continue;
        if (f->inverse_depth[y * f->width + x] > p.z) continue; // its lamp is hidden
        double reach = fmin(f->focal * h.radius * spread / seen.z, HALO_MOST * f->width);
        if (reach < HALO_LEAST) continue;
        int across = (int)reach, down = across / 2; // a sample is twice as tall as it is wide
        for (int v = y - down < 0 ? 0 : y - down; v <= y + down && v < f->height; v++) {
            for (int u = x - across < 0 ? 0 : x - across; u <= x + across && u < f->width; u++) {
                double near = 1 - hypot(u + 0.5 - p.x, 2 * (v + 0.5 - p.y)) / reach;
                if (near <= 0) continue;
                Rgb *lit = &f->glare[v * f->width + u];
                float *nearest = &f->glare_inverse_depth[v * f->width + u];
                if (p.z > *nearest) *nearest = p.z;
                float share = near * near * near; // bright by the lamp, thin haze further out
                *lit = (Rgb){lit->r + share * h.color.x, lit->g + share * h.color.y, lit->b + share * h.color.z};
            }
        }
        f->glaring = 1;
    }
    f->halo_count = 0;
}

void mirror_glare(Frame *f, int from, int to, double share) {
    if (!f->glaring) return;
    Rgb seen = f->glare[from], *lit = &f->glare[to];
    *lit = (Rgb){lit->r + share * seen.r, lit->g + share * seen.g, lit->b + share * seen.b};
}

Vec glare_on(const Frame *f, int x, int y) {
    if (!f->glaring) return (Vec){0, 0, 0};
    Vec lit = as_vec(f->glare[y * f->width + x]);
    double most = fmax(lit.x, fmax(lit.y, lit.z));
    return most > 0 ? mul(lit, 1 / (1 + most / GLARE_MOST)) : lit;
}

void frame_resize(Frame *f, int width, int height) {
    size_t samples = (size_t)width * height;
    f->width = width;
    f->height = height;
    f->inverse_depth = realloc(f->inverse_depth, sizeof(float) * samples);
    f->color = realloc(f->color, sizeof(Rgb) * samples);
    f->kind = realloc(f->kind, samples);
    f->faded = realloc(f->faded, samples);
    free(f->glare);
    f->glare = calloc(samples, sizeof(Rgb));
    free(f->glare_inverse_depth);
    f->glare_inverse_depth = calloc(samples, sizeof(float));
    f->glaring = 0;
    f->sky = realloc(f->sky, sizeof(Vec) * samples);
    f->sky_known = realloc(f->sky_known, samples);
}

void frame_free(Frame *f) {
    free(f->inverse_depth);
    free(f->color);
    free(f->kind);
    free(f->faded);
    free(f->glare);
    free(f->glare_inverse_depth);
    free(f->halos);
    free(f->sky);
    free(f->sky_known);
    free(f->waiting);
    free(f->waiting_rows);
    *f = (Frame){0};
}

void triangle(Frame *f, Vec a, Vec b, Vec c, Vec color, double glow) {
    surface(f, a, b, c, color, glow > 0 ? LIGHT : SCENERY, glow);
}

void quad(Frame *f, Vec a, Vec b, Vec c, Vec d, Vec color, double glow) {
    triangle(f, a, b, c, color, glow);
    triangle(f, a, c, d, color, glow);
}

void box(Frame *f, Pose pose, Vec lo, Vec hi, Vec color, double glow) {
    static const int FACES[5][4] = {
        {0, 4, 6, 2}, {1, 3, 7, 5}, {0, 2, 3, 1}, {4, 5, 7, 6}, {2, 6, 7, 3}};
    Vec p[8];
    for (int i = 0; i < 8; i++)
        p[i] = place(pose, i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z);
    for (int k = 0; k < 5; k++)
        quad(f, p[FACES[k][0]], p[FACES[k][1]], p[FACES[k][2]], p[FACES[k][3]], color, glow);
}

void lathe(Frame *f, Pose pose, const Ring *profile, int rings, double scale,
                  double turn, Vec color) {
    enum { SIDES = 7 };
    for (int r = 0; r + 1 < rings; r++) {
        Ring lo = profile[r], hi = profile[r + 1];
        for (int k = 0; k < SIDES; k++) {
            double a0 = turn + k * TWO_PI / SIDES, a1 = turn + (k + 1) * TWO_PI / SIDES;
            quad(f, place(pose, lo.radius * scale * cos(a0), lo.y * scale, lo.radius * scale * sin(a0)),
                 place(pose, lo.radius * scale * cos(a1), lo.y * scale, lo.radius * scale * sin(a1)),
                 place(pose, hi.radius * scale * cos(a1), hi.y * scale, hi.radius * scale * sin(a1)),
                 place(pose, hi.radius * scale * cos(a0), hi.y * scale, hi.radius * scale * sin(a0)),
                 color, 0);
        }
    }
}

void loft(Frame *f, Pose pose, Rect bottom, Rect top, Vec color, double glow) {
    static const int SIGN[5][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
    Vec low[5], high[5];
    for (int k = 0; k < 5; k++) {
        low[k] = place(pose, bottom.center.x + SIGN[k][0] * bottom.half_x, bottom.center.y,
                       bottom.center.z + SIGN[k][1] * bottom.half_z);
        high[k] = place(pose, top.center.x + SIGN[k][0] * top.half_x, top.center.y,
                        top.center.z + SIGN[k][1] * top.half_z);
    }
    for (int k = 0; k < 4; k++) quad(f, low[k], low[k + 1], high[k + 1], high[k], color, glow);
    quad(f, high[0], high[1], high[2], high[3], color, glow);
}
