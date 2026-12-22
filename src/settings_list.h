// What can be set, for the two that go through all of it: what reads the
// settings (settings.c) and the help (help.c).
#ifndef JUNIPER_SETTINGS_LIST_H
#define JUNIPER_SETTINGS_LIST_H

#include <stdio.h>

#include "controls.h"

// One setting: "--name" on the command line, "name" in the settings file.
// set() takes the value as text and returns whether it is one.
typedef struct {
    const char *name;
    const char *value; // what the help calls its value; NULL: a switch, on or off
    const char *needs; // what its value is, for when it is not
    int kept;          // whether the settings file may hold it: not what differs from run to run
    int (*set)(const char *value, Options *o, Controls *c);
    const char *(*standard)(void);   // the value built in, as text
    const char *(*choice)(int i);    // the names its value may be, then NULL; or no such names
    const char *about, *otherwise;   // for the help: what it is for, and what happens without it
} Setting;
extern const Setting SETTINGS[];
extern const int SETTING_COUNT;

// A number that each of a list of things has, too many to be options: only
// the settings file holds them, as "name.member = number".
typedef struct {
    const char *name, *about, *needs;
    int (*count)(void);
    const char *(*member)(int i);
    double (*get)(int i);
    int (*set)(int i, double value); // returns whether `value` is one
} Table;
extern const Table TABLES[];
extern const int TABLE_COUNT;

// Where the settings file is unless --config says: in the user's
// configuration folder, written to `path`, which has PATH_ROOM. Returns
// whether there is such a folder.
int usual_path(char *path);

// Print the help for the program called `program`.
void print_help(FILE *out, const char *program);

#endif
