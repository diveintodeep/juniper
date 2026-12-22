// Long drives with nothing drawn, checking that traffic stays safe and
// keeps moving: the checks behind the traffic model in driving.c.
//
// Build and run with `make test`.

#include <stdio.h>
#include <string.h>

#include "../src/driving.h"
#include "../src/scenery.h"
#include "../src/vehicles.h"
#include "../src/weather.h"

static const double MINUTES = 60, STEP = 1.0 / 30;
// Two vehicles are in one path when their bodies overlap across the road
// by more than this.
static const double GRAZE = 0.1;

// Limits, with room over what the model does today (in brackets).
// Gaps are from the nose of one vehicle to the tail of the next.
static const double CLOSEST_TO_SELF_DRIVING_CAR = 5; // m  [8.4]
static const double CLOSEST_TRAFFIC_PAIR = 3;        // m  [6.8]
static const double LONGEST_HELD_UP = 120;            // s  [61]
static const double LONGEST_ABREAST = 30;             // s  [21]
static const int FEWEST_TRAFFIC_LANE_CHANGES = 100;   //    [about 550 an hour]
// A vehicle has set off into another lane when it is this far from the
// middle of the lane it was in, and must have indicated for SIGNAL_SECONDS
// by then.                                                  [1.9 s]
static const double SET_OFF = 0.8; // m

typedef struct {
    double closest_to_ego, closest_pair, longest_held_up, longest_abreast;
    int traffic_lane_changes;
    double soonest_set_off; // s after a vehicle chose another lane
    int strangers; // times a traffic vehicle was no Juniper in a factory paint
} Drive;

static int one_path(Mover a, Mover b) {
    return fabs(a.lateral - b.lateral) < a.kind->half_width + b.kind->half_width - GRAZE;
}

// Whether a traffic vehicle is of the self-driving car's kind and in one of
// its factory paints.
static int juniper(const TrafficCar *car) {
    int painted = 0;
    for (int p = 0; p < PAINT_COUNT; p++)
        painted |= !memcmp(&car->color, &PAINTS[p].color, sizeof car->color);
    return car->mover.kind == &VEHICLE[0] && painted;
}

// Meters between two vehicles along the road, whichever is ahead.
static double apart(Mover a, Mover b) {
    return a.s < b.s ? gap_between(a, b) : gap_between(b, a);
}

static Drive drive_for_an_hour(const char *scene, unsigned seed) {
    World w = make_world(seed, SCENES[find_scene(scene)], &WEATHERS[0]); // as the program starts a journey
    Ego e = start_ego(&w);
    TrafficCar cars[TRAFFIC];
    start_traffic(&w, cars, &e);

    Drive d = {.closest_to_ego = 1e9, .closest_pair = 1e9, .soonest_set_off = 1e9};
    double held_up = 0, abreast = 0;
    // For traffic and, last, the self-driving car: the lane it had chosen,
    // and since when and from where it has been waiting to set off, if it is.
    int lane[TRAFFIC + 1], waiting[TRAFFIC + 1] = {0};
    double chose_at[TRAFFIC + 1], old_middle[TRAFFIC + 1];
    for (int k = 0; k <= TRAFFIC; k++) lane[k] = mover(cars, &e, k).lane;
    for (int tick = 0; tick < MINUTES * 60 / STEP; tick++) {
        TrafficCar before[TRAFFIC];
        memcpy(before, cars, sizeof before);
        drive(&w, &e, cars, STEP);
        move_traffic(&w, cars, &e, STEP, tick * STEP);

        held_up = e.mode == FOLLOWING ? held_up + STEP : 0;
        d.longest_held_up = fmax(d.longest_held_up, held_up);
        int three_abreast = 0;
        for (int i = 0; i < TRAFFIC; i++) {
            int same_car = fabs(cars[i].mover.s - before[i].mover.s) < 5; // not put back on the road
            if (same_car && cars[i].mover.lane != before[i].mover.lane) d.traffic_lane_changes++;
            if (!same_car) d.strangers += !juniper(&cars[i]); // a vehicle just put on the road
            Mover one = mover(cars, &e, i), self = mover(cars, &e, TRAFFIC);
            if (one_path(one, self)) d.closest_to_ego = fmin(d.closest_to_ego, apart(one, self));
            int level = 0;
            for (int j = 0; j < TRAFFIC; j++) {
                Mover other = mover(cars, &e, j);
                if (fabs(one.s - other.s) < 8) level++;
                if (j > i && one_path(one, other))
                    d.closest_pair = fmin(d.closest_pair, apart(one, other));
            }
            if (level >= LANES) three_abreast = 1;
        }
        abreast = three_abreast ? abreast + STEP : 0;
        d.longest_abreast = fmax(d.longest_abreast, abreast);

        for (int k = 0; k <= TRAFFIC; k++) {
            Mover m = mover(cars, &e, k);
            int same_car = k == TRAFFIC || fabs(cars[k].mover.s - before[k].mover.s) < 5;
            if (same_car && m.lane != lane[k]) {
                waiting[k] = 1;
                chose_at[k] = tick * STEP;
                old_middle[k] = lane_offset(lane[k]);
            }
            if (!same_car) waiting[k] = 0;
            lane[k] = m.lane;
            if (waiting[k] && fabs(m.lateral - old_middle[k]) > SET_OFF) {
                d.soonest_set_off = fmin(d.soonest_set_off, tick * STEP - chose_at[k]);
                waiting[k] = 0;
            }
        }
    }
    return d;
}

static int failures = 0;

static void expect(int ok, const char *scene, unsigned seed, const char *what, double got,
                   const char *rule, double limit) {
    if (ok) return;
    failures++;
    printf("FAIL %s seed %u: %s is %.1f, must be %s %.1f\n", scene, seed, what, got, rule, limit);
}

int main(void) {
    const char *scenes[] = {"losangeles", "tokyo"}; // driving on the right, and on the left
    for (size_t k = 0; k < sizeof scenes / sizeof scenes[0]; k++) {
        for (unsigned seed = 1; seed <= 4; seed++) {
            const char *scene = scenes[k];
            Drive d = drive_for_an_hour(scene, seed);
            printf("%-8s seed %u: gap to self-driving car at least %4.1f m, between traffic at "
                   "least %4.1f m, held up at most %3.0f s, abreast at most %2.0f s, "
                   "%d traffic lane changes, indicating at least %.1f s\n",
                   scene, seed, d.closest_to_ego, d.closest_pair, d.longest_held_up,
                   d.longest_abreast, d.traffic_lane_changes, d.soonest_set_off);
            expect(d.closest_to_ego >= CLOSEST_TO_SELF_DRIVING_CAR, scene, seed,
                   "closest car in the self-driving car's path (m)", d.closest_to_ego, "at least",
                   CLOSEST_TO_SELF_DRIVING_CAR);
            expect(d.closest_pair >= CLOSEST_TRAFFIC_PAIR, scene, seed,
                   "closest two traffic cars in one path (m)", d.closest_pair, "at least",
                   CLOSEST_TRAFFIC_PAIR);
            expect(d.longest_held_up <= LONGEST_HELD_UP, scene, seed,
                   "longest time held up behind traffic (s)", d.longest_held_up, "at most",
                   LONGEST_HELD_UP);
            expect(d.longest_abreast <= LONGEST_ABREAST, scene, seed,
                   "longest time three cars stayed abreast (s)", d.longest_abreast, "at most",
                   LONGEST_ABREAST);
            expect(d.traffic_lane_changes >= FEWEST_TRAFFIC_LANE_CHANGES, scene, seed,
                   "traffic lane changes", d.traffic_lane_changes, "at least",
                   FEWEST_TRAFFIC_LANE_CHANGES);
            expect(d.soonest_set_off >= SIGNAL_SECONDS, scene, seed,
                   "shortest time a vehicle indicated before setting off (s)",
                   d.soonest_set_off, "at least", SIGNAL_SECONDS);
        }
    }
    // On the Wormhole's road every vehicle is a Juniper in a factory paint;
    // on any other road most are not.
    Drive same = drive_for_an_hour("wormhole", 1), mixed = drive_for_an_hour("losangeles", 1);
    printf("vehicles put on the road that are no Juniper: wormhole %d, losangeles %d\n",
           same.strangers, mixed.strangers);
    expect(same.strangers == 0, "wormhole", 1, "vehicles that are no Juniper", same.strangers,
           "at most", 0);
    expect(mixed.strangers > 0, "losangeles", 1, "vehicles that are no Juniper", mixed.strangers,
           "at least", 1);
    expect(same.closest_pair >= CLOSEST_TRAFFIC_PAIR, "wormhole", 1,
           "closest two traffic cars in one path (m)", same.closest_pair, "at least",
           CLOSEST_TRAFFIC_PAIR);
    expect(same.longest_abreast <= LONGEST_ABREAST, "wormhole", 1,
           "longest time three cars stayed abreast (s)", same.longest_abreast, "at most",
           LONGEST_ABREAST);
    // Traffic from another road is made over when the road becomes the
    // Wormhole's.
    World w = make_world(1, SCENES[0], &WEATHERS[0]);
    Ego e = start_ego(&w);
    TrafficCar cars[TRAFFIC];
    start_traffic(&w, cars, &e);
    for (int tick = 0; tick < 5 * 60 / STEP; tick++) {
        drive(&w, &e, cars, STEP);
        move_traffic(&w, cars, &e, STEP, tick * STEP);
    }
    int before = 0, after = 0;
    for (int i = 0; i < TRAFFIC; i++) before += !juniper(&cars[i]);
    w.scene = SCENES[find_scene("wormhole")];
    match_traffic(&w, cars);
    for (int i = 0; i < TRAFFIC; i++) after += !juniper(&cars[i]);
    printf("vehicles that are no Juniper when the road becomes the Wormhole's: %d, then %d\n", before, after);
    expect(before > 0, "wormhole", 1, "vehicles that are no Juniper before", before, "at least", 1);
    expect(after == 0, "wormhole", 1, "vehicles that are no Juniper after", after, "at most", 0);
    printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures != 0;
}
