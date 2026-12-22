// What the program is told before it starts, in the order that each
// overrides the one before: what is built in, the settings file, and the
// command line.
#ifndef JUNIPER_SETTINGS_H
#define JUNIPER_SETTINGS_H

#include "controls.h"

// Read the settings file and the command line into `o` and `c`, which hold
// what is built in. The settings file is the one --config names, or else
// juniper/juniper.conf in the user's configuration folder, which is written
// there with nothing switched on if it is missing. Returns -1 to go on,
// else the status to exit with.
int read_settings(int argc, char **argv, Options *o, Controls *c);

#endif
