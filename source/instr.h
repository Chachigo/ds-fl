#ifndef DSFL_INSTR_H
#define DSFL_INSTR_H

#include <stdint.h>
#include "engine.h"
#include "mixer.h"

#define INSTR_RATE 32000

typedef struct {
    const char *name;
    const char *chName;
    const char *group;
    uint8_t prm[SP_COUNT];
    uint8_t mono;
} SynthPreset;

typedef struct {
    const char *name;
    const char *chName;
    const char *group;
    uint8_t atk, dec, sus, rel, cut;
} RomInfo;

int instr_synth_menu_count(void);
const SynthPreset *instr_synth(int i);
int instr_synth_at(int menuPos);
int instr_synth_pos(int idx);
void instr_apply_synth(Channel *c, int preset);

int instr_rom_count(void);
const RomInfo *instr_rom(int i);
void instr_apply_rom(Channel *c, int idx);

int instr_rom_render(int idx, MixZone *z, int maxZones, uint32_t *bytes);

int8_t *instr_draw_wave(Channel *c);
void instr_draw_shape(Channel *c, int shape);
void instr_apply_draw(Channel *c);
int instr_draw_render(const int8_t *wave, MixZone *z, int maxZones, uint32_t *bytes);

uint32_t instr_render_chime(int16_t **out);

const char *instr_wave_name(int w);

#endif
