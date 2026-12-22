// The weathers there are, and what rain and snow do to the picture.

#include "weather.h"

#include "scenery.h"

// The first is the default.
const Weather WEATHERS[] = {
    [CLEAR] = {"clear", "Clear", .visibility = 90, .haze = {0.012, 0.010, 0.018}, .glare = 1},
    [RAIN] = {"rain", "Rain", .visibility = 60, .haze = {0.018, 0.02, 0.028}, .overcast = 0.75,
              .falling = {.count = 1100, .fall = 9.0, .exposure = 0.045, .width = 0.02,
                          .color = {0.55, 0.65, 0.8}, .glow = 0.9},
              .wet = 1, .glare = 1.7, .lightning = 0.3},
    [SNOW] = {"snow", "Snow", .visibility = 50, .haze = {0.045, 0.045, 0.055}, .overcast = 0.85,
              .falling = {.count = 900, .fall = 1.6, .sway = 0.5, .exposure = 0.03, .width = 0.05,
                          .color = {0.9, 0.92, 1.0}, .glow = 1.3},
              .glare = 1.4},
};
const int WEATHER_COUNT = sizeof(WEATHERS) / sizeof(WEATHERS[0]);

// Lightning: time goes by in stretches of a few seconds, and in some of
// them, at a moment of its own, a bolt lights the sky: a flash, and a
// weaker one right after it, each gone in a blink.
static const double BOLT_SECONDS = 6, BOLT_LIFE = 0.8, BOLT_AGAIN = 0.22; // a stretch; s a bolt lasts; s to its second flash
static const double BOLT_FADE = 9, BOLT_SECOND = 0.7; // per s; of the first flash

double lightning(const World *w) {
    int stretch = (int)(w->time / BOLT_SECONDS);
    if (hash(w, stretch, SALT_LIGHTNING) >= w->weather->lightning) return 0;
    double strikes = (stretch + hash(w, stretch, SALT_LIGHTNING_WHEN) * (1 - BOLT_LIFE / BOLT_SECONDS)) * BOLT_SECONDS;
    double age = w->time - strikes;
    if (age < 0 || age > BOLT_LIFE) return 0;
    double again = age < BOLT_AGAIN ? 0 : BOLT_SECOND * exp(-(age - BOLT_AGAIN) * BOLT_FADE);
    return fmax(exp(-age * BOLT_FADE), again);
}

const Weather *weather_in(const Scene *scene, int asked) {
    if (asked == SNOW && scene->no_snow) asked = RAIN; // too warm for snow
    if (asked == RAIN && scene->no_rain) asked = CLEAR;
    return &WEATHERS[asked];
}

// A wet road throws back the lights that stand on it or beside it, and the
// halos of the lamps over it: call it after light_halos(). Going
// down a column of the picture, road shows the light that is as far above
// the last thing that was not road as the road is below it, so that under a
// car lie its lamps, upside down. The ripples of the water draw the image
// out towards the eye, WET_STRETCH times as long, and it fades out over
// WET_REACH of the height of the picture.
static const double WET_SHINE = 0.85; // share of a light a road wet all over throws back
static const double WET_REACH = 0.22;
enum { WET_STRETCH = 2 };
// Ground that lies lower than the road is drawn as road too: the river
// beside a bridge, the floor of a canyon. In the picture it may lie right
// under a car, and so may the road beyond the car; yet the car's lamps do
// not show in either. So a light shows in a sample only if still water at
// the height of that sample would show it no more than WET_FURTHEST times
// as far below what it stands on.
static const double WET_FURTHEST = 3;

// The row of the picture in which water lying still at `height` shows the
// light that is seen in row `light_row` of column `x`, `inverse_depth` away;
// far below the picture if it shows no such light.
static double still_row(const Frame *f, int x, int light_row, float inverse_depth, double height) {
    if (inverse_depth <= 0) return 1e9;
    Vec image = sample_point(f, x, light_row, inverse_depth);
    image.y = 2 * height - image.y;
    return dot(sub(image, f->eye), f->forward) > 0 ? row_showing(f, image) : 1e9;
}

// How much of a mirror a surface is, 0 to 1, where the road is `wet` that
// much: water is one in any weather. STANDING for what does not lie flat,
// which is what gets mirrored.
static const double STANDING = -1;

static double mirroring(Surface kind, double wet) {
    return kind == WATER ? 1 : kind == ROAD ? wet : STANDING;
}

void reflect_lights(Frame *f, const World *w) {
    double wet = w->weather->wet;
    if (wet <= 0 && !w->scene->drop.water) return; // nothing in the picture mirrors
    for (int x = 0; x < f->width; x++) {
        int above = -1; // the nearest sample up the column that is neither road nor water
        for (int y = 0; y < f->height; y++) {
            int at = y * f->width + x;
            double wet_here = f->inverse_depth[at] > 0 ? mirroring(f->kind[at], wet) : STANDING;
            if (wet_here == STANDING) above = y;
            if (wet_here <= 0) continue;
            int light_row = above - (y - above - 1) / WET_STRETCH, source = light_row * f->width + x;
            double fade = 1 - (y - above) / (WET_REACH * f->height);
            if (above < 0 || source < 0 || fade <= 0) continue;
            double shine = WET_SHINE * wet_here * fade, height = sample_point(f, x, y, f->inverse_depth[at]).y;
            double furthest = above + WET_FURTHEST * (y - above);
            if (f->kind[source] == LIGHT && still_row(f, x, light_row, f->inverse_depth[source], height) <= furthest)
                f->color[at] = as_rgb(add(as_vec(f->color[at]), mul(as_vec(f->color[source]), shine)));
            // The halo of a lamp lies on the water under it too.
            if (f->glaring && still_row(f, x, light_row, f->glare_inverse_depth[source], height) <= furthest)
                mirror_glare(f, source, at, shine);
        }
    }
}

// Rain or snow, as drops in a box of air that travels with the camera. Each
// falls, drifts back against the way the car is going, and comes round again
// at the top; it is drawn as the streak it leaves while the eye takes it in.
static const double AIR_WIDTH = 26, AIR_HEIGHT = 9, AIR_BELOW = 3.5; // m
static const double HEADWIND = 0.3; // share of the camera's speed the drops appear to fly back at
static const double CUT_SPEED = 100; // m/s: a camera faster than this has not moved but cut

// `x` wrapped into the stretch of `size` meters that is centered on 0.
static double wrapped(double x, double size) { return x - size * floor(x / size + 0.5); }

void precipitation(Frame *f, const World *w, Air air) {
    const Drops *d = &w->weather->falling;
    Vec velocity = add(air.wind, (Vec){0, -d->fall, 0});
    for (int i = 0; i < d->count; i++) {
        double sway = d->sway * sin(w->time * 1.3 + i);
        Vec from_eye = {
            wrapped(scatter(i, 1) * AIR_WIDTH + air.drift.x + sway, AIR_WIDTH),
            wrapped(scatter(i, 2) * AIR_HEIGHT + air.drift.y - d->fall * w->time, AIR_HEIGHT) +
                AIR_HEIGHT / 2 - AIR_BELOW,
            wrapped(scatter(i, 3) * AIR_WIDTH + air.drift.z, AIR_WIDTH)};
        Vec head = add(f->eye, from_eye), tail = sub(head, mul(velocity, d->exposure));
        Vec across = mul(f->right, d->width / 2);
        quad(f, sub(head, across), add(head, across), add(tail, across), sub(tail, across),
             d->color, d->glow);
    }
}

// Water thrown up from a wet road by the wheels of `m`, drawn at `pose`: puffs
// that leave the tail, spread, rise and thin out as they fall behind. The
// faster and the larger the vehicle, the more of them and the further back.
static const double SPRAY_SECONDS = 0.6;     // a puff lasts this long
static const double SPRAY_FROM = 8;          // m/s: below this the wheels throw nothing up
static const double SPRAY_PER_METER = 30;    // puffs for every meter of the vehicle's width
static const Vec SPRAY_COLOR = {0.5, 0.56, 0.66};

void spray(Frame *f, Pose pose, Mover m, double wet, double time) {
    if (m.speed < SPRAY_FROM) return;
    int puffs = SPRAY_PER_METER * m.kind->half_width * wet;
    double reach = 0.35 * m.speed * SPRAY_SECONDS; // the air drags a puff along
    for (int k = 0; k < puffs; k++) {
        double age = fmod(time / SPRAY_SECONDS + scatter(k, 5 + m.kind->half_length), 1);
        double side = scatter(k, 6) < 0.5 ? -1 : 1, size = 0.04 + 0.08 * age;
        Vec at = place(pose, side * m.kind->half_width * (0.8 + 0.5 * age * scatter(k, 7)),
                       0.15 + (0.4 + 1.6 * m.kind->half_width * scatter(k, 8)) * age * (1.6 - age),
                       -m.kind->half_length - reach * age);
        Vec across = mul(f->right, size), up = mul(f->up, size);
        quad(f, sub(sub(at, across), up), sub(add(at, across), up), add(add(at, across), up),
             add(sub(at, across), up), SPRAY_COLOR, 0.55 * (1 - age));
    }
}

// The air blows past the camera as the camera moves through it, wherever it
// is: behind the car, or standing by the roadside.
Air blown(Air air, Vec moved, double dt) {
    if (length(moved) < CUT_SPEED * dt) air.wind = mul(moved, -HEADWIND / dt);
    air.drift = add(air.drift, mul(air.wind, dt));
    return air;
}
