#include "picture.h"

#include <math.h>
#include <string.h>

#include "scenery.h"
#include "vehicles.h"

enum { DRAW_BEHIND = 45, DRAW_AHEAD = 90 }; // segments of road

// --- Autonomy view ----------------------------------------------------------

static const Vec PATH_COLOR = {0.15, 0.45, 1.0}, LANE_COLOR = {0.55, 0.8, 1.0};
static const Vec LEAD_COLOR = {1.0, 0.2, 0.08}, SEEN_COLOR = {0.25, 0.9, 1.0};
static const Vec MERGING_COLOR = {1.0, 0.6, 0.05}; // a car on its way into our lane
static const double SENSOR_AHEAD = 70, SENSOR_BEHIND = 25;
// A car entering sensor range is a tentative track, drawn as a faint
// outline on the road, and firms up into a box over this many meters.
static const double ACQUIRE_ZONE = 15;
// The scenery is muted a little so the overlay stands out. The overlay glows stay
// below 1.3: brighter colors wash out to white.
static const double AUTONOMY_SCENERY = 0.75;

// A vehicle in the picture.
typedef struct { Mover mover; Pose pose; Vec color; } Seen;

// How firm a track a vehicle `gap` meters ahead of the car is: below 0 out
// of sensor range, from there up to 1 over the ACQUIRE_ZONE.
static double track_confidence(double gap) {
    double inside = gap > 0 ? SENSOR_AHEAD - gap : SENSOR_BEHIND + gap;
    return fmin(inside / ACQUIRE_ZONE, 1);
}

// Wireframe box around a detected car. `confidence` runs from 0, a faint
// outline on the road, to 1, the full bright box.
static void detection_box(Frame *f, Pose pose, const Vehicle *kind, Vec color, double confidence) {
    const double x = kind->half_width + 0.05, y = (kind->height + 0.1) * confidence;
    const double z = kind->half_length + 0.1, t = 0.07;
    double glow = 0.35 + 0.75 * confidence;
    for (int i = 0; i < 4; i++) {
        double sx = i & 1 ? x : -x, sz = i & 2 ? z : -z, sy = i & 2 ? y : 0.08;
        box(f, pose, (Vec){sx - t, 0, sz - t}, (Vec){sx + t, y, sz + t}, color, glow);
        box(f, pose, (Vec){sx - t, sy - t, -z}, (Vec){sx + t, sy + t, z}, color, glow);
        box(f, pose, (Vec){-x, sy - t, (i & 1 ? z : -z) - t}, (Vec){x, sy + t, (i & 1 ? z : -z) + t},
            color, glow);
    }
}

// Draw what the driving logic sees and intends: the lane it is aiming
// for, the cars it has detected (the one it reacts to in red, one
// indicating its way into that lane in amber), the `oncoming` vehicles
// beyond the median, which it sees and has no need to react to, and the
// path it will follow.
static void draw_autonomy(Frame *f, World *w, const Ego *e, const TrafficCar *cars,
                          const Seen *oncoming, int oncoming_count) {
    for (int i = e->segment; i < e->segment + 22; i++) {
        Pose a = segment(w, i), b = segment(w, i + 1);
        double glow = 0.8 * (1 - (i - e->segment) / 22.0) + 0.3;
        for (int side = -1; side <= 1; side += 2) {
            double edge = lane_offset(e->mover.lane) + side * LANE_WIDTH / 2;
            quad(f, place(a, edge - 0.12, 0.04, 0), place(a, edge + 0.12, 0.04, 0),
                 place(b, edge + 0.12, 0.04, 0), place(b, edge - 0.12, 0.04, 0), LANE_COLOR, glow);
        }
    }

    for (int i = 0; i < TRAFFIC; i++) {
        Mover m = cars[i].mover;
        double confidence = track_confidence(m.s - e->mover.s);
        int is_lead = i == e->plan.lead; // a car it reacts to is always a firm track
        if (confidence < 0 && !is_lead) continue;
        int merging = m.lane == e->mover.lane && m.signalled > 0;
        detection_box(f, road_pose(w, m.s, m.lateral), m.kind,
                      is_lead ? LEAD_COLOR : merging ? MERGING_COLOR : SEEN_COLOR,
                      is_lead ? 1 : confidence);
    }
    for (int k = 0; k < oncoming_count; k++) {
        double confidence = track_confidence(oncoming[k].mover.s - e->mover.s);
        if (confidence >= 0)
            detection_box(f, oncoming[k].pose, oncoming[k].mover.kind, SEEN_COLOR, confidence);
    }

    Pose path[PATH_STEPS];
    predict_path(w, e, path);
    Pose from = e->pose;
    for (int i = 0; i < PATH_STEPS; i++) {
        double glow = 0.8 * (1 - (double)i / PATH_STEPS) + 0.5;
        quad(f, place(from, -0.5, 0.06, 0), place(from, 0.5, 0.06, 0),
             place(path[i], 0.5, 0.06, 0), place(path[i], -0.5, 0.06, 0), PATH_COLOR, glow);
        from = path[i];
    }
}

// The other carriageway is for show: nobody on it decides anything. Each of
// its lanes is an endless line of vehicles at one speed, the fastest by the
// median, a vehicle every ONCOMING_GAP meters give or take.
static const double ONCOMING_GAP = 80, ONCOMING_SPEED[LANES] = {32, 28, 24}; // m and m/s
enum { ONCOMING_MOST = LANES * 8 }; // in the picture at a time

// The oncoming vehicles between `from` and `to` meters along the road after
// `time` seconds, written to `seen`. Returns how many there are.
static int oncoming(World *w, double from, double to, double time, Seen *seen) {
    int count = 0;
    if (w->scene->one_way) return 0;
    for (int lane = 0; lane < LANES; lane++) {
        double speed = ONCOMING_SPEED[lane], run = speed * time; // m its line has moved
        double lateral = median_side(w) * (OPPOSITE_ROAD + lane_offset(lane));
        for (int n = (int)ceil((from + run) / ONCOMING_GAP) - 1; count < ONCOMING_MOST; n++) {
            double s = (n + 0.6 * hash(w, n, SALT_ONCOMING_PLACE + lane)) * ONCOMING_GAP - run;
            if (s > to) break;
            if (s < from) continue;
            Mover m = {.kind = vehicle_kind(hash(w, n, SALT_ONCOMING_KIND + lane)), .s = s, .lateral = lateral,
                       .speed = speed, .wheel_roll = -s / WHEEL_RADIUS};
            seen[count++] = (Seen){m, turned(road_pose(w, s, lateral), TWO_PI / 2),
                                   traffic_color(hash(w, n, SALT_ONCOMING_COLOR + lane))};
        }
    }
    return count;
}

// The road and what stands along it are drawn for a stretch ahead of the car
// and behind it. Over the last of that stretch they fade into the sky, so
// that a building does not come into the picture, or leave it, all at once.
static const double FADE_AHEAD = 75, FADE_BEHIND = 45; // m

// How far segment `i` of the road has faded out, from 0 to 1.
static double fading(const Ego *e, int i) {
    double ahead = i * SEGMENT - e->mover.s;
    double inside = ahead > 0 ? (DRAW_AHEAD * SEGMENT - ahead) / FADE_AHEAD
                              : (DRAW_BEHIND * SEGMENT + ahead) / FADE_BEHIND;
    inside = clamp(inside, 0, 1);
    return 1 - inside * inside * (3 - 2 * inside);
}

void draw_world(Frame *f, World *w, const Ego *e, const TrafficCar *cars, Air air,
                       int autonomy) {
    f->surface_gain = autonomy ? AUTONOMY_SCENERY : 1;
    memset(f->inverse_depth, 0, sizeof(float) * f->width * f->height);
    memset(f->sky_known, SKY_UNKNOWN, (size_t)f->width * f->height);
    int first = e->segment - DRAW_BEHIND < 0 ? 0 : e->segment - DRAW_BEHIND;
    for (int i = first; i < e->segment + DRAW_AHEAD; i++) {
        f->fading = fading(e, i);
        road_segment(f, w, i);
        scenery(f, w, i);
    }
    f->fading = 0;
    Seen seen[TRAFFIC + 1 + ONCOMING_MOST]; // traffic, the car itself, the oncoming
    int count = 0;
    for (int k = 0; k <= TRAFFIC; k++) {
        Mover m = mover(cars, e, k); // the self-driving car is not on rails
        seen[count++] = (Seen){m, k == TRAFFIC ? e->pose : road_pose(w, m.s, m.lateral),
                               k == TRAFFIC ? e->paint : cars[k].color};
    }
    const Seen *others = seen + count;
    count += oncoming(w, first * SEGMENT, (e->segment + DRAW_AHEAD) * SEGMENT, w->time,
                      seen + count);
    for (int k = 0; k < count; k++)
        seen[k].mover.kind->draw(f, seen[k].pose, seen[k].color, seen[k].mover.wheel_roll,
                                 lamps(seen[k].mover, w->time));
    paint(f);
    light_halos(f, w->weather->glare); // before anything falls or is drawn in front of the lamps
    // Before anything else is drawn over the road.
    if (w->weather->wet > 0 || w->scene->drop.water) reflect_in_road(f, w->weather->wet);
    for (int k = 0; k < count && w->weather->wet > 0; k++)
        spray(f, seen[k].pose, seen[k].mover, w->weather->wet, w->time);
    if (autonomy) draw_autonomy(f, w, e, cars, others, (int)(seen + count - others));
    precipitation(f, w, air);
    paint(f);
}

// The sky behind sample (x, y) as the camera sees it now. It is worked out
// once a frame, by whichever thread asks first, and kept for the others.
static Vec sky_behind(const Frame *f, const World *w, int x, int y) {
    size_t i = (size_t)y * f->width + x;
    if (atomic_load(&f->sky_known[i]) == SKY_KNOWN) return f->sky[i];
    double px, py;
    sample_tangents(f, x, y, &px, &py);
    Vec color = sky(w, normalize(add(f->forward, add(mul(f->right, px), mul(f->up, py)))));
    unsigned char unknown = SKY_UNKNOWN;
    if (atomic_compare_exchange_strong(&f->sky_known[i], &unknown, SKY_BEING_WORKED_OUT)) {
        f->sky[i] = color;
        atomic_store(&f->sky_known[i], SKY_KNOWN);
    }
    return color;
}

// The sky toward `dir`: that behind the sample the direction falls in now,
// or, outside the picture, worked out for the direction itself. The sky is
// the same wherever in the picture it is seen, so an exposure of a turning
// camera need not work it out again.
static Vec sky_toward(const Frame *f, const World *w, Vec dir) {
    double ahead = dot(dir, f->forward);
    if (ahead > 0) {
        double x = floor(dot(dir, f->right) / ahead * f->focal + f->width / 2.0);
        double y = floor(f->height / 2.0 - dot(dir, f->up) / ahead * f->focal / 2);
        if (x >= 0 && x < f->width && y >= 0 && y < f->height) return sky_behind(f, w, (int)x, (int)y);
    }
    return sky(w, normalize(dir));
}

// The sky that sample (x, y) shows where nothing is in front of it, blurred
// as the camera turns.
static Vec open_sky(const Frame *f, const World *w, int x, int y) {
    double px, py;
    sample_tangents(f, x, y, &px, &py);
    Vec seen = {0, 0, 0};
    for (int k = 1; k <= f->sky_exposures; k++) { // the last is the camera as it is now
        double t = (double)k / f->sky_exposures;
        Vec dir = add(lerp(f->was_forward, f->forward, t),
                      add(mul(lerp(f->was_right, f->right, t), px),
                          mul(lerp(f->was_up, f->up, t), py)));
        seen = add(seen, mul(sky_toward(f, w, dir), 1.0 / f->sky_exposures));
    }
    return seen;
}

// Water shows the sky upside down: what stands on the far shore, the glow
// of dusk, fireworks. It is a mirror lying level, so the image is as tall
// under the horizon, where the water meets the far shore, as the thing is
// over it. The ripples shift the image from side to side and up and down as
// they pass and break it into glints, and the higher a thing stands the
// fainter it shows, WATER_DEPTH radians up not at all.
static const double WATER_SHINE = 0.8; // share of the sky's light that water throws back
static const double WATER_DEPTH = 0.45;
static const double RIPPLE_SHIFT = 0.006, RIPPLE_HEAVE = 0.12; // rad to the side; share of its height up and down
static const double RIPPLE_ROWS = 260, RIPPLE_PACE = 2.2;      // ripples a rad; rad/s

static Vec mirrored_sky(const Frame *f, const World *w, int x, int y) {
    double px, py;
    sample_tangents(f, x, y, &px, &py);
    Vec dir = normalize(add(f->forward, add(mul(f->right, px), mul(f->up, py))));
    if (dir.y >= 0 || -dir.y >= WATER_DEPTH) return (Vec){0, 0, 0};
    double ripple = sin(dir.y * RIPPLE_ROWS + w->time * RIPPLE_PACE);
    double turn = RIPPLE_SHIFT * ripple;
    Vec up = {dir.x + turn * dir.z, -dir.y * (1 + RIPPLE_HEAVE * ripple), dir.z - turn * dir.x};
    return mul(sky_toward(f, w, up), WATER_SHINE * (0.7 + 0.3 * ripple) * (1 + dir.y / WATER_DEPTH));
}

// The light of sample (x, y): what was drawn there seen through the haze,
// with the sky showing through it as far as it has faded out, or the sky.
Light sample_color(const void *picture, int x, int y) {
    const Frame *f = ((const Picture *)picture)->frame;
    const World *w = ((const Picture *)picture)->world;
    int at = y * f->width + x;
    float inv = f->inverse_depth[at];
    Vec color;
    if (inv > 0) {
        double clear = exp(-1 / (inv * w->weather->visibility));
        Vec drawn = as_vec(f->color[at]);
        if (f->kind[at] == WATER) drawn = add(drawn, mirrored_sky(f, w, x, y));
        color = lerp(w->weather->haze, drawn, clear);
        if (f->faded[at]) color = lerp(color, open_sky(f, w, x, y), (double)f->faded[at] / FADED_AWAY);
    } else {
        color = open_sky(f, w, x, y);
    }
    color = add(color, glare_on(f, x, y));
    return (Light){color.x, color.y, color.z};
}
