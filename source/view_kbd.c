#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "audio_ds.h"
#include "ui.h"

#define KW 25
#define KH 22
#define KX0 3
#define KY0 48

static const char *k_rows[2][4] = {
    { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_.!" },
    { "1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_.!" },
};

static int kb_max(const App *a)
{
    switch (a->kbTarget) {
    case KB_PROJECT: return (int)sizeof(a->proj.name) - 1;
    case KB_PATTERN: return (int)sizeof(a->proj.pat[0].name) - 1;
    default: return DSFL_NAME_MAX - 1;
    }
}

void kb_open(App *a, int target, int idx)
{
    const char *cur = "";
    if (target == KB_PROJECT) cur = a->proj.name;
    else if (target == KB_PATTERN) cur = a->proj.pat[idx].name;
    else cur = a->proj.ch[idx].name;
    a->kbOpen = 1;
    a->kbTarget = target;
    a->kbIdx = idx;
    a->kbShift = 0;
    snprintf(a->kbBuf, sizeof(a->kbBuf), "%s", cur);
    a->kbBuf[kb_max(a)] = 0;
    a->dd = 0;
    ui_mark_all(a);
}

static void kb_commit(App *a)
{
    app_lock();
    if (a->kbTarget == KB_PROJECT) snprintf(a->proj.name, sizeof(a->proj.name), "%s", a->kbBuf);
    else if (a->kbTarget == KB_PATTERN) snprintf(a->proj.pat[a->kbIdx].name, sizeof(a->proj.pat[0].name), "%.11s", a->kbBuf);
    else snprintf(a->proj.ch[a->kbIdx].name, DSFL_NAME_MAX, "%.7s", a->kbBuf);
    app_unlock();
    a->kbOpen = 0;
    app_status(a, "Renamed");
    ui_mark_all(a);
}

void kb_draw(App *a, Surf *s)
{
    static const char *what[3] = { "Name the project", "Rename pattern", "Rename channel" };
    gfx_fill(s, 0, 0, GW, DOCK_Y, C_DESK);
    ui_titlebar(s, what[a->kbTarget], NULL);
    ui_close(s, GW - 7, 8);
    gfx_fill(s, 4, 20, GW - 8, 22, C_BORDER);
    gfx_fill(s, 5, 21, GW - 10, 20, C_LCD_BG);
    int w = gfx_text(s, F_TITLE, 10, 24, a->kbBuf, C_ACCENT);
    gfx_fill(s, 11 + w, 24, 2, 14, C_TEXT);
    char t[16];
    snprintf(t, sizeof(t), "%d/%d", (int)strlen(a->kbBuf), kb_max(a));
    gfx_text_r(s, F_SMALL, GW - 8, 27, t, C_TEXT_DIM);
    for (int r = 0; r < 4; r++)
        for (int i = 0; i < 10; i++) {
            char c[2] = { k_rows[a->kbShift][r][i], 0 };
            ui_button(s, KX0 + i * KW, KY0 + r * KH, KW - 2, KH - 2, c, 0);
        }
    int y = KY0 + 4 * KH;
    ui_button(s, KX0, y, 48, KH, a->kbShift ? "abc" : "ABC", a->kbShift);
    ui_button(s, KX0 + 50, y, 98, KH, "space", 0);
    ui_button(s, KX0 + 150, y, 48, KH, "< Del", 0);
    ui_button(s, KX0 + 200, y, 48, KH, "OK", 1);
}

void kb_input(App *a, Input *in)
{
    if (in->down & KEY_B) {
        a->kbOpen = 0;
        ui_mark_all(a);
        return;
    }
    if (in->down & (KEY_A | KEY_START)) {
        kb_commit(a);
        return;
    }
    if (in->down & KEY_Y) {
        a->kbShift ^= 1;
        a->dirtyBot = 1;
    }
    if (!in->tdown) return;
    int x = in->tx, y = in->ty, n = (int)strlen(a->kbBuf), max = kb_max(a);
    if (y >= DOCK_Y || (y < TITLE_H && x >= GW - 22)) {
        a->kbOpen = 0;
        ui_mark_all(a);
        return;
    }
    if (y >= KY0 && y < KY0 + 4 * KH && x >= KX0 && x < KX0 + 10 * KW) {
        char c = k_rows[a->kbShift][(y - KY0) / KH][(x - KX0) / KW];
        if (n < max) {
            a->kbBuf[n] = c;
            a->kbBuf[n + 1] = 0;
        }
    } else if (y >= KY0 + 4 * KH && y < KY0 + 5 * KH) {
        if (x < KX0 + 49) a->kbShift ^= 1;
        else if (x < KX0 + 149) {
            if (n < max && n > 0) {
                a->kbBuf[n] = ' ';
                a->kbBuf[n + 1] = 0;
            }
        } else if (x < KX0 + 199) {
            if (n) a->kbBuf[n - 1] = 0;
        } else {
            kb_commit(a);
            return;
        }
    } else return;
    a->dirtyBot = 1;
}
