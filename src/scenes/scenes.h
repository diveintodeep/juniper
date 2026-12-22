// The scenes to drive through: one file each, holding what stands beside
// its road, what stands on its horizon and what shows in its sky.
#ifndef JUNIPER_SCENES_H
#define JUNIPER_SCENES_H

#include "../world.h"

// Every scene, in the order the program lists them; the first is the
// default. A new scene is its file and its name here.
#define SCENE_LIST(X)                                                                         \
    X(LOS_ANGELES) X(QUEENSTOWN) X(VANCOUVER) X(PARIS) X(TOKYO) X(HONG_KONG) X(SEOUL)     \
    X(LAS_VEGAS) X(NAIROBI) X(CAIRO) X(SYDNEY) X(ROME) X(POSITANO) X(NEON_CITY) X(WORMHOLE)

// Not const: the settings may change a scene before the drive starts.
#define DECLARED(scene) extern Scene scene;
SCENE_LIST(DECLARED)
#undef DECLARED

#endif
