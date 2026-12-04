#include "wav.h"
#include "adpcm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint16_t format;
    uint16_t channels;
    uint32_t rate;
    uint16_t blockAlign;
    uint16_t bits;
    uint32_t dataOffset;
    uint32_t dataSize;
    uint32_t decim;
    uint32_t spb;
    uint32_t fact;
} WavInfo;

static uint16_t rd16(const uint8_t *b) { return (uint16_t)(b[0] | (b[1] << 8)); }
static uint32_t rd32(const uint8_t *b) { return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24); }

const char *wav_error_str(WavResult r)
{
    switch (r) {
    case WAV_OK: return "OK";
    case WAV_ERR_OPEN: return "Can't open file";
    case WAV_ERR_NOT_WAV: return "Not a WAV file";
    case WAV_ERR_FORMAT: return "Unsupported WAV format";
    case WAV_ERR_EMPTY: return "WAV has no audio";
    case WAV_ERR_TOO_BIG: return "Too big for DS RAM";
    case WAV_ERR_NOMEM: return "Out of memory";
    case WAV_ERR_READ: return "Read error / corrupt";
    }
    return "Unknown error";
}

static WavResult parse_header(FILE *f, WavInfo *wi)
{
    uint8_t b[40];
    memset(wi, 0, sizeof(*wi));

    if (fseek(f, 0, SEEK_END) != 0) return WAV_ERR_READ;
    long fileSize = ftell(f);
    if (fileSize < 44) return WAV_ERR_NOT_WAV;
    if (fseek(f, 0, SEEK_SET) != 0) return WAV_ERR_READ;

    if (fread(b, 1, 12, f) != 12) return WAV_ERR_NOT_WAV;
    if (memcmp(b, "RIFF", 4) != 0 || memcmp(b + 8, "WAVE", 4) != 0) return WAV_ERR_NOT_WAV;

    int haveFmt = 0;
    long pos = 12;
    for (int guard = 0; guard < 64; guard++) {
        if (pos + 8 > fileSize) break;
        if (fseek(f, pos, SEEK_SET) != 0) return WAV_ERR_READ;
        if (fread(b, 1, 8, f) != 8) return WAV_ERR_READ;
        uint32_t csize = rd32(b + 4);
        long body = pos + 8;

        if (memcmp(b, "fmt ", 4) == 0) {
            if (csize < 16) return WAV_ERR_FORMAT;
            uint32_t n = csize > 40 ? 40 : csize;
            if (fread(b, 1, n, f) != n) return WAV_ERR_READ;
            wi->format = rd16(b);
            wi->channels = rd16(b + 2);
            wi->rate = rd32(b + 4);
            wi->blockAlign = rd16(b + 12);
            wi->bits = rd16(b + 14);
            if (wi->format == 0x11 && n >= 20) wi->spb = rd16(b + 18);
            if (wi->format == 0xFFFE) {
                if (n < 26) return WAV_ERR_FORMAT;
                wi->format = rd16(b + 24);
            }
            haveFmt = 1;
        } else if (memcmp(b, "fact", 4) == 0 && csize >= 4) {
            if (fread(b, 1, 4, f) != 4) return WAV_ERR_READ;
            wi->fact = rd32(b);
        } else if (memcmp(b, "data", 4) == 0) {
            if (!haveFmt) return WAV_ERR_FORMAT;
            uint32_t avail = (uint32_t)(fileSize - body);
            wi->dataOffset = (uint32_t)body;
            wi->dataSize = csize < avail ? csize : avail;
            break;
        }
        pos = body + (long)csize + (csize & 1);
    }

    if (!haveFmt || wi->dataOffset == 0) return WAV_ERR_NOT_WAV;
    if (wi->channels < 1 || wi->channels > 2) return WAV_ERR_FORMAT;
    if (wi->rate < 4000 || wi->rate > 192000) return WAV_ERR_FORMAT;

    if (wi->format == 0x11) {
        if (wi->bits != 4 || wi->blockAlign < 4 * wi->channels || wi->rate > 48000) return WAV_ERR_FORMAT;
        uint32_t spb = (uint32_t)(wi->blockAlign - 4 * wi->channels) * 2 / wi->channels + 1;
        if (!wi->spb || wi->spb > spb) wi->spb = spb;
        wi->decim = 1;
        if (wi->dataSize < 4u * wi->channels) return WAV_ERR_EMPTY;
        return WAV_OK;
    }
    int okFmt = (wi->format == 1 && (wi->bits == 8 || wi->bits == 16 || wi->bits == 24 || wi->bits == 32)) ||
                (wi->format == 3 && wi->bits == 32);
    if (!okFmt) return WAV_ERR_FORMAT;
    if (wi->blockAlign != wi->channels * (wi->bits / 8)) return WAV_ERR_FORMAT;

    wi->decim = 1;
    while (wi->rate / wi->decim > 48000) wi->decim *= 2;
    if (wi->dataSize / wi->blockAlign / wi->decim == 0) return WAV_ERR_EMPTY;
    return WAV_OK;
}

static uint32_t out_frames(const WavInfo *wi)
{
    if (wi->format == 0x11) {
        uint32_t full = wi->dataSize / wi->blockAlign, rest = wi->dataSize % wi->blockAlign;
        uint32_t n = full * wi->spb;
        if (rest >= 4u * wi->channels) n += 1 + (rest - 4u * wi->channels) * 2 / wi->channels;
        if (wi->fact && wi->fact < n) n = wi->fact;
        return n;
    }
    return wi->dataSize / wi->blockAlign / wi->decim;
}

static uint32_t load_adpcm(FILE *f, const WavInfo *wi, int16_t *dst, uint32_t frames)
{
    static uint8_t blk[4096];
    if (wi->blockAlign > sizeof(blk)) return 0;
    uint32_t written = 0, left = wi->dataSize;
    int ch = wi->channels;
    static int16_t tmp[2][8192];
    while (written < frames && left >= 4u * ch) {
        uint32_t want = left < wi->blockAlign ? left : wi->blockAlign;
        if (fread(blk, 1, want, f) != want) break;
        left -= want;
        ImaState st[2];
        uint32_t n[2] = { 0, 0 };
        for (int c = 0; c < ch; c++) {
            st[c].pred = (int16_t)rd16(blk + 4 * c);
            st[c].idx = blk[4 * c + 2] > 88 ? 88 : blk[4 * c + 2];
            tmp[c][n[c]++] = (int16_t)st[c].pred;
        }
        const uint8_t *q = blk + 4 * ch;
        uint32_t bytes = want - 4u * ch;
        if (ch == 1) {
            for (uint32_t i = 0; i < bytes; i++) {
                if (n[0] < wi->spb && n[0] < 8192) tmp[0][n[0]++] = ima_decode(&st[0], q[i] & 15);
                if (n[0] < wi->spb && n[0] < 8192) tmp[0][n[0]++] = ima_decode(&st[0], q[i] >> 4);
            }
        } else {
            for (uint32_t off = 0; off + 8 <= bytes; off += 8)
                for (int c = 0; c < 2; c++)
                    for (int k = 0; k < 4; k++) {
                        uint8_t by = q[off + c * 4 + k];
                        if (n[c] < wi->spb && n[c] < 8192) tmp[c][n[c]++] = ima_decode(&st[c], by & 15);
                        if (n[c] < wi->spb && n[c] < 8192) tmp[c][n[c]++] = ima_decode(&st[c], by >> 4);
                    }
        }
        uint32_t m = ch > 1 ? (n[0] < n[1] ? n[0] : n[1]) : n[0];
        for (uint32_t i = 0; i < m && written < frames; i++) dst[written++] = ch > 1 ? (int16_t)((tmp[0][i] + tmp[1][i]) / 2) : tmp[0][i];
    }
    return written;
}
static uint32_t out_bytes(uint32_t frames) { return (frames * 2u + 3u) & ~3u; }

WavResult wav_probe(const char *path, uint32_t *outBytes, uint32_t *outRate)
{
    FILE *f = fopen(path, "rb");
    if (!f) return WAV_ERR_OPEN;
    WavInfo wi;
    WavResult r = parse_header(f, &wi);
    fclose(f);
    if (r != WAV_OK) return r;
    if (outBytes) *outBytes = out_bytes(out_frames(&wi));
    if (outRate) *outRate = wi.rate / wi.decim;
    return WAV_OK;
}

static int32_t decode_one(const uint8_t *p, const WavInfo *wi)
{
    if (wi->format == 3) {
        union {
            uint32_t u;
            float f;
        } v;
        v.u = rd32(p);
        float x = v.f;
        if (!(x == x)) x = 0.0f;
        if (x > 1.0f) x = 1.0f;
        if (x < -1.0f) x = -1.0f;
        return (int32_t)(x * 32767.0f);
    }
    switch (wi->bits) {
    case 8: return ((int32_t)p[0] - 128) * 256;
    case 16: return (int16_t)rd16(p);
    case 24: return (int16_t)(p[1] | (p[2] << 8));
    default: return (int16_t)rd16(p + 2);
    }
}

WavResult wav_load(const char *path, uint32_t maxBytes, WavSample *out)
{
    memset(out, 0, sizeof(*out));
    FILE *f = fopen(path, "rb");
    if (!f) return WAV_ERR_OPEN;

    WavInfo wi;
    WavResult r = parse_header(f, &wi);
    if (r != WAV_OK) {
        fclose(f);
        return r;
    }

    uint32_t frames = out_frames(&wi);
    uint32_t bytes = out_bytes(frames);
    if (bytes > maxBytes) {
        fclose(f);
        return WAV_ERR_TOO_BIG;
    }

    int16_t *dst = (int16_t *)malloc(bytes);
    if (!dst) {
        fclose(f);
        return WAV_ERR_NOMEM;
    }
    memset(dst, 0, bytes);

    if (fseek(f, (long)wi.dataOffset, SEEK_SET) != 0) {
        free(dst);
        fclose(f);
        return WAV_ERR_READ;
    }
    if (wi.format == 0x11) {
        uint32_t w = load_adpcm(f, &wi, dst, frames);
        fclose(f);
        if (!w) {
            free(dst);
            return WAV_ERR_EMPTY;
        }
        out->data = dst;
        out->bytes = out_bytes(w);
        out->frames = w;
        out->rate = wi.rate;
        return WAV_OK;
    }

    enum { BUF = 4096 };
    static uint8_t buf[BUF];
    uint32_t groupBytes = (uint32_t)wi.blockAlign * wi.decim;
    uint32_t perRead = (BUF / groupBytes) * groupBytes;
    if (perRead == 0) {
        free(dst);
        fclose(f);
        return WAV_ERR_FORMAT;
    }

    uint32_t written = 0;
    uint32_t remaining = frames * groupBytes;
    int32_t div = (int32_t)(wi.channels * wi.decim);
    int bps = wi.bits / 8;

    while (remaining > 0 && written < frames) {
        uint32_t want = remaining < perRead ? remaining : perRead;
        size_t got = fread(buf, 1, want, f);
        got -= got % groupBytes;
        if (got == 0) break;
        for (size_t off = 0; off < got; off += groupBytes) {
            int32_t acc = 0;
            const uint8_t *g = buf + off;
            for (uint32_t d = 0; d < wi.decim; d++)
                for (int c = 0; c < wi.channels; c++) acc += decode_one(g + d * wi.blockAlign + c * bps, &wi);
            acc /= div;
            if (acc > 32767) acc = 32767;
            if (acc < -32768) acc = -32768;
            dst[written++] = (int16_t)acc;
        }
        remaining -= (uint32_t)got;
    }
    fclose(f);

    if (written == 0) {
        free(dst);
        return WAV_ERR_EMPTY;
    }
    out->data = dst;
    out->bytes = out_bytes(written);
    out->frames = written;
    out->rate = wi.rate / wi.decim;
    return WAV_OK;
}
