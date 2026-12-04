#ifndef DSFL_CHOP_H
#define DSFL_CHOP_H
#include <stdint.h>

int chop_even(uint32_t frames, int n, uint32_t *out);
int chop_detect(const int16_t *data, uint32_t frames, uint32_t rate, int max, uint32_t *out);

#endif
