// The help: what --help prints. It is written from the lists of what can
// be set and of the keys, so that it says what the program does.

#include "settings_list.h"

#include <stdio.h>
#include <string.h>

#include "files.h"

enum { HELP_COLUMNS = 78 };

// Write `text`, broken between words into lines of HELP_COLUMNS: the first
// goes on from `column`, the others begin `indent` spaces in.
static void wrap(FILE *out, int column, int indent, const char *text) {
    while (*text) {
        int word = (int)strcspn(text, " ");
        if (column + 1 + word > HELP_COLUMNS) column = fprintf(out, "\n%*s", indent - 1, "") - 1;
        column += fprintf(out, " %.*s", word, text);
        text += word + strspn(text + word, " ");
    }
    fprintf(out, "\n");
}

// One entry of the help: what it is about in a column of its own, and
// `text` beside it.
static void help_entry(FILE *out, const char *label, const char *text) {
    enum { LEFT = 17 };
    int column = fprintf(out, "  %-*s", LEFT - 3, label);
    if (column >= LEFT) column += fprintf(out, " "); // a long one still stands apart from its text
    wrap(out, column, LEFT, text);
}

// The help's entry of a setting: what it is for, the names its value may
// be, and what holds without it.
static void help_setting(FILE *out, const Setting *s) {
    char label[40], text[1200];
    snprintf(label, sizeof label, "--%s%s%s", s->name, s->value ? " " : "", s->value ? s->value : "");
    int used = snprintf(text, sizeof text, "%s", s->about);
    const char *otherwise = s->otherwise ? s->otherwise : s->value && s->standard ? s->standard() : NULL;
    if (otherwise) used += snprintf(text + used, sizeof text - (size_t)used, " (default: %s)", otherwise);
    for (int i = 0; s->choice && s->choice(i); i++)
        used += snprintf(text + used, sizeof text - (size_t)used, "%s %s", i ? "" : ":", s->choice(i));
    help_entry(out, label, text);
}

void print_help(FILE *out, const char *program) {
    char path[PATH_ROOM];
    if (!usual_path(path)) strcpy(path, "~/.config/juniper/juniper.conf");
    fprintf(out,
            "Usage: %s [options]\n"
            "\n"
            "A Model Y \"Juniper\" drives itself down an endless, randomly generated\n"
            "road at night, drawn in the terminal as colored text. Needs a terminal\n"
            "with 24-bit color.\n"
            "\n"
            "Options:\n",
            program);
    for (int i = 0; i < SETTING_COUNT; i++) help_setting(out, &SETTINGS[i]);
    help_entry(out, "--config FILE", "read the settings from FILE, which must be there");
    help_entry(out, "-h, --help", "show this help");
    fprintf(out,
            "\n"
            "Settings file:\n"
            "  What the command line does not say is taken from the settings file,\n"
            "  and what that does not say is as built in. The file is\n"
            "    %s\n"
            "  and is written there, with every line switched off by a \"#\", when\n"
            "  it is missing. A line is \"name = value\":\n"
            "    scene = seoul          an option above, without its \"--\"\n"
            "    tour = yes             an option that takes no value: yes or no\n"
            "  It may hold\n",
            path);
    char names[1200];
    int used = 0;
    for (int i = 0; i < SETTING_COUNT; i++)
        if (SETTINGS[i].kept) used += snprintf(names + used, sizeof names - (size_t)used, "%s ", SETTINGS[i].name);
    names[used - 1] = ',';
    wrap(out, fprintf(out, "   "), 4, names);
    fprintf(out, "  and what has no option:\n");
    for (int i = 0; i < TABLE_COUNT; i++) {
        fprintf(out, "    %s.NAME = N\n", TABLES[i].name);
        snprintf(names, sizeof names, "%s.", TABLES[i].about);
        wrap(out, fprintf(out, "     "), 6, names);
        used = 0;
        for (int k = 0; k < TABLES[i].count(); k++)
            used += snprintf(names + used, sizeof names - (size_t)used, "%s ", TABLES[i].member(k));
        wrap(out, fprintf(out, "      NAME:"), 12, names);
    }
    fprintf(out, "\nKeys and mouse:\n");
    for (int i = 0; i < key_count(); i++) help_entry(out, key_name(i), key_about(i));
}
