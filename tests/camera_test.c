// The camera tour with nothing drawn: in every shot, from the first moment
// of a journey on, the camera is somewhere sensible and the car is in the
// picture.
//
// Build and run with `make test`.

#include <stdio.h>
#include <string.h>

#include "../src/camera.h"
#include "../src/scenery.h"
#include "../src/weather.h"

static const double STEP = 1.0 / 30;
static const double LOWEST_CAMERA = 0.3; // m over the road where it stands
static const double FARTHEST = 150;      // m from the car
enum { WIDTH = 500, HEIGHT = 280 };      // samples: a screen of 250 by 140 characters

static int failures = 0;
static void expect(int ok, const char *scene, int shot, double time, const char *what, double got) {
    if (ok) return;
    if (failures++ < 20) printf("FAIL %s shot %d at %.1f s: %s (%.2f)\n", scene, shot, time, what, got);
}

// Height of the road at the place along it that is nearest to `p`; the road
// has hills, so this is not the height under the car.
static double road_under(World *w, const Ego *e, Vec p) {
    double nearest = 1e9, height = 0;
    for (double s = fmax(0, e->mover.s - FARTHEST); s < e->mover.s + FARTHEST; s += SEGMENT) {
        Vec on_road = road_pose(w, s, 0).pos;
        double away = hypot(on_road.x - p.x, on_road.z - p.z);
        if (away < nearest) nearest = away, height = on_road.y;
    }
    return height;
}

// Film every shot of the tour twice over on a drive through `scene`.
static void film(const char *scene, unsigned seed) {
    World w = make_world(seed, SCENES[find_scene(scene)], &WEATHERS[0]);
    Ego e = start_ego(&w);
    TrafficCar cars[TRAFFIC];
    start_traffic(&w, cars, &e);
    double follow_heading = e.pose.heading;
    Frame f = {.width = WIDTH, .height = HEIGHT};
    Tour tour = start_tour(&(Subject){&w, &e, cars, follow_heading});
    int cuts = 0, shots_seen = 0;
    for (int tick = 0; cuts < 2 * tour_shots(); tick++) {
        // A cut every third of a second at first: every shot right at the start of the road.
        int hurry = cuts < tour_shots() && tick % 10 == 9;
        drive(&w, &e, cars, STEP);
        move_traffic(&w, cars, &e, STEP, tick * STEP);
        follow_heading += (e.pose.heading - follow_heading) * fmin(1, 3 * STEP);
        Subject subject = {&w, &e, cars, follow_heading};
        int before = tour.shot;
        roll_film(&tour, &subject, STEP, hurry);
        if (tour.shot != before) cuts++, shots_seen |= 1 << tour.shot;

        View view = tour_view(&tour, &subject, DEFAULT_VIEW);
        aim_camera(&f, &subject, view);
        double sum = view.azimuth + view.elevation + view.distance + view.zoom + f.eye.x + f.eye.y + f.eye.z;
        expect(sum == sum && fabs(sum) < 1e9, scene, tour.shot, tour.time, "the view is a number", sum);
        expect(view.zoom >= 1, scene, tour.shot, tour.time, "the lens is at least the usual one", view.zoom);
        double over_road = f.eye.y - road_under(&w, &e, f.eye);
        expect(over_road >= LOWEST_CAMERA, scene, tour.shot, tour.time, "the camera is over the road", over_road);
        Vec to_car = sub(add(e.pose.pos, (Vec){0, view.height, 0}), f.eye);
        double ahead = dot(to_car, f.forward);
        expect(ahead > 1 && ahead < FARTHEST, scene, tour.shot, tour.time, "the car is before the camera", ahead);
        double right, up; // where the car is in the picture, as sample_tangents() gives it
        right = dot(to_car, f.right) / ahead, up = dot(to_car, f.up) / ahead;
        expect(fabs(right * f.focal) < WIDTH / 2.0 && fabs(up * f.focal / 2) < HEIGHT / 2.0, scene,
               tour.shot, tour.time, "the car is in the picture", right);
    }
    expect(shots_seen == (1 << tour_shots()) - 1, scene, -1, 0, "every shot was shown", shots_seen);
}

int main(void) {
    const char *scenes[] = {"losangeles", "tokyo", "seoul", "wormhole"}; // the roadside on either side, a bridge,
                                                                    // and a one-way road
    for (size_t k = 0; k < sizeof scenes / sizeof scenes[0]; k++)
        for (unsigned seed = 1; seed <= 3; seed++) film(scenes[k], seed);
    printf(failures ? "camera: %d checks failed\n" : "camera: all checks passed\n", failures);
    return failures != 0;
}
