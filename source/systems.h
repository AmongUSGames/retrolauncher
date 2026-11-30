#ifndef SYSTEMS_H
#define SYSTEMS_H
#include <stdbool.h>
#include <stdint.h>

#define MAX_GAMES 800

/* Every system the launcher knows. Each one is played by a RetroArch core that is installed as its own CIA. */
typedef enum { SYS_GB, SYS_GBC, SYS_GBA, SYS_NES, SYS_SNES, SYS_MD, SYS_SMS, SYS_GG, SYS_SCD, SYS_32X, SYS_PS1, SYS_PCE, SYS_COUNT } SysId;

typedef struct {
    const char *name;      /* "Game Boy Advance" */
    const char *abbr;      /* "GBA" */
    const char *core;      /* RetroArch core name, shown in setup messages */
    uint32_t uid;          /* the core CIA's unique id (title id = 0x00040000_00000000 | uid << 8) */
    uint8_t top[3], bot[3];/* badge colors */
    bool heavy;            /* needs a New 3DS to run at a playable speed */
} SysInfo;

typedef struct {
    char path[256];
    char title[96];
    uint8_t sys;
    uint64_t size;
} Game;

extern SysInfo SYSTEMS[SYS_COUNT];

/* Works out which system a file belongs to from its extension (and folder name for disc images).
 * Returns -1 when the file is not a game this launcher handles. */
int detect_system(const char *path);

/* "Super Mario Land (USA, Europe) [!].gb" -> "Super Mario Land" */
void clean_title(const char *path, char *out, int outsz);

static inline uint64_t core_title_id(int sys) { return 0x0004000000000000ULL | ((uint64_t)SYSTEMS[sys].uid << 8); }

/* Optional overrides from sdmc:/retrolauncher.ini, lines like "GBA=0xBAC02" (the core's unique id in hex). */
void load_overrides(void);

#endif
