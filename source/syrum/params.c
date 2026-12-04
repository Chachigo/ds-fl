#include "synth.h"
#include "tables_data.h"
#include "values.h"
#include <stdio.h>
#include <string.h>

#define OSCP(on, wt)                                                                                                                       \
    { "ON", 0, 1, on, PF_ONOFF }, { "TABLE", 0, SYR_TABLES - 1, 0, PF_LIST }, { "WT POS", 0, 127, wt, PF_NUM },                            \
            { "UNISON", 1, SYR_MAX_UNI, 1, PF_NUM }, { "DETUNE", 0, 127, 25, PF_NUM }, { "BLEND", 0, 127, 95, PF_PCT },                    \
            { "OCT", -3, 3, 0, PF_OCT }, { "SEMI", -12, 12, 0, PF_SEMI }, { "FINE", -100, 100, 0, PF_CENT },                               \
            { "PAN", -64, 63, 0, PF_PAN }, { "LEVEL", 0, 127, 95, PF_PCT },                                                                \
    {                                                                                                                                      \
        "PHASE", 0, 127, 127, PF_PHASE                                                                                                     \
    }

#define LFOP(dest)                                                                                                                         \
    { "SHAPE", 0, NLSHAPES - 1, 0, PF_LIST }, { "RATE", 0, 127, 60, PF_RATE }, { "DEPTH", 0, 127, 0, PF_PCT },                             \
            { "DEST", 0, NLDEST - 1, dest, PF_LIST },                                                                                      \
    {                                                                                                                                      \
        "RISE", 0, 127, 0, PF_MS                                                                                                           \
    }

const SyrParamInfo g_syrParams[NP] = {
    OSCP(1, 0),
    OSCP(0, 0),
    { "ON", 0, 1, 1, PF_ONOFF },
    { "TYPE", 0, NFTYPES - 1, 0, PF_LIST },
    { "CUTOFF", 0, 127, 127, PF_CUT },
    { "RES", 0, 127, 10, PF_PCT },
    { "DRIVE", 0, 127, 0, PF_PCT },
    { "FAT", 0, 127, 0, PF_PCT },
    { "MIX", 0, 127, 127, PF_PCT },
    { "KEY", 0, 1, 0, PF_ONOFF },
    { "ATTACK", 0, 127, 0, PF_MS },
    { "HOLD", 0, 127, 0, PF_MS },
    { "DECAY", 0, 127, 80, PF_MS },
    { "SUSTAIN", 0, 127, 127, PF_PCT },
    { "RELEASE", 0, 127, 30, PF_MS },
    { "ATTACK", 0, 127, 0, PF_MS },
    { "DECAY", 0, 127, 70, PF_MS },
    { "SUSTAIN", 0, 127, 0, PF_PCT },
    { "RELEASE", 0, 127, 40, PF_MS },
    { "AMOUNT", -64, 63, 0, PF_BIP },
    LFOP(LD_WTA),
    LFOP(LD_CUT),
    { "MODE", 0, NDMODES - 1, 0, PF_LIST },
    { "DRIVE", 0, 127, 40, PF_PCT },
    { "TONE", 0, 127, 100, PF_PCT },
    { "MIX", 0, 127, 0, PF_PCT },
    { "TIME", 0, 127, 70, PF_DTIME },
    { "FEEDBK", 0, 127, 50, PF_PCT },
    { "TONE", 0, 127, 80, PF_PCT },
    { "MIX", 0, 127, 0, PF_PCT },
    { "SIZE", 0, 127, 80, PF_PCT },
    { "DAMP", 0, 127, 50, PF_PCT },
    { "WIDTH", 0, 127, 110, PF_PCT },
    { "MIX", 0, 127, 0, PF_PCT },
    { "VOICES", 1, SYR_VOICES, 8, PF_NUM },
    { "GLIDE", 0, 127, 0, PF_MS },
    { "VELO", 0, 127, 64, PF_PCT },
    { "MASTER", 0, 127, 100, PF_PCT },
    { "LEGATO", 0, 1, 0, PF_ONOFF },
};

static const char *const k_ftype[NFTYPES] = { "MG Low 12", "MG Low 24", "High 12", "Band 12", "Notch" };
static const char *const k_lshape[NLSHAPES] = { "SINE", "TRI", "SAW", "SQR", "S&H", "RAMP" };
static const char *const k_ldest[NLDEST] = { "OFF", "WT A", "WT B", "WT A+B", "CUTOFF", "PITCH", "LEVEL" };
static const char *const k_dmode[NDMODES] = { "TUBE", "HARD", "FOLD", "CRUSH" };

const char *syrum_table_name(int t)
{
    if (t == SYR_USER_TABLE) return "User Draw";
    if (t >= 0 && t < STOCK_TABLES) return k_table_names[t];
    return "?";
}

const char *syrum_param_list(int id, int v)
{
    switch (id) {
    case P_A_TBL:
    case P_B_TBL: return syrum_table_name(v);
    case P_F_TYPE: return k_ftype[v];
    case P_L1_SHAPE:
    case P_L2_SHAPE: return k_lshape[v];
    case P_L1_DEST:
    case P_L2_DEST: return k_ldest[v];
    case P_D_MODE: return k_dmode[v];
    }
    return "";
}

int syrum_param_ms(int v) { return k_ms[v & 127]; }

void syrum_param_format(int id, int v, char *o, int n)
{
    const SyrParamInfo *pi = &g_syrParams[id];
    switch (pi->fmt) {
    case PF_PCT: snprintf(o, n, "%d%%", (v * 100 + 63) / 127); break;
    case PF_BIP: snprintf(o, n, "%+d%%", v * 100 / 64); break;
    case PF_MS: {
        int ms = k_ms[v & 127];
        if (ms < 1000) snprintf(o, n, "%d ms", ms);
        else snprintf(o, n, "%d.%d s", ms / 1000, ms % 1000 / 100);
        break;
    }
    case PF_CUT: {
        int hz = k_cut_hz[v & 127];
        if (hz < 1000) snprintf(o, n, "%d Hz", hz);
        else snprintf(o, n, "%d.%dk", hz / 1000, hz / 100 % 10);
        break;
    }
    case PF_OCT: snprintf(o, n, "%+d", v); break;
    case PF_SEMI: snprintf(o, n, "%+d st", v); break;
    case PF_CENT: snprintf(o, n, "%+d ct", v); break;
    case PF_LIST: snprintf(o, n, "%s", syrum_param_list(id, v)); break;
    case PF_ONOFF: snprintf(o, n, "%s", v ? "ON" : "OFF"); break;
    case PF_PAN:
        if (!v) snprintf(o, n, "C");
        else snprintf(o, n, "%c%d", v < 0 ? 'L' : 'R', (v < 0 ? -v : v) * 100 / 64);
        break;
    case PF_PHASE:
        if (v >= 127) snprintf(o, n, "RAND");
        else snprintf(o, n, "%d", v * 360 / 127);
        break;
    case PF_RATE: {
        int c = k_rate_chz[v & 127];
        if (c < 100) snprintf(o, n, "0.%02d Hz", c);
        else snprintf(o, n, "%d.%d Hz", c / 100, c / 10 % 10);
        break;
    }
    case PF_DTIME: snprintf(o, n, "%d ms", k_dly_ms[v & 127]); break;
    default: snprintf(o, n, "%d", v); break;
    }
}

void syrum_patch_defaults(SyrPatch *p)
{
    memset(p, 0, sizeof(*p));
    snprintf(p->name, sizeof(p->name), "Init");
    for (int i = 0; i < NP; i++) p->p[i] = g_syrParams[i].def;
}
