#ifndef DSFL_QR_H
#define DSFL_QR_H

#include <stdint.h>

#define QR_MAX 41

typedef struct {
    int size;
    uint8_t m[QR_MAX][QR_MAX];
} QrCode;

int qr_encode(QrCode *q, const char *text);
int qr_dark(const QrCode *q, int x, int y);

#endif
