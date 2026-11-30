/* Retro Launcher: lists every retro game on the SD card (Game Boy, GBC, GBA, NES, SNES, Genesis, Master System,
 * Game Gear, Sega CD, 32X, PlayStation, PC Engine) and starts the one you pick in the matching RetroArch core.
 *
 * RetroArch on the 3DS runs each core as its own installed CIA and starts it with an application jump that carries
 * the game path as an argument block. This app does the same jump itself, so you never have to open RetroArch's menu. */
#include <3ds.h>
#include <citro2d.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "scan.h"
#include "systems.h"

/* ---- palette (pale LCD, graphite ink, one cyan accent) --------------------- */
#define RGB(r, g, b) C2D_Color32((r), (g), (b), 255)
#define RGBA(r, g, b, a) C2D_Color32((r), (g), (b), (a))
#define C_WHITE    RGB(255, 255, 255)
#define C_BLACK    RGB(14, 22, 30)
#define C_INK2     RGB(62, 76, 90)
#define C_GRAY     RGB(98, 114, 128)
#define C_LCD_TOP  RGB(208, 221, 226)
#define C_LCD_BOT  RGB(176, 195, 204)
#define C_LINE     RGB(176, 192, 201)
#define C_HDR_TOP  RGB(240, 245, 247)
#define C_HDR_BOT  RGB(172, 188, 198)
#define C_ACCENT   RGB(0, 170, 218)
#define C_ACCENT_D RGB(0, 104, 156)
#define C_SEL_TOP  RGB(38, 54, 72)
#define C_SEL_BOT  RGB(10, 18, 30)
#define C_BODY_TOP RGB(240, 242, 245)
#define C_BODY_BOT RGB(184, 190, 198)
#define C_RED      RGB(200, 40, 30)
#define C_AMBER    RGB(190, 110, 0)
#define C_GREEN    RGB(30, 150, 80)
#define Z_BG   0.30f
#define Z_MID  0.50f
#define Z_FG   0.70f
#define Z_TEXT 0.90f
#define Z_TOP  0.95f

#define TOP_W 400
#define TOP_H 240
#define HEADER_H 26
#define ROW_H 34
#define VISIBLE_ROWS 6

#define RA_ELF "sdmc:/retroarch/retroarch.3dsx"

static Game games[MAX_GAMES];
static int view[MAX_GAMES];            /* indexes into games[] that match the current filter */
static int nview = 0, total = 0, sel = 0, top = 0;
static int filter = -1;                /* -1 = all systems */
static bool core_ok[SYS_COUNT];
static bool is_new3ds = false;
static char status[160] = "";
static bool quit = false;
static C2D_TextBuf textbuf;

/* ---- text helpers ---------------------------------------------------------- */
static float text_width(const char *s, float scale)
{
    C2D_Text t; float w, h;
    C2D_TextParse(&t, textbuf, s);
    C2D_TextGetDimensions(&t, scale, scale, &w, &h);
    return w;
}

/* align: 0 left, 1 center, 2 right. Long text is shortened with "...". */
static void draw_text(const char *str, float x, float y, float maxw, float scale, u32 color, int align)
{
    char buf[200];
    snprintf(buf, sizeof buf, "%s", str);
    float w = text_width(buf, scale);
    for (int tries = 0; w > maxw && tries < 6; tries++) {
        size_t len = strlen(buf);
        size_t keep = (size_t)((float)len * maxw / w);
        keep = keep > 3 ? keep - 3 : 1;
        if (tries) keep = keep > 2 ? keep - 2 : 1;
        while (keep > 0 && (buf[keep] & 0xC0) == 0x80) keep--;
        buf[keep] = 0;
        strcat(buf, "...");
        w = text_width(buf, scale);
    }
    C2D_Text t;
    C2D_TextParse(&t, textbuf, buf);
    C2D_TextOptimize(&t);
    u32 flags = C2D_WithColor | (align == 1 ? C2D_AlignCenter : align == 2 ? C2D_AlignRight : 0);
    C2D_DrawText(&t, flags, x, y, Z_TEXT, scale, scale, color);
}

static void set_status(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    vsnprintf(status, sizeof status, fmt, ap);
    va_end(ap);
}

/* ---- system badge (stands in for an icon: ROMs of these systems carry none) -- */
static void draw_badge(int sys, float x, float y, float scale)
{
    const SysInfo *s = &SYSTEMS[sys];
    float size = 32.0f * scale;
    u32 a = RGB(s->top[0], s->top[1], s->top[2]);
    u32 b = RGB(s->bot[0], s->bot[1], s->bot[2]);
    C2D_DrawRectSolid(x - 1, y - 1, Z_MID, size + 2, size + 2, C_INK2);
    C2D_DrawRectangle(x, y, Z_MID + 0.02f, size, size, a, a, b, b);
    C2D_DrawRectSolid(x, y, Z_FG, size, 1.0f * scale, RGBA(255, 255, 255, 120));   /* top highlight */
    draw_text(s->abbr, x + size / 2.0f, y + size * 0.26f, size - 2, 0.55f * scale, C_WHITE, 1);
}

/* ---- filtering ------------------------------------------------------------- */
static int count_for(int sys)
{
    int n = 0;
    for (int i = 0; i < total; i++) if (games[i].sys == sys) n++;
    return n;
}

static void rebuild_view(void)
{
    nview = 0;
    for (int i = 0; i < total; i++) if (filter < 0 || games[i].sys == filter) view[nview++] = i;
    if (sel >= nview) sel = nview ? nview - 1 : 0;
    top = 0;
    if (sel >= VISIBLE_ROWS) top = sel - VISIBLE_ROWS + 1;
}

static void next_filter(void)
{
    int f = filter;
    for (int tries = 0; tries <= SYS_COUNT; tries++) {
        f++;
        if (f >= SYS_COUNT) { f = -1; break; }
        if (count_for(f) > 0) break;
    }
    filter = f;
    sel = 0; top = 0;
    rebuild_view();
}

/* ---- core installation check ----------------------------------------------- */
static void check_cores(void)
{
    for (int i = 0; i < SYS_COUNT; i++) {
        u64 tid = core_title_id(i);
        AM_TitleEntry te;
        core_ok[i] = R_SUCCEEDED(AM_GetTitleInfo(MEDIATYPE_SD, 1, &tid, &te));
    }
}

/* ---- launching ------------------------------------------------------------- */
static const u8 ARGV_HMAC[0x20] = {   /* sha-256 of "ARGV": marks the block as program arguments */
    0x1d, 0x78, 0xff, 0xb9, 0xc5, 0xbc, 0x78, 0xb7, 0xac, 0x29, 0x1d, 0x3e, 0x16, 0xd0, 0xcf, 0x53,
    0xef, 0x12, 0x58, 0x83, 0xb6, 0x9e, 0x2f, 0x79, 0x47, 0xf9, 0x35, 0x61, 0xeb, 0x50, 0xd7, 0x67 };

static bool launch(const Game *g)
{
    check_cores();
    const SysInfo *s = &SYSTEMS[g->sys];
    if (!core_ok[g->sys]) {
        set_status("Core not installed: %s. Install its CIA first.", s->core);
        return false;
    }
    struct { u32 argc; char args[0x300 - 4]; } param;
    memset(&param, 0, sizeof param);
    size_t a0 = strlen(RA_ELF) + 1, a1 = strlen(g->path) + 1;
    if (a0 + a1 > sizeof param.args) { set_status("Path is too long to pass to the core."); return false; }
    memcpy(param.args, RA_ELF, a0);
    memcpy(param.args + a0, g->path, a1);
    param.argc = 2;

    Result ret = APT_PrepareToDoApplicationJump(0, core_title_id(g->sys), MEDIATYPE_SD);
    if (R_SUCCEEDED(ret)) {
        u8 hmac[0x20];
        memcpy(hmac, ARGV_HMAC, sizeof hmac);
        ret = APT_DoApplicationJump(&param, sizeof(u32) + a0 + a1, hmac);
    }
    set_status("Launch failed (0x%08lX).", (unsigned long)ret);
    return false;
}

/* ---- drawing --------------------------------------------------------------- */
static void draw_scanlines(float w, float h)
{
    for (int y = 0; y < (int)h; y += 3) C2D_DrawRectSolid(0, y, Z_TOP, w, 1, RGBA(0, 30, 50, 16));
}

static void draw_header(const char *title, const char *right)
{
    C2D_DrawRectangle(0, 0, Z_MID, TOP_W, HEADER_H, C_HDR_TOP, C_HDR_TOP, C_HDR_BOT, C_HDR_BOT);
    C2D_DrawRectSolid(0, HEADER_H - 2, Z_FG, TOP_W, 1, C_INK2);
    C2D_DrawRectSolid(0, HEADER_H - 1, Z_FG, TOP_W, 1, C_ACCENT);
    draw_text(title, 8, 4, 150, 0.6f, C_BLACK, 0);
    if (right && right[0]) draw_text(right, TOP_W - 8, 6, 200, 0.5f, C_INK2, 2);
}

static void draw_list(void)
{
    C2D_DrawRectangle(0, 0, Z_BG, TOP_W, TOP_H, C_LCD_TOP, C_LCD_TOP, C_LCD_BOT, C_LCD_BOT);
    char right[64];
    const char *fname = filter < 0 ? "All" : SYSTEMS[filter].abbr;
    snprintf(right, sizeof right, "%s  |  %d game%s", fname, nview, nview == 1 ? "" : "s");
    draw_header("Retro Launcher", right);

    if (nview == 0) {
        draw_text("No games found", TOP_W / 2.0f, 92, 360, 0.7f, C_GRAY, 1);
        draw_text("Put ROMs anywhere on the SD card", TOP_W / 2.0f, 124, 380, 0.45f, C_GRAY, 1);
        draw_text("then press Y to scan again", TOP_W / 2.0f, 144, 380, 0.45f, C_GRAY, 1);
    }
    for (int r = 0; r < VISIBLE_ROWS; r++) {
        int vi = top + r;
        if (vi >= nview) break;
        const Game *g = &games[view[vi]];
        float y = HEADER_H + 2 + r * ROW_H;
        bool on = (vi == sel);
        if (on) {
            C2D_DrawRectangle(0, y, Z_MID, TOP_W - 7, ROW_H, C_SEL_TOP, C_SEL_TOP, C_SEL_BOT, C_SEL_BOT);
            C2D_DrawRectSolid(0, y, Z_FG, 4, ROW_H, C_ACCENT);
        } else {
            C2D_DrawRectSolid(10, y + ROW_H - 1, Z_MID, TOP_W - 26, 1, C_LINE);
        }
        draw_badge(g->sys, 12, y + 1, 1.0f);
        draw_text(g->title, 54, y + 3, TOP_W - 72, 0.55f, on ? C_WHITE : C_BLACK, 0);
        draw_text(SYSTEMS[g->sys].name, 54, y + 19, TOP_W - 72, 0.4f, on ? C_ACCENT : C_GRAY, 0);
    }
    if (nview > VISIBLE_ROWS) {
        float track_h = VISIBLE_ROWS * ROW_H;
        float bar_h = track_h * VISIBLE_ROWS / nview; if (bar_h < 14) bar_h = 14;
        float by = HEADER_H + 2 + (track_h - bar_h) * top / (float)(nview - VISIBLE_ROWS);
        C2D_DrawRectSolid(TOP_W - 5, HEADER_H + 2, Z_MID, 4, track_h, RGB(186, 201, 209));
        C2D_DrawRectSolid(TOP_W - 5, by, Z_FG, 4, bar_h, C_INK2);
    }
    draw_scanlines(TOP_W, TOP_H);
}

#define PLAY_X 60
#define PLAY_Y 188
#define PLAY_W 200
#define PLAY_H 36

static bool in_play(int x, int y) { return x >= PLAY_X && x < PLAY_X + PLAY_W && y >= PLAY_Y && y < PLAY_Y + PLAY_H; }

static void draw_details(void)
{
    C2D_DrawRectangle(0, 0, Z_BG, 320, 240, C_BODY_TOP, C_BODY_TOP, C_BODY_BOT, C_BODY_BOT);
    C2D_DrawRectSolid(0, 0, Z_MID, 320, 1, RGBA(255, 255, 255, 220));
    /* LCD panel */
    C2D_DrawRectSolid(8, 8, Z_MID, 304, 168, C_INK2);
    C2D_DrawRectangle(10, 10, Z_MID + 0.02f, 300, 164, C_LCD_TOP, C_LCD_TOP, C_LCD_BOT, C_LCD_BOT);
    u32 status_color = C_GREEN;
    char line[160] = "Ready";
    if (nview > 0) {
        const Game *g = &games[view[sel]];
        const SysInfo *s = &SYSTEMS[g->sys];
        draw_badge(g->sys, 22, 24, 2.0f);
        draw_text(g->title, 100, 20, 202, 0.6f, C_BLACK, 0);
        draw_text(s->name, 100, 44, 202, 0.45f, C_INK2, 0);
        char info[96];
        if (g->size >= 1024ULL * 1024ULL) snprintf(info, sizeof info, "%.1f MB  |  core: %s", (double)g->size / (1024.0 * 1024.0), s->core);
        else snprintf(info, sizeof info, "%llu KB  |  core: %s", (unsigned long long)(g->size / 1024), s->core);
        draw_text(info, 100, 62, 202, 0.4f, C_GRAY, 0);
        const char *p = g->path; if (strncmp(p, "sdmc:", 5) == 0) p += 5;
        draw_text(p, 22, 112, 280, 0.38f, C_GRAY, 0);
        if (!core_ok[g->sys]) { snprintf(line, sizeof line, "Install the %s core CIA (RetroArch cores)", s->core); status_color = C_RED; }
        else if (s->heavy && !is_new3ds) { snprintf(line, sizeof line, "%s needs a New 3DS to run well", s->abbr); status_color = C_AMBER; }
    }
    if (status[0]) { snprintf(line, sizeof line, "%s", status); status_color = C_RED; }
    draw_text(line, 160, 146, 290, 0.38f, status_color, 1);

    /* play button */
    bool can = nview > 0;
    u32 a = can ? C_SEL_TOP : RGB(150, 158, 168), b = can ? C_SEL_BOT : RGB(120, 128, 138);
    C2D_DrawRectSolid(PLAY_X - 1, PLAY_Y - 1, Z_MID, PLAY_W + 2, PLAY_H + 2, can ? C_ACCENT : C_GRAY);
    C2D_DrawRectangle(PLAY_X, PLAY_Y, Z_FG, PLAY_W, PLAY_H, a, a, b, b);
    C2D_DrawTriangle(PLAY_X + 64, PLAY_Y + 9, C_ACCENT, PLAY_X + 64, PLAY_Y + 27, C_ACCENT, PLAY_X + 80, PLAY_Y + 18, C_ACCENT, Z_TEXT);
    draw_text("PLAY", PLAY_X + 92, PLAY_Y + 7, 90, 0.7f, C_WHITE, 0);
    draw_text("A play   X system   Y rescan   START exit", 160, 228, 310, 0.38f, C_INK2, 1);
    draw_scanlines(320, 240);
}

static void render(C3D_RenderTarget *topt, C3D_RenderTarget *bot)
{
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TextBufClear(textbuf);
    C2D_TargetClear(topt, C_LCD_TOP);
    C2D_SceneBegin(topt);
    draw_list();
    C2D_TargetClear(bot, C_BODY_BOT);
    C2D_SceneBegin(bot);
    draw_details();
    C3D_FrameEnd(0);
}

/* ---- scanning screen ------------------------------------------------------- */
typedef struct { C3D_RenderTarget *top, *bot; u64 last; } ScanUi;

static void draw_scanning(C3D_RenderTarget *topt, C3D_RenderTarget *bot, int found, int visited, const char *dir)
{
    char sub[64];
    snprintf(sub, sizeof sub, "%d found  |  %d files checked", found, visited);
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TextBufClear(textbuf);
    C2D_TargetClear(topt, C_LCD_TOP);
    C2D_SceneBegin(topt);
    C2D_DrawRectangle(0, 0, Z_BG, TOP_W, TOP_H, C_LCD_TOP, C_LCD_TOP, C_LCD_BOT, C_LCD_BOT);
    draw_header("Retro Launcher", "");
    draw_text("Looking for games...", TOP_W / 2.0f, 76, 360, 0.7f, C_BLACK, 1);
    draw_text(sub, TOP_W / 2.0f, 106, 360, 0.5f, C_INK2, 1);
    float bx = 60, bw = TOP_W - 120, by = 134, bh = 12;
    C2D_DrawRectSolid(bx - 2, by - 2, Z_MID, bw + 4, bh + 4, C_INK2);
    C2D_DrawRectSolid(bx, by, Z_FG, bw, bh, RGB(160, 178, 188));
    float t = (float)(osGetTime() % 1200) / 1200.0f, w = bw * 0.25f;
    C2D_DrawRectangle(bx + (bw - w) * t, by, Z_TEXT, w, bh, C_ACCENT, C_ACCENT_D, C_ACCENT, C_ACCENT_D);
    const char *d = dir; if (strncmp(d, "sdmc:", 5) == 0) d += 5;
    draw_text(d[0] ? d : "/", TOP_W / 2.0f, 162, 360, 0.4f, C_GRAY, 1);
    draw_text("Press START to stop and use what was found", TOP_W / 2.0f, 190, 380, 0.4f, C_GRAY, 1);
    draw_scanlines(TOP_W, TOP_H);
    C2D_TargetClear(bot, C_BODY_BOT);
    C2D_SceneBegin(bot);
    C3D_FrameEnd(0);
}

static int on_scan(int found, int visited, const char *dir, void *user)
{
    ScanUi *ui = user;
    if (!aptMainLoop()) { quit = true; return 1; }
    hidScanInput();
    if (hidKeysDown() & KEY_START) return 1;
    u64 now = osGetTime();
    if (now - ui->last >= 100) { ui->last = now; draw_scanning(ui->top, ui->bot, found, visited, dir); }
    return 0;
}

static void do_scan(C3D_RenderTarget *topt, C3D_RenderTarget *bot)
{
    total = nview = 0; sel = top = 0; filter = -1;
    ScanUi ui = { topt, bot, 0 };
    draw_scanning(topt, bot, 0, 0, "sdmc:");
    total = scan_games(games, MAX_GAMES, on_scan, &ui);
    rebuild_view();
    check_cores();
    status[0] = 0;
}

/* ---- main ------------------------------------------------------------------ */
static void clamp_view(void)
{
    if (nview == 0) { sel = top = 0; return; }
    if (sel < 0) sel = 0;
    if (sel >= nview) sel = nview - 1;
    if (sel < top) top = sel;
    if (sel >= top + VISIBLE_ROWS) top = sel - VISIBLE_ROWS + 1;
    if (top < 0) top = 0;
}

int main(void)
{
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    amInit();
    C3D_RenderTarget *topt = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget *bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textbuf = C2D_TextBufNew(8192);

    APT_CheckNew3DS(&is_new3ds);
    load_overrides();
    do_scan(topt, bot);
    bool dirty = true;
    bool touch_prev = false;

    while (!quit && aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown(), held = hidKeysHeld();
        if (down & KEY_START) break;
        int old = sel;
        if (down & KEY_DOWN) sel++;
        if (down & KEY_UP) sel--;
        if (down & (KEY_RIGHT | KEY_R)) sel += VISIBLE_ROWS;
        if (down & (KEY_LEFT | KEY_L)) sel -= VISIBLE_ROWS;
        clamp_view();
        if (sel != old) { status[0] = 0; dirty = true; }

        if (down & KEY_X) { next_filter(); status[0] = 0; dirty = true; }
        if (down & KEY_Y) { do_scan(topt, bot); dirty = true; }
        if (down & KEY_A) { if (nview > 0) launch(&games[view[sel]]); dirty = true; }

        bool touching = (held & KEY_TOUCH) != 0;
        if (touching && !touch_prev) {
            touchPosition tp; hidTouchRead(&tp);
            if (nview > 0 && in_play(tp.px, tp.py)) { launch(&games[view[sel]]); dirty = true; }
        }
        touch_prev = touching;

        if (dirty) { render(topt, bot); dirty = false; }
        else gspWaitForVBlank();
    }

    C2D_TextBufDelete(textbuf);
    C2D_Fini();
    C3D_Fini();
    amExit();
    gfxExit();
    return 0;
}
