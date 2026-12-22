// How the self-driving car and the traffic around it drive.

#include "driving.h"

static const double BRAKE_LIGHT_AT = -1.0; // m/s^2: slowing harder than this lights them
static const double BLINK_SECONDS = 0.7;   // one flash of an indicator and the pause after it
static const double CHANGING_LANES = 0.5;  // m off the middle of its lane
static const double WHEELBASE = 2.89;
static const double MAX_ROLL_STEP = 0.5; // radians per frame; spokes repeat every 2.09
static const double MAX_LATERAL_ACCEL = 4.0;
static const double MAX_ACCEL = 2.5, MAX_BRAKE = 6.0;
static const double STEER_RATE = 0.6; // radians per second

// Turn a wheel for `distance` meters of travel. At highway speed a wheel
// turns almost half a revolution per frame, which the eye reads as flicker,
// so the visible turn per frame levels off at MAX_ROLL_STEP.
static void roll_wheel(double *roll, double distance) {
    double true_step = distance / WHEEL_RADIUS;
    *roll = fmod(*roll + MAX_ROLL_STEP * (1 - exp(-true_step / MAX_ROLL_STEP)), TWO_PI);
}

// A driver reacts to slower traffic this far ahead: a distance and, on top of
// it, what the vehicle covers in a time.
static const double REACT_METERS = 15.2, REACT_SECONDS = 2.0;
// Behind a slower vehicle a driver wants this gap, and closes in on it or
// falls back to it at FOLLOW_GAIN m/s for every meter the gap is off.
static const double GAP_METERS = 3.2, GAP_SECONDS = 1.0, FOLLOW_GAIN = 0.5;
// Moving into a lane needs this gap to whoever is in it, and more for every
// m/s that the one ahead is slower or the one behind faster.
static const double ROOM_METERS = 7.2, ROOM_AHEAD_SECONDS = 2.0, ROOM_BEHIND_SECONDS = 3.0;
static const double WORTHWHILE_GAIN = 1.5; // m/s faster, for a change of lane to be worth it
static const double CURVE_FORESIGHT = 60, CURVE_STEP = 6; // m of road ahead searched for bends
static const double PURSUIT_METERS = 8, PURSUIT_SECONDS = 0.6; // the point the car steers at
static const double SETTLED = 0.3; // m off the middle of its lane: a driver there is done changing

// How far ahead a driver at `speed` reacts to slower traffic.
static double following_range(double speed) { return REACT_METERS + REACT_SECONDS * speed; }

// Speed that keeps a time gap behind a slower car `gap` meters ahead.
static double following_speed(double own_speed, double lead_speed, double gap) {
    double wanted_gap = GAP_METERS + GAP_SECONDS * own_speed;
    return lead_speed + FOLLOW_GAIN * (gap - wanted_gap);
}

static void locate_on_road(World *w, Ego *e) {
    for (;;) {
        Pose next = segment(w, e->segment + 1);
        if (dot(sub(e->pose.pos, next.pos), next.forward) < 0) break;
        e->segment++;
    }
    Pose here = segment(w, e->segment);
    Vec offset = sub(e->pose.pos, here.pos);
    e->mover.s = e->segment * SEGMENT + dot(offset, here.forward);
    e->mover.lateral = dot(offset, here.right);
}

// Those on the road are numbered: traffic cars by their index, and TRAFFIC
// is the self-driving car.
Mover mover(const TrafficCar *cars, const Ego *e, int who) {
    return who == TRAFFIC ? e->mover : cars[who].mover;
}

// A vehicle changing lanes is in both until its whole body has left the old one.
static int in_lane(Mover m, int lane) {
    return m.lane == lane || fabs(m.lateral - lane_offset(lane)) < LANE_WIDTH / 2 + m.kind->half_width;
}

// Whether a vehicle `to_go` meters from the middle of the lane it wants is
// changing lanes, not just keeping to its own.
static int changing_lanes(double to_go) { return fabs(to_go) > CHANGING_LANES; }

// How long a vehicle `to_go` meters from the middle of the lane it wants has
// indicated for, `dt` seconds after it had for `signalled`.
static double signalling(double signalled, double to_go, double dt) {
    return changing_lanes(to_go) ? signalled + dt : 0;
}

// Whether it may move over now: it has indicated long enough, or is only
// keeping to the middle of its lane.
static int may_move_over(double signalled, double to_go) {
    return signalled >= SIGNAL_SECONDS || !changing_lanes(to_go);
}

// The lights of a vehicle at `time`: it indicates
// towards the lane it is moving into, from before it sets off until it is
// nearly there.
Lamps lamps(Mover m, double time) {
    double to_go = lane_offset(m.lane) - m.lateral;
    int flash = changing_lanes(to_go) && fmod(time, BLINK_SECONDS) < BLINK_SECONDS / 2;
    return (Lamps){m.braking, flash ? (to_go > 0 ? 1 : -1) : 0};
}

// Meters of road between the nose of one and the tail of the one ahead.
double gap_between(Mover behind, Mover ahead) {
    return ahead.s - ahead.kind->half_length - behind.s - behind.kind->half_length;
}

// Number of whoever is nearest ahead of `who` in `lane` with a gap under
// `range`, or -1.
static int lead_in(const TrafficCar *cars, const Ego *e, int who, int lane, double range) {
    Mover me = mover(cars, e, who);
    int best = -1;
    for (int k = 0; k <= TRAFFIC; k++) {
        Mover other = mover(cars, e, k);
        if (k == who || other.s <= me.s || !in_lane(other, lane)) continue;
        double gap = gap_between(me, other);
        if (gap < range) {
            range = gap;
            best = k;
        }
    }
    return best;
}

// Whether `who` would fit into `lane` without cutting anyone off: room
// ahead to slow down, and behind enough room for whoever is closing in to
// react.
static int has_room(const TrafficCar *cars, const Ego *e, int who, int lane) {
    if (lane < 0 || lane >= LANES) return 0;
    Mover me = mover(cars, e, who);
    for (int k = 0; k <= TRAFFIC; k++) {
        Mover other = mover(cars, e, k);
        if (k == who || !in_lane(other, lane)) continue;
        double closing = other.speed - me.speed;
        if (gap_between(me, other) < ROOM_METERS + ROOM_AHEAD_SECONDS * fmax(0, -closing) &&
            gap_between(other, me) < ROOM_METERS + ROOM_BEHIND_SECONDS * fmax(0, closing))
            return 0;
    }
    return 1;
}

// Whether moving `who` into `lane` gets it ahead: it fits in, and what it
// would follow there is faster than `lead_speed`.
static int worth_moving(const TrafficCar *cars, const Ego *e, int who, int lane,
                        double lead_speed) {
    if (!has_room(cars, e, who, lane)) return 0;
    int lead = lead_in(cars, e, who, lane, following_range(mover(cars, e, who).speed));
    return lead < 0 || mover(cars, e, lead).speed > lead_speed + WORTHWHILE_GAIN;
}

// The lane `who` gets ahead in when it is behind something going at `pace`:
// the one on the `first` side if moving there is worth it, else the one on
// the other side, else the lane it has.
static int better_lane(const TrafficCar *cars, const Ego *e, int who, int first, double pace) {
    int lane = mover(cars, e, who).lane;
    if (worth_moving(cars, e, who, lane + first, pace)) return lane + first;
    if (worth_moving(cars, e, who, lane - first, pace)) return lane - first;
    return lane;
}

// Make for `lane`: from now on the driver indicates, and after a while moves over.
static void head_for(Mover *m, int lane) {
    if (lane == m->lane) return;
    m->lane = lane;
    m->signalled = 0;
}

// Decide the lane and the target speed.
static void plan(World *w, Ego *e, const TrafficCar *cars) {
    double target = e->cruise;
    e->mode = CRUISE;

    double sharpest = 0;
    for (double ahead = 0; ahead < CURVE_FORESIGHT; ahead += CURVE_STEP)
        sharpest = fmax(sharpest, fabs(curvature(w, e->mover.s + ahead)));
    double curve_speed = sqrt(MAX_LATERAL_ACCEL / fmax(sharpest, 1e-6));
    if (curve_speed < target) {
        target = curve_speed;
        e->mode = CURVE_SLOWDOWN;
    }

    // While changing lanes the car is in two lanes; yield to both.
    int changing = changing_lanes(lane_offset(e->mover.lane) - e->mover.lateral);
    double range = following_range(e->mover.speed);
    int lead = lead_in(cars, e, TRAFFIC, e->mover.lane, range);
    int beside = lead_in(cars, e, TRAFFIC, lane_at(e->mover.lateral), range);
    if (beside >= 0 && (lead < 0 || cars[beside].mover.s < cars[lead].mover.s)) lead = beside;
    if (lead >= 0 && cars[lead].mover.speed < target) {
        // It overtakes by the median, where the fast lanes are, unless it is still changing lanes.
        int lane = changing ? e->mover.lane
                            : better_lane(cars, e, TRAFFIC, median_side(w), cars[lead].mover.speed);
        if (lane != e->mover.lane) {
            head_for(&e->mover, lane);
        } else {
            double gap = gap_between(mover(cars, e, TRAFFIC), mover(cars, e, lead));
            double follow = following_speed(e->mover.speed, cars[lead].mover.speed, gap);
            if (follow < target) {
                target = fmax(follow, 0);
                e->mode = FOLLOWING;
            }
        }
    }
    double error = lane_offset(e->mover.lane) - e->mover.lateral;
    if (changing_lanes(error)) e->mode = error < 0 ? LANE_CHANGE_LEFT : LANE_CHANGE_RIGHT;
    e->plan.target_speed = target;
    e->plan.curve_speed = curve_speed;
    e->plan.lead = lead;
}

double pursuit_lookahead(const Ego *e) { return PURSUIT_METERS + PURSUIT_SECONDS * e->mover.speed; }

// Pure pursuit: steer along the circle through a point further down the
// lane, then move the car as a kinematic bicycle. Needs locate_on_road first.
static void steer_and_move(World *w, Ego *e, double dt) {
    double lookahead = pursuit_lookahead(e), to_go = lane_offset(e->mover.lane) - e->mover.lateral;
    e->mover.signalled = signalling(e->mover.signalled, to_go, dt);
    // Until it has indicated long enough it keeps to the lane it is in.
    int lane = may_move_over(e->mover.signalled, to_go) ? e->mover.lane : lane_at(e->mover.lateral);
    Vec aim = road_pose(w, e->mover.s + lookahead, lane_offset(lane)).pos;
    Vec to_aim = sub(aim, e->pose.pos);
    double alpha = atan2(dot(to_aim, e->pose.right), dot(to_aim, e->pose.forward));
    double wanted = atan(2 * WHEELBASE * sin(alpha) / lookahead);

    e->steer += clamp(wanted - e->steer, -STEER_RATE * dt, STEER_RATE * dt);
    e->pose = turned(e->pose, e->mover.speed / WHEELBASE * tan(e->steer) * dt);
    e->pose.pos = add(e->pose.pos, mul(e->pose.forward, e->mover.speed * dt));
    // Height of the road where the car is now, not where it was before the step.
    e->pose.pos.y = road_pose(w, e->mover.s + e->mover.speed * dt, 0).pos.y;
}

void drive(World *w, Ego *e, const TrafficCar *cars, double dt) {
    locate_on_road(w, e);
    plan(w, e, cars);
    double accel = clamp(e->plan.target_speed - e->mover.speed, -MAX_BRAKE, MAX_ACCEL);
    e->mover.braking = accel < BRAKE_LIGHT_AT;
    e->mover.speed += accel * dt;
    steer_and_move(w, e, dt);
    roll_wheel(&e->mover.wheel_roll, e->mover.speed * dt);
}

// Where the car will be over the next seconds if it keeps its speed and
// lane decision: the same steering rule, run ahead of time on a copy.
static const double PATH_STEP_TIME = 0.1;

void predict_path(World *w, const Ego *e, Pose path[PATH_STEPS]) {
    Ego ghost = *e;
    for (int i = 0; i < PATH_STEPS; i++) {
        locate_on_road(w, &ghost);
        steer_and_move(w, &ghost, PATH_STEP_TIME);
        path[i] = ghost.pose;
    }
}

static const Vec TRAFFIC_COLORS[] = {
    {0.6, 0.08, 0.08}, {0.1, 0.2, 0.6}, {0.5, 0.5, 0.55}, {0.75, 0.6, 0.1}, {0.1, 0.4, 0.3}};

Vec traffic_color(double chance) {
    return TRAFFIC_COLORS[(int)(chance * (sizeof TRAFFIC_COLORS / sizeof TRAFFIC_COLORS[0]))];
}

_Static_assert(TRAFFIC <= SALT_WHIM - SALT_MOOD, "a salt for every traffic car");

// Traffic that has fallen this far behind the car or got this far ahead of it
// comes back as another vehicle, ahead of the car, out of sight.
static const double TRAFFIC_BEHIND = 50, TRAFFIC_AHEAD = 280;
static const double RESPAWN_AHEAD = 170, RESPAWN_SPREAD = 90;
static const double RESPAWN_STEP = 25; // m further on, when no lane has room

// What a new vehicle is like is drawn anew this many times a second.
static const double SPAWN_DRAWS_A_SECOND = 30;
static int spawn_draw(double time) { return (int)(time * SPAWN_DRAWS_A_SECOND); }

// Traffic drivers pick a new cruise speed every half minute or so, each
// at their own moment, and now and then feel like changing lanes.
static const double TRAFFIC_MOOD_SECONDS = 30, TRAFFIC_WHIM_SECONDS = 12;
static const double TRAFFIC_WHIM_CHANCE = 0.2;
static const double TRAFFIC_LANE_CHANGE_SPEED = 1.0; // m/s across the road
static const double TRAFFIC_EASE_OFF = 1.2;          // m/s^2

// Which stretch of `seconds` car `i` is in at `time`; cars are out of step.
static int time_slot(int i, double time, double seconds) {
    return (int)(time / seconds + i * 0.37);
}

static double traffic_cruise(const World *w, const Vehicle *kind, int i, double time) {
    double mood = hash(w, time_slot(i, time, TRAFFIC_MOOD_SECONDS), SALT_MOOD + i);
    return kind->slowest + (kind->fastest - kind->slowest) * mood;
}

// A kind of vehicle, picked by `chance` (0 to 1) as often as its share says.
const Vehicle *vehicle_kind(double chance) {
    double all = 0;
    for (int k = 0; k < VEHICLES; k++) all += VEHICLE[k].share;
    chance *= all;
    int k = 0;
    while (k < VEHICLES - 1 && chance >= VEHICLE[k].share) chance -= VEHICLE[k++].share;
    return &VEHICLE[k];
}

// Make `car` one of the self-driving car's kind, in the factory paint that
// `chance` (0 to 1) picks.
static void make_juniper(TrafficCar *car, double chance) {
    car->mover.kind = &VEHICLE[0];
    car->color = PAINTS[(int)(chance * PAINT_COUNT)].color;
}

void match_traffic(const World *w, TrafficCar *cars) {
    if (!w->scene->same_cars) return;
    for (int i = 0; i < TRAFFIC; i++) make_juniper(&cars[i], hash(w, i, SALT_SPAWN_COLOR));
}

// Put a new vehicle in place of traffic car `i` on the road at distance `s`
// or the first place beyond it where a lane has room.
static void spawn(World *w, TrafficCar *cars, const Ego *e, int i, double s, double time) {
    int key = i + spawn_draw(time) * TRAFFIC;
    Mover *c = &cars[i].mover;
    double kind = hash(w, key, SALT_SPAWN_KIND), color = hash(w, key, SALT_SPAWN_COLOR);
    cars[i] = (TrafficCar){.mover = {.kind = vehicle_kind(kind), .s = s,
                                     .lane = (int)(hash(w, key, SALT_SPAWN_LANE) * LANES)},
                           .color = traffic_color(color)};
    if (w->scene->same_cars) make_juniper(&cars[i], color);
    cars[i].cruise = c->speed = traffic_cruise(w, c->kind, i, time);
    for (int tries = 0; !has_room(cars, e, i, c->lane); tries++) {
        c->lane = (c->lane + 1) % LANES;
        if (tries % LANES == LANES - 1) c->s += RESPAWN_STEP;
    }
    c->lateral = lane_offset(c->lane);
}

// Traffic drives like people do: each car at a cruise speed of its own that
// changes now and then, keeping a gap by the same rule as the self-driving
// car, overtaking what holds it up and sometimes changing lanes on a whim.
void move_traffic(World *w, TrafficCar *cars, const Ego *e, double dt, double time) {
    for (int i = 0; i < TRAFFIC; i++) {
        Mover *c = &cars[i].mover;
        double cruise = cars[i].cruise = traffic_cruise(w, c->kind, i, time);
        double range = following_range(c->speed), target = cruise;

        // Nearest car ahead in the lanes it touches; the self-driving car counts.
        Mover me = mover(cars, e, i);
        double gap = range, lead_speed = 0;
        for (int lane = 0; lane < LANES; lane++) {
            int lead = in_lane(me, lane) ? lead_in(cars, e, i, lane, gap) : -1;
            if (lead < 0) continue;
            gap = gap_between(me, mover(cars, e, lead));
            lead_speed = mover(cars, e, lead).speed;
        }

        int settled = fabs(c->lateral - lane_offset(c->lane)) < SETTLED;
        int held_up = gap < range && lead_speed < cruise - WORTHWHILE_GAIN;
        int whim_slot = time_slot(i, time, TRAFFIC_WHIM_SECONDS);
        int whim = whim_slot != time_slot(i, time - dt, TRAFFIC_WHIM_SECONDS) &&
                   hash(w, whim_slot, SALT_WHIM + i) < TRAFFIC_WHIM_CHANCE;
        if (settled && (held_up || whim)) {
            // It overtakes by the median; a whim takes it to either side.
            int first = held_up ? median_side(w) : hash(w, whim_slot, SALT_WHIM_SIDE + i) < 0.5 ? 1 : -1;
            // Overtaking must gain speed; a whim must at least not lose any.
            double pace = held_up ? lead_speed : c->speed - WORTHWHILE_GAIN;
            head_for(c, better_lane(cars, e, i, first, pace));
        }
        double across = lane_offset(c->lane) - c->lateral, step = TRAFFIC_LANE_CHANGE_SPEED * dt;
        c->signalled = signalling(c->signalled, across, dt);
        if (may_move_over(c->signalled, across)) c->lateral += clamp(across, -step, step);

        // It brakes for traffic but only eases off to a lower cruise speed.
        double slowing = TRAFFIC_EASE_OFF;
        if (gap < range) {
            target = clamp(following_speed(c->speed, lead_speed, gap), 0, target);
            slowing = MAX_BRAKE;
        }
        c->braking = slowing == MAX_BRAKE && target - c->speed < BRAKE_LIGHT_AT;
        c->speed += clamp(target - c->speed, -slowing, MAX_ACCEL) * dt;
        c->s += c->speed * dt;
        roll_wheel(&c->wheel_roll, c->speed * dt);
        if (c->s < e->mover.s - TRAFFIC_BEHIND || c->s > e->mover.s + TRAFFIC_AHEAD)
            spawn(w, cars, e, i,
                  e->mover.s + RESPAWN_AHEAD + RESPAWN_SPREAD * hash(w, spawn_draw(time), i), time);
    }
}

Ego start_ego(World *w) {
    return (Ego){.mover = {.kind = &VEHICLE[0], .speed = 20, .lane = 1},
                 .pose = road_pose(w, 10, 0), .mode = CRUISE, .cruise = DEFAULT_CRUISE,
                 .plan = {.lead = -1}};
}

void start_traffic(World *w, TrafficCar *cars, const Ego *e) {
    for (int i = 0; i < TRAFFIC; i++) cars[i].mover = (Mover){.kind = &VEHICLE[0], .s = -1e9}; // nowhere yet
    for (int i = 0; i < TRAFFIC; i++) spawn(w, cars, e, i, 50 + 40 * i, 0);
}
