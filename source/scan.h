#ifndef SCAN_H
#define SCAN_H
#include "systems.h"

/* progress callback: games found so far, entries visited, current folder. Return nonzero to stop. */
typedef int (*ScanProgress)(int found, int visited, const char *dir, void *user);

/* Scans the SD card for games of every supported system (skipping system, homebrew and RetroArch folders).
 * Games are sorted by title. Returns the number found. */
int scan_games(Game *games, int max, ScanProgress cb, void *user);

#endif
