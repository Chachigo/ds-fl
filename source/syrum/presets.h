#ifndef SYRUM_PRESETS_H
#define SYRUM_PRESETS_H
#include "synth.h"
int syrum_preset_count(void);
void syrum_preset_get(int i, SyrPatch *p);
const char *syrum_preset_category(int i);
#endif
