#include <nds.h>
#include <math.h>
#include <string.h>

#include "views.h"
#include "ui.h"
#include "audio_ds.h"

#define N 512
#define BARS 24

static int16_t s_sin[N / 2 + N / 4];
static int16_t s_win[N];
static uint16_t s_edge[BARS + 1];
static int s_ready;
static int s_bar[BARS], s_peak[BARS], s_peakHold[BARS];

static void vis_init(void)
{
    for (int i = 0; i < N / 2 + N / 4; i++) s_sin[i] = (int16_t)(32767.0 * sin(2 * M_PI * i / N));
    for (int i = 0; i < N; i++) s_win[i] = (int16_t)(32767.0 * (0.5 - 0.5 * cos(2 * M_PI * i / (N - 1))));
    for (int b = 0; b <= BARS; b++) {
        int e = (int)(1.5 * pow(255.0 / 1.5, (double)b / BARS) + 0.5);
        if (b && e <= s_edge[b - 1]) e = s_edge[b - 1] + 1;
        s_edge[b] = (uint16_t)e;
    }
    s_ready = 1;
}

static void fft(int32_t *re, int32_t *im)
{
    for (int i = 1, j = 0; i < N; i++) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            int32_t t = re[i];
            re[i] = re[j];
            re[j] = t;
            t = im[i];
            im[i] = im[j];
            im[j] = t;
        }
    }
    for (int len = 2, st = N / 2; len <= N; len <<= 1, st >>= 1)
        for (int i = 0; i < N; i += len)
            for (int k = 0; k < len / 2; k++) {
                int32_t wr = s_sin[k * st + N / 4], wi = -s_sin[k * st];
                int a = i + k, b = a + len / 2;
                int32_t tr = (re[b] * wr - im[b] * wi) >> 15, ti = (re[b] * wi + im[b] * wr) >> 15;
                re[b] = (re[a] - tr) >> 1;
                im[b] = (im[a] - ti) >> 1;
                re[a] = (re[a] + tr) >> 1;
                im[a] = (im[a] + ti) >> 1;
            }
}

static int log2q8(uint32_t v)
{
    if (!v) return 0;
    int n = 31 - __builtin_clz(v);
    uint32_t f = n >= 8 ? (v >> (n - 8)) & 255 : (v << (8 - n)) & 255;
    return n * 256 + (int)f;
}

static void spectrum(Surf *s, int x, int y, int w, int h)
{
    static int16_t smp[N];
    static int32_t re[N], im[N];
    audio_scope(smp, N);
    for (int i = 0; i < N; i++) {
        re[i] = (smp[i] * s_win[i]) >> 15;
        im[i] = 0;
    }
    fft(re, im);
    int bw = w / BARS, segH = h < 30 ? 2 : 4;
    for (int b = 0; b < BARS; b++) {
        uint32_t m = 0;
        for (int k = s_edge[b]; k < s_edge[b + 1] && k < N / 2; k++) {
            uint32_t ar = (uint32_t)(re[k] < 0 ? -re[k] : re[k]), ai = (uint32_t)(im[k] < 0 ? -im[k] : im[k]);
            uint32_t mag = ar > ai ? ar + ai / 2 : ai + ar / 2;
            if (mag > m) m = mag;
        }
        int lv = (log2q8(m * 16 + 1) - 3 * 256) * h / (11 * 256);
        lv = lv < 0 ? 0 : lv > h ? h : lv;
        int cur = lv * 16;
        s_bar[b] = cur > s_bar[b] ? cur : s_bar[b] - 40;
        if (s_bar[b] < 0) s_bar[b] = 0;
        if (s_bar[b] >= s_peak[b]) {
            s_peak[b] = s_bar[b];
            s_peakHold[b] = 12;
        } else if (s_peakHold[b]) s_peakHold[b]--;
        else s_peak[b] -= 16;
        int bh = s_bar[b] / 16, bx = x + b * bw + 1;
        for (int sy = 0; sy + segH <= bh; sy += segH) {
            int t = sy * 16 / h;
            Col c = t > 13 ? C_REC : t > 9 ? C_ACCENT : C_GREEN;
            gfx_fill(s, bx, y + h - sy - segH + 1, bw - 1, segH - (segH > 2), c);
        }
        int py = s_peak[b] / 16;
        if (py > 1 && h >= 30) gfx_fill(s, bx, y + h - py, bw - 2, 1, C_TEXT);
    }
}

static void waveform(Surf *s, int x, int y, int w, int h)
{
    static int16_t smp[N];
    audio_scope(smp, N);
    int start = 0;
    for (int i = 1; i < N - w; i++)
        if (smp[i - 1] < 0 && smp[i] >= 0) {
            start = i;
            break;
        }
    gfx_hline(s, x, y + h / 2, w, HEXC(0x2A3237));
    int py = y + h / 2, amp = h / 2 - (h < 20 ? 1 : 2);
    for (int i = 0; i < w; i++) {
        int v = smp[start + i] * amp / 32768;
        int ny = y + h / 2 - v;
        if (i) gfx_line(s, x + i - 1, py, x + i, ny, C_ACCENT);
        py = ny;
    }
}

void vis_strip(App *a, Surf *s, int x, int y, int w, int h)
{
    if (!s_ready) vis_init();
    gfx_fill(s, x, y, w, h, HEXC(0x1B2125));
    if (a->setVis == 2) waveform(s, x, y, w, h);
    else spectrum(s, x, y, w, h);
}
