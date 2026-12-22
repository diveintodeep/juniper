// The camera: aiming it at the car, and the film that the tour shows.

#include "camera.h"

#include "scenery.h"

const View DEFAULT_VIEW = {0, 0.12, 9.0, 1.9, 0, 1};

static const double FIELD_OF_VIEW = 1.2;
static const double ROAD_EDGE = 5.6;        // m from the centerline: the shoulder
static const double CAMERA_CLEARANCE = 2.5; // m beside traffic at which the camera starts to rise,
static const double CAMERA_FORESIGHT = 5;   // and this many times as far ahead of or behind it
static const double NEAREST_BESIDE = 5.0;   // m beside the car before the camera rises instead
static const double BEAM_AHEAD = 0.1;       // m ahead of the nose that the headlight beam starts
static const double CUT_TURN = 0.3; // radians a frame: a camera turning faster has not turned but cut
enum { MOST_SKY_EXPOSURES = 8 };

// How far a camera `height` meters above the road at (`s`, `lateral`) must
// rise to pass over the traffic it would otherwise be inside of or right
// next to. It grows gradually as a vehicle comes near.
static double lift_over_traffic(const TrafficCar *cars, double s, double lateral, double height) {
    double lift = 0;
    for (int i = 0; i < TRAFFIC; i++) {
        const Vehicle *kind = cars[i].mover.kind;
        double along = fmax(0, fabs(s - cars[i].mover.s) - kind->half_length);
        double across = fmax(0, fabs(lateral - cars[i].mover.lateral) - kind->half_width);
        // Traffic passes quickly, so it counts from further off along the road.
        double near = clamp(1 - hypot(along / CAMERA_FORESIGHT, across) / CAMERA_CLEARANCE, 0, 1);
        lift = fmax(lift, (kind->height + 0.8 - height) * near * near * (3 - 2 * near));
    }
    return lift;
}

void aim_camera(Frame *f, const Subject *s, View view) {
    const Ego *e = s->ego;
    f->focal = f->width / 2.0 / tan(FIELD_OF_VIEW / 2) * view.zoom;
    f->was_right = f->right, f->was_up = f->up, f->was_forward = f->forward;
    double az = s->follow_heading + view.azimuth;
    Vec focus = add(e->pose.pos, (Vec){0, view.height, 0});
    Vec back = {-sin(az) * cos(view.elevation), sin(view.elevation),
                -cos(az) * cos(view.elevation)};
    f->eye = add(focus, mul(back, view.distance));
    if (view.stay_on_road) {
        // Where the edge is in the way, slide back to it: the circle round the
        // car becomes an oval. Where that would bring the camera too close, it
        // rises by what is missing instead and looks over the car's side.
        Vec right = e->pose.right;
        double across = e->mover.lateral + dot(sub(f->eye, focus), right);
        f->eye = add(f->eye, mul(right, clamp(across, -ROAD_EDGE, ROAD_EDGE) - across));
        double flat = hypot(f->eye.x - focus.x, f->eye.z - focus.z);
        f->eye.y += fmax(0, fmin(view.distance * cos(view.elevation), NEAREST_BESIDE) - flat);
        double along = e->mover.s + dot(sub(f->eye, focus), e->pose.forward);
        f->eye.y += lift_over_traffic(s->cars, along, clamp(across, -ROAD_EDGE, ROAD_EDGE),
                                      f->eye.y - e->pose.pos.y);
        back = normalize(sub(f->eye, focus));
    }
    f->forward = mul(back, -1);
    f->right = normalize(cross((Vec){0, 1, 0}, f->forward));
    f->up = cross(f->forward, f->right);
    // The beam starts just ahead of the car, so that it does not light the
    // face of the car it comes from.
    f->beam_pos = place(e->pose, 0, 0.55, e->mover.kind->half_length + BEAM_AHEAD);
    f->beam_dir = e->pose.forward;
    // What is far away slides across the picture as the camera turns. Drawn
    // sharp it would jump a cell or more from frame to frame, and fine
    // patterns on the horizon would seem to flash; so the sky is exposed for
    // the whole frame, once for each sample it slides across.
    double turn = length(sub(f->forward, f->was_forward)); // radians, nearly
    f->sky_exposures = turn > CUT_TURN ? 1 : 1 + (int)fmin(turn * f->focal, MOST_SKY_EXPOSURES - 1);
}

// --- The film ----------------------------------------------------------------

// A shot is filmed in one of two ways. Either the camera moves about the car,
// as a hand on the mouse would move it: the shot is the views it passes
// through and when. Or it stands at a place on the road and turns after the
// car.

// A view the camera passes through, `at` seconds into the shot. It moves
// smoothly from one to the next.
typedef struct {
    double at;
    double azimuth, elevation, distance, height;
} Key;

// A place on the road for the camera to stand.
typedef struct {
    int stays;           // it stays where it was put at the cut; else it travels with the car
    double lead_seconds; // ahead of the car by what the car covers in this time,
    double lead_meters;  //   and by this (behind it, if negative)
    int in_car_lane;     // over the lane the car is in, so it is on the road in a bend;
    double verge;        //   else this far off the middle, on the side away from the median
    double height;       // m over the road
    double look_at;      // m over the road under the car: the point it looks at
    double zoom;         // times the usual lens; or, with `framing`, at most this:
    double framing;      //   m at which the usual lens does; further off it zooms in
} Stand;

typedef struct {
    double seconds;
    const Key *keys; // the views of a shot about the car,
    int key_count;
    int stay_on_road;   // as in a View
    int pass_wide_side; // circle the car the way round that passes the side with more road
    const Stand *stand; // or the place of a shot from a stand
} Shot;

#define KEYS(table) table, sizeof(table) / sizeof(table[0])

// Half round the car, from behind it to ahead of it, close by and at eye
// level so that the place and its landmark fill the picture: slowly at
// first, where it looks ahead past the car.
static const Key ORBIT[] = {
    {0, 0, 0.03, 10.5, 1.2}, {5, 0.53, 0.03, 10.5, 1.2}, {10, 1.57, 0.03, 10.5, 1.2},
    {15, TWO_PI / 2, 0.03, 10.5, 1.2}};
// From low on the road behind the car, looking up past it at the place's
// landmark on the horizon: the car small at the bottom of the picture.
static const Key LANDMARK[] = {{0, LANDMARK_SIDE, -0.12, 15, 4.5}, {6, LANDMARK_SIDE, -0.12, 15, 4.5}};
// From low on the road ahead, backing away as the car comes on: its face,
// the light bar and the headlights, swaying to one side and back.
static const Key FRONT[] = {
    {0, TWO_PI / 2, 0.02, 7.5, 0.8}, {3, TWO_PI / 2 + 0.3, 0.02, 7.5, 0.8}, {6, TWO_PI / 2, 0.02, 7.5, 0.8}};
// From high above, drifting round: the road, its bends and the traffic.
static const Key AERIAL[] = {{0, 0.5, 0.75, 42, 0}, {6, 0.68, 0.75, 42, 0}};

// By the roadside, through a long lens: the car comes up the road, passes
// close by 4.5 s into the shot and is followed as it drives away.
static const Stand ROADSIDE = {.stays = 1, .lead_seconds = 4.5, .verge = 6.0, .height = 0.9,
                               .look_at = 0.8, .zoom = 6, .framing = 13};
// From far back on the road and a little above, through a long lens that draws
// everything together: the car among the traffic, the skyline close behind.
static const Stand TELEPHOTO = {.lead_meters = -90, .in_car_lane = 1, .height = 5.5, .look_at = 2.5,
                                .zoom = 6};

// The kinds of shot. The first shows the place: the tour begins with it,
// and cuts to it when the place changes. Then come the others, each once in
// a random order, and it begins again.
static const Shot FILM[] = {
    {6, KEYS(LANDMARK), 1, 0, NULL}, {15, KEYS(ORBIT), 1, 1, NULL}, {7, NULL, 0, 0, 0, &ROADSIDE},
    {6, NULL, 0, 0, 0, &TELEPHOTO},  {6, KEYS(FRONT), 1, 0, NULL},  {6, KEYS(AERIAL), 0, 0, NULL},
};
enum { SHOTS = sizeof(FILM) / sizeof(FILM[0]), ESTABLISHING = 0 };

int tour_shots(void) { return SHOTS; }

// Where along the road the camera of a shot from `stand` is put at its cut.
static double stand_place(const Stand *stand, const Subject *s) {
    return s->ego->mover.s + s->ego->mover.speed * stand->lead_seconds + stand->lead_meters;
}

// Put the tour at the beginning of shot `index`.
static void cut_to(Tour *t, int index, const Subject *s) {
    const Shot *shot = &FILM[index];
    // In the middle lane there is as much room either way: it goes round as before.
    double offset = lane_offset(s->ego->mover.lane);
    int mirror = t->mirror;
    if (shot->pass_wide_side && offset != 0) mirror = offset > 0 ? 1 : -1;
    t->shot = index;
    t->time = 0;
    t->mirror = shot->pass_wide_side ? mirror : 1;
    t->stand = shot->stand ? stand_place(shot->stand, s) : 0;
}

void establish(Tour *t, const Subject *s) {
    end_round(&t->others);
    cut_to(t, ESTABLISHING, s);
}

Tour start_tour(const Subject *s) {
    Tour tour = {.mirror = 1, .others = {.count = SHOTS - 1, .salt = SALT_SHOTS}};
    establish(&tour, s);
    return tour;
}

void roll_film(Tour *t, const Subject *s, double dt, int cut) {
    t->time += dt;
    if (t->time < FILM[t->shot].seconds && !cut) return;
    if (t->shot != ESTABLISHING && round_over(&t->others)) establish(t, s);
    else cut_to(t, 1 + deal(s->world, &t->others, t->shot - 1), s);
}

// The view `time` seconds into a shot that passes through `keys`.
static View view_between(const Key *keys, int count, double time) {
    int k = 0, last = count - 1;
    while (k + 2 <= last && time > keys[k + 1].at) k++;
    const Key *p[4] = {&keys[k > 0 ? k - 1 : 0], &keys[k], &keys[k + 1], &keys[k + 2 <= last ? k + 2 : last]};
    double at[4] = {p[0]->at, p[1]->at, p[2]->at, p[3]->at}, t = clamp(time, at[1], at[2]);
#define SMOOTH(field) smooth(at, (double[4]){p[0]->field, p[1]->field, p[2]->field, p[3]->field}, t)
    return (View){SMOOTH(azimuth), SMOOTH(elevation), SMOOTH(distance), SMOOTH(height), 0, 1};
#undef SMOOTH
}

// The view of the car from the point `eye`, looking at the point `height`
// meters above the road under the car, through the usual lens.
static View view_from(const Subject *s, Vec eye, double height) {
    Vec back = sub(eye, add(s->ego->pose.pos, (Vec){0, height, 0}));
    double distance = length(back);
    return (View){atan2(-back.x, -back.z) - s->follow_heading, asin(back.y / distance), distance,
                  height, 0, 1};
}

static View view_from_stand(const Stand *stand, const Tour *t, const Subject *s) {
    // The road begins at 0: at the start of a journey the camera stands there.
    double along = fmax(0, stand->stays ? t->stand : stand_place(stand, s));
    double lateral = stand->in_car_lane ? s->ego->mover.lateral
                                        : -median_side(s->world) * stand->verge;
    Pose place = road_pose(s->world, along, lateral);
    View view = view_from(s, add(place.pos, (Vec){0, stand->height, 0}), stand->look_at);
    view.zoom = stand->framing > 0 ? clamp(view.distance / stand->framing, 1, stand->zoom) : stand->zoom;
    return view;
}

static const double LOWEST = 0.02, NEAREST = 4; // radians and m: as far as the user can bring it

View tour_view(const Tour *t, const Subject *s, View user) {
    const Shot *shot = &FILM[t->shot];
    if (shot->stand) return view_from_stand(shot->stand, t, s);
    View view = view_between(shot->keys, shot->key_count, t->time);
    // What the user changed from the default view still counts.
    view.azimuth = t->mirror * view.azimuth + user.azimuth - DEFAULT_VIEW.azimuth;
    view.elevation = fmax(fmin(view.elevation, LOWEST),
                          view.elevation + user.elevation - DEFAULT_VIEW.elevation);
    view.distance = fmax(NEAREST, view.distance + user.distance - DEFAULT_VIEW.distance);
    view.zoom *= user.zoom / DEFAULT_VIEW.zoom;
    view.stay_on_road = shot->stay_on_road;
    return view;
}
