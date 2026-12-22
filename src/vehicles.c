// What drives on the road and how it is drawn: the self-driving car, the
// cars around it, trucks and motorcycles. See vehicles.h.

#include "vehicles.h"

#include "carparts.h"
#include "cars.h"

// Box truck: a cab in the truck's color ahead of a pale cargo box, on three
// axles, with amber marker lights along the top of the cab.
static void truck(Frame *f, Pose pose, Vec color, double wheel_roll, Lamps lamps) {
    static const Vec CARGO = {0.62, 0.62, 0.6}, CHASSIS = {0.1, 0.1, 0.11};
    static const Vec MARKER = {1.0, 0.6, 0.1};
    box(f, pose, (Vec){-1.05, 0.45, -4.5}, (Vec){1.05, 0.8, 4.4}, CHASSIS, 0);
    box(f, pose, (Vec){-1.25, 0.8, -4.5}, (Vec){1.25, 3.5, 1.9}, CARGO, 0);
    box(f, pose, (Vec){-1.25, 1.7, -4.52}, (Vec){1.25, 1.85, 1.92}, color, 0); // stripe
    box(f, pose, (Vec){-1.2, 0.6, 2.2}, (Vec){1.2, 2.8, 4.5}, color, 0);       // cab
    box(f, pose, (Vec){-1.08, 1.75, 4.48}, (Vec){1.08, 2.55, 4.52}, GLASS, 0); // windshield
    box(f, pose, (Vec){-1.05, 0.5, 4.48}, (Vec){1.05, 0.8, 4.54}, TRIM, 0);    // bumper
    for (int side = -1; side <= 1; side += 2) {
        double in = side < 0 ? -1 : 0, out = side < 0 ? 0 : 1; // order the box corners
        box(f, pose, (Vec){side * 1.2 + in * 0.03, 1.75, 3.3},
            (Vec){side * 1.2 + out * 0.03, 2.5, 4.35}, GLASS, 0); // door window
        head_lamp(f, pose, (Vec){side * 0.8 - 0.2, 0.9, 4.5}, (Vec){side * 0.8 + 0.2, 1.08, 4.55});
        tail_lamp(f, pose, (Vec){side * 0.95 - 0.2, 0.95, -4.55}, (Vec){side * 0.95 + 0.2, 1.15, -4.5},
                  lamps);
        if (lamps.indicator == side) {
            indicator(f, pose, (Vec){side * 0.95, 1.3, -4.53}, (Vec){0.2, 0.08, 0.03});
            indicator(f, pose, (Vec){side * 1.0, 1.2, 4.53}, (Vec){0.15, 0.07, 0.03});
        }
        box(f, pose, (Vec){side * 1.4 - 0.08, 1.9, 4.1}, (Vec){side * 1.4 + 0.08, 2.3, 4.25},
            TRIM, 0); // mirror
        wheel_at(f, pose, side, 1.1, 3.3, wheel_roll);
        wheel_at(f, pose, side, 1.1, -2.3, wheel_roll);
        wheel_at(f, pose, side, 1.1, -3.4, wheel_roll);
    }
    for (int k = -2; k <= 2; k++)
        box(f, pose, (Vec){k * 0.45 - 0.06, 2.8, 4.3}, (Vec){k * 0.45 + 0.06, 2.9, 4.42}, MARKER, 3);
}

// Motorcycle with its rider leaning over the tank.
static void motorcycle(Frame *f, Pose pose, Vec color, double wheel_roll, Lamps lamps) {
    static const Vec ENGINE = {0.22, 0.22, 0.24}, HELMET = {0.8, 0.8, 0.82};
    for (int side = -1; side <= 1; side += 2) { // one wheel in the middle, a rim on each face
        wheel_at(f, pose, side, 0, 0.75, wheel_roll);
        wheel_at(f, pose, side, 0, -0.75, wheel_roll);
    }
    box(f, pose, (Vec){-0.16, 0.35, -0.45}, (Vec){0.16, 0.78, 0.5}, ENGINE, 0);
    box(f, pose, (Vec){-0.2, 0.78, -0.05}, (Vec){0.2, 1.02, 0.7}, color, 0);   // tank and fairing
    box(f, pose, (Vec){-0.15, 0.78, -0.95}, (Vec){0.15, 0.92, -0.05}, TRIM, 0); // seat
    box(f, pose, (Vec){-0.33, 1.0, 0.45}, (Vec){0.33, 1.05, 0.52}, TRIM, 0);    // handlebar
    box(f, pose, (Vec){-0.23, 0.9, -0.5}, (Vec){0.23, 1.45, 0.05}, mul(color, 0.6), 0); // rider
    box(f, pose, (Vec){-0.14, 1.42, -0.1}, (Vec){0.14, 1.7, 0.2}, HELMET, 0);
    head_lamp(f, pose, (Vec){-0.1, 0.85, 0.7}, (Vec){0.1, 1.0, 0.76});
    tail_lamp(f, pose, (Vec){-0.09, 0.82, -1.0}, (Vec){0.09, 0.9, -0.95}, lamps);
    if (lamps.indicator) {
        indicator(f, pose, (Vec){lamps.indicator * 0.22, 0.88, -0.96}, (Vec){0.06, 0.04, 0.03});
        indicator(f, pose, (Vec){lamps.indicator * 0.26, 0.93, 0.7}, (Vec){0.06, 0.04, 0.03});
    }
}

// Most of traffic is cars: sedans and sport utility vehicles, and now and
// then one like the self-driving car, which is the first here. Trucks are
// long and slow, motorcycles small and quick; there are fewer trucks than
// cars and fewer motorcycles still.
Vehicle VEHICLE[VEHICLES] = {
    {"juniper", 2.5, 1.0, 1.62, 14, 27, 0.10, car},
    {"sedan", 2.4, 0.95, 1.45, 14, 28, 0.35, sedan},
    {"suv", 2.4, 1.0, 1.72, 14, 26, 0.30, suv},
    {"truck", 4.55, 1.25, 3.5, 13, 21, 0.20, truck},
    {"motorcycle", 1.1, 0.45, 1.7, 18, 29, 0.05, motorcycle},
};

// Factory paints, in the order the `c` key steps through them. Dark paints
// are left out: they vanish against a dark terminal.
const Paint PAINTS[] = {
    {"Pearl White", {0.85, 0.86, 0.9}},
    {"Quicksilver", {0.5, 0.52, 0.55}},
    {"Ultra Red", {0.75, 0.06, 0.07}},
    {"Glacier Blue", {0.5, 0.62, 0.72}},
};
const int PAINT_COUNT = sizeof(PAINTS) / sizeof(PAINTS[0]);
