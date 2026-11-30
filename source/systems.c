#include "systems.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* Unique ids come from RetroArch's pkg/ctr/Makefile.cores (gambatte 0xBAC01, mgba 0xBAC0E, ...). */
SysInfo SYSTEMS[SYS_COUNT] = {
    [SYS_GB]   = { "Game Boy",          "GB",  "gambatte",        0xBAC01, { 150, 190, 90 },  { 70, 110, 40 },  false },
    [SYS_GBC]  = { "Game Boy Color",    "GBC", "gambatte",        0xBAC01, { 170, 110, 220 }, { 90, 50, 150 },  false },
    [SYS_GBA]  = { "Game Boy Advance",  "GBA", "mgba",            0xBAC0E, { 90, 120, 230 },  { 40, 60, 150 },  false },
    [SYS_NES]  = { "NES",               "NES", "fceumm",          0xBAC03, { 230, 90, 80 },   { 150, 40, 40 },  false },
    [SYS_SNES] = { "Super Nintendo",    "SNES","snes9x2010",      0xBAC0D, { 170, 170, 190 }, { 90, 90, 120 },  true  },
    [SYS_MD]   = { "Genesis / Mega Drive","MD","genesis_plus_gx", 0xBAC06, { 70, 70, 80 },    { 20, 20, 30 },   false },
    [SYS_SMS]  = { "Master System",     "SMS", "genesis_plus_gx", 0xBAC06, { 230, 120, 60 },  { 150, 70, 30 },  false },
    [SYS_GG]   = { "Game Gear",         "GG",  "genesis_plus_gx", 0xBAC06, { 70, 150, 160 },  { 30, 90, 100 },  false },
    [SYS_SCD]  = { "Sega CD",           "SCD", "genesis_plus_gx", 0xBAC06, { 60, 110, 200 },  { 20, 50, 130 },  true  },
    [SYS_32X]  = { "Sega 32X",          "32X", "picodrive",       0xBAC0C, { 210, 60, 110 },  { 130, 20, 60 },  true  },
    [SYS_PS1]  = { "PlayStation",       "PS1", "pcsx_rearmed",    0xBAC15, { 150, 150, 160 }, { 70, 70, 85 },   true  },
    [SYS_PCE]  = { "PC Engine",         "PCE", "mednafen_pce_fast",0xBAC14,{ 240, 170, 60 },  { 170, 100, 20 }, false },
};

static const struct { const char *ext; int sys; } EXTS[] = {
    { "gb", SYS_GB }, { "gbc", SYS_GBC }, { "gba", SYS_GBA }, { "nes", SYS_NES },
    { "sfc", SYS_SNES }, { "smc", SYS_SNES }, { "swc", SYS_SNES }, { "fig", SYS_SNES },
    { "md", SYS_MD }, { "gen", SYS_MD }, { "smd", SYS_MD },
    { "sms", SYS_SMS }, { "gg", SYS_GG }, { "32x", SYS_32X }, { "pce", SYS_PCE },
    { NULL, 0 }
};

static const char *DISC_EXTS[] = { "cue", "chd", "pbp", "iso", "m3u", NULL };

static const char *ext_of(const char *p)
{
    const char *dot = strrchr(p, '.');
    const char *slash = strrchr(p, '/');
    return (dot && (!slash || dot > slash)) ? dot + 1 : "";
}

static bool contains_ci(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    for (; *hay; hay++) if (strncasecmp(hay, needle, n) == 0) return true;
    return false;
}

int detect_system(const char *path)
{
    const char *e = ext_of(path);
    if (!*e) return -1;
    for (int i = 0; EXTS[i].ext; i++) if (strcasecmp(e, EXTS[i].ext) == 0) return EXTS[i].sys;
    for (int i = 0; DISC_EXTS[i]; i++) {
        if (strcasecmp(e, DISC_EXTS[i]) != 0) continue;
        /* Sega CD and PlayStation discs share extensions; the folder name tells them apart. PS1 is the default. */
        if (contains_ci(path, "segacd") || contains_ci(path, "sega cd") || contains_ci(path, "mega cd") ||
            contains_ci(path, "megacd") || contains_ci(path, "mega-cd") || contains_ci(path, "sega-cd"))
            return SYS_SCD;
        return SYS_PS1;
    }
    return -1;
}

void clean_title(const char *path, char *out, int outsz)
{
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s", base);
    char *dot = strrchr(tmp, '.');
    if (dot) *dot = 0;
    int o = 0, depth = 0;
    for (const char *p = tmp; *p && o < outsz - 1; p++) {
        if (*p == '(' || *p == '[') { depth++; continue; }
        if (*p == ')' || *p == ']') { if (depth) depth--; continue; }
        if (depth) continue;
        out[o++] = (*p == '_') ? ' ' : *p;
    }
    out[o] = 0;
    while (o > 0 && (out[o - 1] == ' ' || out[o - 1] == '-')) out[--o] = 0;
    char *s = out;
    while (*s == ' ') s++;
    if (s != out) memmove(out, s, strlen(s) + 1);
    if (!out[0]) snprintf(out, outsz, "%s", tmp);
}

void load_overrides(void)
{
    FILE *f = fopen("sdmc:/retrolauncher.ini", "r");
    if (!f) return;
    char line[96];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line;
        while (*key == ' ') key++;
        char *kend = key + strlen(key);
        while (kend > key && isspace((unsigned char)kend[-1])) *--kend = 0;
        unsigned long uid = strtoul(eq + 1, NULL, 0);
        if (!uid) continue;
        for (int i = 0; i < SYS_COUNT; i++)
            if (strcasecmp(key, SYSTEMS[i].abbr) == 0) SYSTEMS[i].uid = (uint32_t)uid;
    }
    fclose(f);
}
