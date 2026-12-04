#include <nds.h>
#include "ui.h"
#include "skin.h"

static u16 *s_topVram;

void ui_init(void)
{
    lcdMainOnBottom();
    videoSetMode(MODE_FB0);
    vramSetBankA(VRAM_A_LCD);

    videoSetModeSub(MODE_5_2D);
    vramSetBankC(VRAM_C_SUB_BG);
    int bg = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    s_topVram = bgGetGfxPtr(bg);
}

static void copy_rows(const Surf *s, u16 *vram, int y0, int y1)
{
    if (y0 < 0) y0 = 0;
    if (y1 > GH) y1 = GH;
    if (y1 <= y0) return;
    const u16 *src = s->px + y0 * GW;
    u32 bytes = (u32)(y1 - y0) * GW * 2;
    static u16 themed[GW * GH] __attribute__((aligned(32)));
    if (skin_apply(src, themed + y0 * GW, (y1 - y0) * GW)) src = themed + y0 * GW;
    DC_FlushRange(src, bytes);
    dmaCopyWords(3, src, vram + y0 * GW, bytes);
}

void ui_present(int bot, int top)
{
    int y0[2], y1[2];
    if (bot) {
        int n = ui_take_bands(0, y0, y1);
        for (int i = 0; i < n; i++) copy_rows(&g_bot, VRAM_A, y0[i], y1[i]);
    }
    if (top) {
        int n = ui_take_bands(1, y0, y1);
        for (int i = 0; i < n; i++) copy_rows(&g_top, s_topVram, y0[i], y1[i]);
    }
}
