// The cars: the self-driving car and the sedans and sport utility vehicles
// around it, each a body lofted through its cross-sections.
#ifndef JUNIPER_CARS_H
#define JUNIPER_CARS_H

#include "draw.h"
#include "vehicles.h"

// Each draws one: see Vehicle.draw.
void car(Frame *f, Pose pose, Vec paint, double wheel_roll, Lamps lamps); // the self-driving car's kind
void sedan(Frame *f, Pose pose, Vec paint, double wheel_roll, Lamps lamps);
void suv(Frame *f, Pose pose, Vec paint, double wheel_roll, Lamps lamps);

#endif
