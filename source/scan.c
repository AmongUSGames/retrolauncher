#include "scan.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <sys/stat.h>

#define MAX_DEPTH 8

typedef struct { Game *games; int max, count, visited, stop; ScanProgress cb; void *user; } Ctx;

/* Folders that never hold games, or that are huge and slow to walk. Matched on the top level only. */
static const char *SKIP_TOP[] = { "retroarch", "_nds", "3ds", "luma", "gm9", "cias", "Nintendo 3DS", "private", "DCIM",
                                  "boot9strap", "Nintendo DSiWare", "System Volume Information", "$RECYCLE.BIN", NULL };

static int cmp_game(const void *a, const void *b)
{
    const Game *x = a, *y = b;
    int c = strcasecmp(x->title, y->title);
    if (c) return c;
    c = (int)x->sys - (int)y->sys;
    return c ? c : strcmp(x->path, y->path);
}

static void walk(Ctx *c, const char *dir, int depth)
{
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while (!c->stop && c->count < c->max && (e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char path[256];
        int n = snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (n < 0 || (size_t)n >= sizeof path) continue;
        if ((++c->visited & 15) == 0 && c->cb && c->cb(c->count, c->visited, dir, c->user)) { c->stop = 1; break; }
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth >= MAX_DEPTH) continue;
            if (depth == 0) {
                bool skip = false;
                for (int i = 0; SKIP_TOP[i]; i++) if (strcasecmp(e->d_name, SKIP_TOP[i]) == 0) skip = true;
                if (skip) continue;
            }
            walk(c, path, depth + 1);
        } else {
            int sys = detect_system(path);
            if (sys < 0) continue;
            Game *g = &c->games[c->count++];
            snprintf(g->path, sizeof g->path, "%s", path);
            clean_title(path, g->title, sizeof g->title);
            g->sys = (uint8_t)sys;
            g->size = (uint64_t)st.st_size;
            if (c->cb && c->cb(c->count, c->visited, dir, c->user)) c->stop = 1;
        }
    }
    closedir(d);
}

int scan_games(Game *games, int max, ScanProgress cb, void *user)
{
    Ctx c = { games, max, 0, 0, 0, cb, user };
    walk(&c, "sdmc:", 0);
    qsort(games, (size_t)c.count, sizeof games[0], cmp_game);
    return c.count;
}
