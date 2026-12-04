#include "synthkit.h"
#include "sinetab.h"
#include <stdlib.h>
#include <string.h>

#define MS(x) ((uint32_t)((x) * SYNTH_RATE / 1000))

static uint32_t g_noise = 0x1234567u;
static int32_t noise(void)
{
    g_noise = g_noise * 1664525u + 1013904223u;
    return (int16_t)(g_noise >> 16);
}

#define ENV_ONE (1u << 30)
static uint32_t decay_q24(uint32_t ms)
{
    uint32_t n = MS(ms);
    if (n < 2) n = 2;
    return (1u << 24) - ((1u << 24) + n / 2) / n;
}
static uint32_t env_step(uint32_t env, uint32_t d) { return (uint32_t)(((uint64_t)env * d) >> 24); }
#define ENV_Q15(e) ((int32_t)((e) >> 15))

static int32_t sine(uint32_t phase)
{
    uint32_t i = phase >> 24;
    int32_t a = g_sine256[i];
    int32_t b = g_sine256[(i + 1) & 255];
    int32_t frac = (int32_t)((phase >> 8) & 0xFFFF);
    return a + (((b - a) * frac) >> 16);
}

static uint32_t inc_q8(uint32_t hzQ8) { return (uint32_t)(((uint64_t)hzQ8 * 134218u) >> 8); }

static int16_t synth_softclip(int32_t x)
{
    const int64_t K = 32768;
    if (x > 3 * K) x = (int32_t)(3 * K);
    if (x < -3 * K) x = (int32_t)(-3 * K);
    int64_t x2 = (int64_t)x * x;
    int64_t y = ((int64_t)x * (27 * K * K + x2)) / (27 * K * K + 9 * x2);
    if (y > 32767) y = 32767;
    if (y < -32768) y = -32768;
    return (int16_t)y;
}

static void sweep_drum(
        int16_t *o, uint32_t n, uint32_t baseHz, uint32_t sweepHz, uint32_t sweepMs, uint32_t decayMs, uint32_t drive, uint32_t clickMs)
{
    uint32_t phase = 0;
    uint32_t sweep = (uint32_t)sweepHz << 20;
    uint32_t amp = ENV_ONE;
    uint32_t ds = decay_q24(sweepMs), da = decay_q24(decayMs);
    uint32_t attack = MS(3);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t hzQ8 = (baseHz << 8) + (sweep >> 12);
        phase += inc_q8(hzQ8);
        int32_t s = sine(phase);
        int32_t a = ENV_Q15(amp);
        if (i < attack) a = (int32_t)((int64_t)a * i / attack);
        int32_t v = (int32_t)(((int64_t)s * a) >> 15);
        if (i < MS(clickMs)) v += noise() / 4;
        v = (int32_t)((int64_t)v * drive / 16);
        o[i] = synth_softclip(v);
        sweep = env_step(sweep, ds);
        amp = env_step(amp, da);
    }
}

static int32_t lp1(int32_t state, int32_t x, int32_t a) { return state + (int32_t)(((int64_t)(x - state) * a) >> 16); }

uint32_t synth_make(int which, int16_t **out, uint32_t *outBytes)
{
    static const uint32_t lenMs[KIT_COUNT] = { 1400, 450, 300, 120, 300, 160 };
    if (which < 0 || which >= KIT_COUNT) return 0;
    uint32_t n = MS(lenMs[which]);
    uint32_t bytes = (n * 2 + 3) & ~3u;
    int16_t *o = (int16_t *)malloc(bytes);
    if (!o) return 0;
    memset(o, 0, bytes);
    g_noise = 0x1234567u + (uint32_t)which * 7919u;

    switch (which) {
    case KIT_808: sweep_drum(o, n, 49, 70, 30, 520, 40, 0); break;
    case KIT_KICK: sweep_drum(o, n, 48, 140, 28, 150, 28, 2); break;
    case KIT_CLAP: {
        int32_t lp = 0, hp = 0;
        uint32_t bursts[4] = { 0, MS(9), MS(18), MS(27) };
        for (uint32_t i = 0; i < n; i++) {
            int32_t env = 0;
            for (int b = 0; b < 3; b++)
                if (i >= bursts[b] && i < bursts[b] + MS(9)) {
                    uint32_t t = i - bursts[b];
                    env = 32767 - (int32_t)(t * 32767 / MS(9));
                }
            if (i >= bursts[3]) {
                uint32_t t = i - bursts[3];
                env = (int32_t)(32767 * (int64_t)(MS(140) > t ? MS(140) - t : 0) / MS(140));
                env = (int32_t)(((int64_t)env * env) >> 15);
            }
            int32_t x = noise();
            hp = lp1(hp, x, 9000);
            lp = lp1(lp, x - hp, 30000);
            int32_t v = (int32_t)(((int64_t)lp * env) >> 15);
            o[i] = synth_softclip(v * 2);
        }
        break;
    }
    case KIT_HAT: {
        int32_t lpS = 0;
        uint32_t amp = ENV_ONE, d = decay_q24(28);
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = noise();
            lpS = lp1(lpS, x, 22000);
            int32_t hpv = x - lpS;
            int32_t v = (int32_t)(((int64_t)hpv * ENV_Q15(amp)) >> 15);
            o[i] = synth_softclip(v * 3 / 2);
            amp = env_step(amp, d);
        }
        break;
    }
    case KIT_SNARE: {
        int32_t lpS = 0;
        uint32_t phase = 0, an = ENV_ONE, at = ENV_ONE;
        uint32_t dn = decay_q24(75), dt = decay_q24(45);
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = noise();
            lpS = lp1(lpS, x, 6000);
            int32_t nz = (int32_t)(((int64_t)(x - lpS) * ENV_Q15(an)) >> 15);
            phase += inc_q8(185 << 8);
            int32_t body = (int32_t)(((int64_t)sine(phase) * ENV_Q15(at)) >> 15);
            o[i] = synth_softclip(nz * 3 / 4 + body * 3 / 4);
            an = env_step(an, dn);
            at = env_step(at, dt);
        }
        break;
    }
    case KIT_PERC: {
        uint32_t p1 = 0, p2 = 0, amp = ENV_ONE, d = decay_q24(32);
        for (uint32_t i = 0; i < n; i++) {
            p1 += inc_q8(820 << 8);
            p2 += inc_q8(1340 << 8);
            int32_t s = (sine(p1) * 2 + sine(p2)) / 3;
            int32_t v = (int32_t)(((int64_t)s * ENV_Q15(amp)) >> 15);
            o[i] = synth_softclip(v);
            amp = env_step(amp, d);
        }
        break;
    }
    }
    uint32_t fade = MS(10);
    if (fade > n) fade = n;
    for (uint32_t i = 0; i < fade; i++) {
        uint32_t k = n - fade + i;
        o[k] = (int16_t)((int32_t)o[k] * (int32_t)(fade - i) / (int32_t)fade);
    }
    *out = o;
    if (outBytes) *outBytes = bytes;
    return n;
}
