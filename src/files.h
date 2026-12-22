// Files the program writes.
#ifndef JUNIPER_FILES_H
#define JUNIPER_FILES_H

#include <string.h>
#include <sys/stat.h>

// Make the folders that the file `path` is in, where they are missing.
static inline void make_folders(const char *path) {
    char folder[1024];
    if (strlen(path) >= sizeof folder) return;
    strcpy(folder, path);
    for (char *slash = strchr(folder + 1, '/'); slash; slash = strchr(slash + 1, '/')) {
        *slash = 0;
        mkdir(folder, 0755); // it may be there already
        *slash = '/';
    }
}

#endif
