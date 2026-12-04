#include "qr.h"
#include <string.h>

static const uint8_t k_data[7] = { 0, 16, 28, 44, 32, 43, 27 };
static const uint8_t k_blocks[7] = { 0, 1, 1, 1, 2, 2, 4 };
static const uint8_t k_ec[7] = { 0, 10, 16, 26, 18, 24, 16 };
static const uint8_t k_align[7] = { 0, 0, 18, 22, 26, 30, 34 };

static uint8_t gf_mul(uint8_t a, uint8_t b)
{
    int r = 0;
    for (int i = 7; i >= 0; i--) {
        r = (r << 1) ^ ((r >> 7) * 0x11D);
        r ^= ((b >> i) & 1) * a;
    }
    return (uint8_t)r;
}

static void rs_ec(const uint8_t *data, int n, int ecn, uint8_t *out)
{
    uint8_t gen[32];
    memset(gen, 0, sizeof(gen));
    gen[ecn - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < ecn; i++) {
        for (int j = 0; j < ecn; j++) {
            gen[j] = gf_mul(gen[j], root);
            if (j + 1 < ecn) gen[j] ^= gen[j + 1];
        }
        root = gf_mul(root, 0x02);
    }
    memset(out, 0, (size_t)ecn);
    for (int i = 0; i < n; i++) {
        uint8_t f = data[i] ^ out[0];
        memmove(out, out + 1, (size_t)(ecn - 1));
        out[ecn - 1] = 0;
        for (int j = 0; j < ecn; j++) out[j] ^= gf_mul(gen[j], f);
    }
}

static void set(QrCode *q, int x, int y, int dark, int fn) { q->m[y][x] = (uint8_t)((dark ? 1 : 0) | (fn ? 2 : 0)); }

static void finder(QrCode *q, int cx, int cy)
{
    for (int dy = -4; dy <= 4; dy++)
        for (int dx = -4; dx <= 4; dx++) {
            int x = cx + dx, y = cy + dy;
            if (x < 0 || y < 0 || x >= q->size || y >= q->size) continue;
            int d = dx < 0 ? -dx : dx, e = dy < 0 ? -dy : dy, m = d > e ? d : e;
            set(q, x, y, m != 2 && m != 4, 1);
        }
}

static void format_bits(QrCode *q, int mask)
{
    int data = (0 << 3) | mask;
    int rem = data;
    for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = ((data << 10) | rem) ^ 0x5412;
    int n = q->size;
    for (int i = 0; i <= 5; i++) set(q, 8, i, (bits >> i) & 1, 1);
    set(q, 8, 7, (bits >> 6) & 1, 1);
    set(q, 8, 8, (bits >> 7) & 1, 1);
    set(q, 7, 8, (bits >> 8) & 1, 1);
    for (int i = 9; i < 15; i++) set(q, 14 - i, 8, (bits >> i) & 1, 1);
    for (int i = 0; i < 8; i++) set(q, n - 1 - i, 8, (bits >> i) & 1, 1);
    for (int i = 8; i < 15; i++) set(q, 8, n - 15 + i, (bits >> i) & 1, 1);
    set(q, 8, n - 8, 1, 1);
}

static int mask_bit(int mask, int x, int y)
{
    switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

static int penalty(const QrCode *q)
{
    int n = q->size, p = 0, dark = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int a = 0; a < n; a++) {
            int run = 1;
            for (int b = 1; b <= n; b++) {
                int same = b < n && ((pass ? q->m[b][a] : q->m[a][b]) & 1) == ((pass ? q->m[b - 1][a] : q->m[a][b - 1]) & 1);
                if (same) run++;
                else {
                    if (run >= 5) p += run - 2;
                    run = 1;
                }
            }
        }
    for (int y = 0; y + 1 < n; y++)
        for (int x = 0; x + 1 < n; x++) {
            int c = q->m[y][x] & 1;
            if ((q->m[y][x + 1] & 1) == c && (q->m[y + 1][x] & 1) == c && (q->m[y + 1][x + 1] & 1) == c) p += 3;
        }
    static const uint8_t pat[11] = { 1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0 };
    for (int pass = 0; pass < 2; pass++)
        for (int a = 0; a < n; a++)
            for (int b = 0; b + 11 <= n; b++) {
                int f = 1, r = 1;
                for (int k = 0; k < 11; k++) {
                    int v = (pass ? q->m[b + k][a] : q->m[a][b + k]) & 1;
                    if (v != pat[k]) f = 0;
                    if (v != pat[10 - k]) r = 0;
                }
                p += (f + r) * 40;
            }
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) dark += q->m[y][x] & 1;
    int pct = dark * 100 / (n * n), k = (pct > 50 ? pct - 50 : 50 - pct) / 5;
    return p + k * 10;
}

int qr_encode(QrCode *q, const char *text)
{
    int len = (int)strlen(text), ver = 0;
    for (int v = 1; v <= 6; v++)
        if (k_data[v] * k_blocks[v] - 2 >= len) {
            ver = v;
            break;
        }
    if (!ver) return 0;
    int nData = k_data[ver] * k_blocks[ver], nb = k_blocks[ver], ecn = k_ec[ver];

    uint8_t data[120];
    memset(data, 0, sizeof(data));
    int bit = 0;
#define PUT(v, n)                                                                                                                          \
    do {                                                                                                                                   \
        for (int _i = (n) - 1; _i >= 0; _i--) {                                                                                            \
            if (((v) >> _i) & 1) data[bit >> 3] |= (uint8_t)(0x80 >> (bit & 7));                                                           \
            bit++;                                                                                                                         \
        }                                                                                                                                  \
    } while (0)
    PUT(4, 4);
    PUT(len, 8);
    for (int i = 0; i < len; i++) PUT((uint8_t)text[i], 8);
    int term = nData * 8 - bit;
    if (term > 4) term = 4;
    bit += term;
    bit = (bit + 7) & ~7;
    for (int i = bit / 8, k = 0; i < nData; i++, k++) data[i] = (k & 1) ? 0x11 : 0xEC;
#undef PUT

    uint8_t ec[4][32], all[200];
    for (int b = 0; b < nb; b++) rs_ec(data + b * k_data[ver], k_data[ver], ecn, ec[b]);
    int n = 0;
    for (int i = 0; i < k_data[ver]; i++)
        for (int b = 0; b < nb; b++) all[n++] = data[b * k_data[ver] + i];
    for (int i = 0; i < ecn; i++)
        for (int b = 0; b < nb; b++) all[n++] = ec[b][i];

    memset(q, 0, sizeof(*q));
    q->size = 17 + 4 * ver;
    int sz = q->size;
    finder(q, 3, 3);
    finder(q, sz - 4, 3);
    finder(q, 3, sz - 4);
    for (int i = 8; i < sz - 8; i++) {
        set(q, i, 6, i % 2 == 0, 1);
        set(q, 6, i, i % 2 == 0, 1);
    }
    if (ver >= 2) {
        int c = k_align[ver];
        for (int dy = -2; dy <= 2; dy++)
            for (int dx = -2; dx <= 2; dx++) {
                int d = dx < 0 ? -dx : dx, e = dy < 0 ? -dy : dy, m = d > e ? d : e;
                set(q, c + dx, c + dy, m != 1, 1);
            }
    }
    format_bits(q, 0);

    int i = 0, total = n * 8;
    for (int right = sz - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < sz; vert++)
            for (int j = 0; j < 2; j++) {
                int x = right - j;
                int up = ((right + 1) & 2) == 0;
                int y = up ? sz - 1 - vert : vert;
                if (q->m[y][x] & 2) continue;
                int v = i < total ? (all[i >> 3] >> (7 - (i & 7))) & 1 : 0;
                q->m[y][x] = (uint8_t)v;
                i++;
            }
    }

    QrCode best;
    int bestP = -1;
    for (int mask = 0; mask < 8; mask++) {
        QrCode t = *q;
        for (int y = 0; y < sz; y++)
            for (int x = 0; x < sz; x++)
                if (!(t.m[y][x] & 2) && mask_bit(mask, x, y)) t.m[y][x] ^= 1;
        format_bits(&t, mask);
        int p = penalty(&t);
        if (bestP < 0 || p < bestP) {
            bestP = p;
            best = t;
        }
    }
    *q = best;
    return 1;
}

int qr_dark(const QrCode *q, int x, int y)
{
    if (x < 0 || y < 0 || x >= q->size || y >= q->size) return 0;
    return q->m[y][x] & 1;
}
