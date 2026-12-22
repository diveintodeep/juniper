// Those who drive on the road: the self-driving car, which is a kinematic
// bicycle model steered by pure pursuit with adaptive cruise control and
// lane changes, and the traffic around it, which drives like people do.
#ifndef JUNIPER_DRIVING_H
#define JUNIPER_DRIVING_H

#include "vehicles.h"
#include "world.h"

enum { TRAFFIC = 6 }; // vehicles around the self-driving car
static const double SIGNAL_SECONDS = 1.5; // a driver indicates this long before moving over
static const double MIN_CRUISE = 15.0, MAX_CRUISE = 140 / 3.6, DEFAULT_CRUISE = 30; // m/s

// Anything driving on the road, as the others see it: traffic and the
// self-driving car alike.
typedef struct {
    const Vehicle *kind;
    double s, lateral; // along the road, and across it; `lateral` lags `lane` in a lane change
    int lane;          // lane it is in or moving into
    double speed;
    int braking;
    double signalled;  // s it has indicated for
    double wheel_roll;
} Mover;

typedef struct {
    Mover mover;
    double cruise; // speed it wants; behind slower traffic it has less
    Vec color;
} TrafficCar;

// What the self-driving car is doing, and how the status line calls it.
typedef enum { CRUISE, CURVE_SLOWDOWN, FOLLOWING, LANE_CHANGE_LEFT, LANE_CHANGE_RIGHT } Mode;
static const char *const MODE_NAME[] = {"CRUISE", "CURVE SLOWDOWN", "FOLLOWING", "LANE CHANGE LEFT",
                                        "LANE CHANGE RIGHT"};

// What the driving logic decided this frame; kept so it can be drawn.
typedef struct {
    double target_speed, curve_speed;
    int lead; // traffic car it is reacting to, or -1
} Plan;

typedef struct {
    Mover mover;   // `lane` is the lane the car is aiming for
    Pose pose;
    double steer;
    int segment;   // road segment the car is on
    double cruise;
    Vec paint;
    Plan plan;
    Mode mode;
} Ego;

// The self-driving car at the start of the road `w`, and the traffic around
// it, written to the TRAFFIC `cars`.
Ego start_ego(World *w);
void start_traffic(World *w, TrafficCar *cars, const Ego *e);

// Those on the road are numbered: traffic cars by their index, and TRAFFIC
// is the self-driving car.
Mover mover(const TrafficCar *cars, const Ego *e, int who);

// Move the self-driving car, and the traffic, on by `dt` seconds; `time` is
// how long the journey has lasted.
void drive(World *w, Ego *e, const TrafficCar *cars, double dt);
void move_traffic(World *w, TrafficCar *cars, const Ego *e, double dt, double time);

// Make the traffic already on the road what the world's scene has on its
// roads: for when the scene has changed.
void match_traffic(const World *w, TrafficCar *cars);

// The lights of a vehicle at `time`.
Lamps lamps(Mover m, double time);

// Meters of road between the nose of one and the tail of the one ahead.
double gap_between(Mover behind, Mover ahead);

// How far down its lane the point lies that the car steers at.
double pursuit_lookahead(const Ego *e);

// Where the car will be over the next seconds if it keeps its speed and
// lane decision.
enum { PATH_STEPS = 30 };
void predict_path(World *w, const Ego *e, Pose path[PATH_STEPS]);

// A kind of vehicle, and a color for it, picked by `chance` (0 to 1): the
// kind as often as its share of traffic says.
const Vehicle *vehicle_kind(double chance);
Vec traffic_color(double chance);

#endif
