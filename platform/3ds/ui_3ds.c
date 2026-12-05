// 3DS version of source/ui_ds.c: push the two 256x192 software surfaces to the 3DS screens.
#include <3ds.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "skin.h"

extern int g_dsfl_main_on_top; // set by lcdMainOnTop/lcdMainOnBottom (nds3ds.c)
static int s_shownOnTop = -1;

// 256x192 scaled x1.25 to 320x240: fills the bottom screen, centered on the 400x240 top one
// (no stretching: the top screen is 5:3, the DS picture 4:3). touchRead divides by 1.25.
#define TOP_OX 40
#define BOT_OX 0

void ui_init(void)
{
    gfxInitDefault();
    atexit(gfxExit);
    gfxSetScreenFormat(GFX_TOP, GSP_RGB5_A1_OES);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB5_A1_OES);
    // ponytail: single buffer so dirty bands stay valid; may tear, switch to double + full copy if it shows.
    gfxSetDoubleBuffering(GFX_TOP, false);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    u16 w, h;
    memset(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &w, &h), 0, w * h * 2);
    memset(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h), 0, w * h * 2);
}

// The 3DS framebuffer is stored rotated: column x holds 240 pixels, bottom to top.
// ponytail: nearest-neighbour x1.25 (every 4th pixel doubled); a filter if text looks uneven.
static void copy_rows(const Surf *s, gfxScreen_t scr, int ox, int y0, int y1)
{
    if (y0 < 0) y0 = 0;
    if (y1 > GH) y1 = GH;
    if (y1 <= y0) return;
    static u16 themed[GW * GH];
    const u16 *src = s->px;
    if (skin_apply(src + y0 * GW, themed + y0 * GW, (y1 - y0) * GW)) src = themed;
    u16 *fb = (u16 *)gfxGetFramebuffer(scr, GFX_LEFT, NULL, NULL);
    int ya = (y0 * 5 + 3) / 4, yb = (y1 * 5 + 3) / 4; // screen rows whose source row is in [y0, y1)
    for (int x = 0; x < 320; x++) {
        u16 *col = fb + (x + ox) * 240 + 239;
        const u16 *p = src + x * 4 / 5;
        for (int y = ya; y < yb; y++) {
            u16 c = p[y * 4 / 5 * GW]; // DS BGR555: r low bits
            col[-y] = (u16)((c & 31) << 11 | ((c >> 5) & 31) << 6 | ((c >> 10) & 31) << 1 | 1);
        }
    }
}

void ui_present(int bot, int top)
{
    int y0[2], y1[2];
    // Syrum's editor swaps screens. The DS just flips the LCDs; here both pictures move.
    int onTop = g_dsfl_main_on_top, full = onTop != s_shownOnTop;
    s_shownOnTop = onTop;
    gfxScreen_t botScr = onTop ? GFX_TOP : GFX_BOTTOM, topScr = onTop ? GFX_BOTTOM : GFX_TOP;
    int botOx = onTop ? TOP_OX : BOT_OX, topOx = onTop ? BOT_OX : TOP_OX;
    if (bot || full) {
        int n = ui_take_bands(0, y0, y1);
        if (full) copy_rows(&g_bot, botScr, botOx, 0, GH);
        else
            for (int i = 0; i < n; i++) copy_rows(&g_bot, botScr, botOx, y0[i], y1[i]);
    }
    if (top || full) {
        int n = ui_take_bands(1, y0, y1);
        if (full) copy_rows(&g_top, topScr, topOx, 0, GH);
        else
            for (int i = 0; i < n; i++) copy_rows(&g_top, topScr, topOx, y0[i], y1[i]);
    }
    gfxFlushBuffers();
    gfxSwapBuffers();
}
