/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* A QR code from bytes: versions 1 to 13, error correction L, 425 bytes at most (ISO/IEC 18004). (tests/qr_test.c) */
#define QR_MAX 69                        /* version 13's modules a side */
static uint8_t qr_m[QR_MAX][QR_MAX];     /* bit 0: dark; bit 1: a fixed pattern, no data here */
static int32_t qr_n;

static uint8_t gf_mul(uint8_t a, uint8_t b)
{
    uint32_t r = 0, x = a, i;
    for (i = 0; i < 8u; i++, x <<= 1) {
        if (x & 0x100u)
            x ^= 0x11Du;
        if (b >> i & 1u)
            r ^= x;
    }
    return (uint8_t)r;
}
static void qr_set(int32_t x, int32_t y, int dark)
{
    if (x >= 0 && y >= 0 && x < qr_n && y < qr_n)
        qr_m[y][x] = (uint8_t)(2u | (dark != 0));
}
static int32_t qr_abs(int32_t v) { return v < 0 ? -v : v; }
static void qr_square(int32_t cx, int32_t cy, int32_t r, int32_t light)   /* rings round a middle; light: the light ring */
{
    int32_t x, y;
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++) {
            int32_t d = qr_abs(x) > qr_abs(y) ? qr_abs(x) : qr_abs(y);
            qr_set(cx + x, cy + y, d != light && d != 4);
        }
}
static int qr_make(const uint8_t *s, uint32_t n)   /* 1: made, 0: too long */
{
    static const uint16_t RAW[] = {26, 44, 70, 100, 134, 172, 196, 242, 292, 346, 404, 466, 532};
    static const uint8_t EC[] = {7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26}, BL[] = {1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4};
    static uint8_t cw[532];
    uint8_t gen[30], rem[30];
    uint32_t v, data, ec, bl, i, k, b, at, bit, lenb, shortn, longs;
    int32_t x, y, c, up;
    for (v = 0; v < 13u; v++) {
        data = RAW[v] - (uint32_t)EC[v] * BL[v];
        if (n + (v < 9u ? 2u : 3u) <= data)
            break;
    }
    if (v == 13u)
        return 0;
    ec = EC[v];
    bl = BL[v];
    data = RAW[v] - ec * bl;
    lenb = v < 9u ? 8u : 16u;
    qr_n = 21 + 4 * (int32_t)v;
    memset(qr_m, 0, sizeof qr_m);
    /* ---- the data: byte mode, its length, the bytes, the end, the padding */
    {
        static uint8_t d[430];
        memset(d, 0, sizeof d);
#define PUTB(val, cnt) for (i = (cnt); i-- > 0u; bit++) d[bit >> 3] |= (uint8_t)(((uint32_t)(val) >> i & 1u) << (7u - (bit & 7u)))
        bit = 0;
        PUTB(4u, 4u);
        PUTB(n, lenb);
        for (k = 0; k < n; k++)
            PUTB(s[k], 8u);
        for (k = (bit + 4u + 7u) / 8u, b = 0; k < data; k++, b ^= 1u)
            d[k] = b ? 0x11u : 0xECu;
#undef PUTB
        /* ---- the error correction a block, and all of it interleaved */
        memset(gen, 0, sizeof gen);
        gen[ec - 1u] = 1;
        for (i = 0, k = 1; i < ec; i++) {
            for (b = 0; b < ec; b++) {
                gen[b] = gf_mul(gen[b], (uint8_t)k);
                if (b + 1u < ec)
                    gen[b] ^= gen[b + 1u];
            }
            k = gf_mul((uint8_t)k, 2);
        }
        shortn = data / bl;
        longs = data % bl;               /* the last ones have one more */
        for (b = 0, at = 0; b < bl; b++) {
            uint32_t m = shortn + (b >= bl - longs);
            memset(rem, 0, sizeof rem);
            for (i = 0; i < m; i++) {
                uint8_t f = d[at + i] ^ rem[0];
                for (k = 0; k + 1u < ec; k++)
                    rem[k] = rem[k + 1u];
                rem[ec - 1u] = 0;
                for (k = 0; k < ec; k++)
                    rem[k] ^= gf_mul(gen[k], f);
                cw[i < shortn ? i * bl + b : shortn * bl + b - (bl - longs)] = d[at + i];
            }
            for (k = 0; k < ec; k++)
                cw[data + k * bl + b] = rem[k];
            at += m;
        }
    }
    /* ---- the fixed patterns */
    for (i = 0; i < (uint32_t)qr_n; i++) {
        qr_set(6, (int32_t)i, !(i & 1u));
        qr_set((int32_t)i, 6, !(i & 1u));
    }
    qr_square(3, 3, 4, 2);
    qr_square(qr_n - 4, 3, 4, 2);
    qr_square(3, qr_n - 4, 4, 2);
    if (v) {
        int32_t pos[3] = {6, v < 6u ? qr_n - 7 : 22 + 2 * ((int32_t)v - 6), qr_n - 7}, np = v < 6u ? 2 : 3, j;
        for (x = 0; x < np; x++)
            for (j = 0; j < np; j++)
                if (!((!x && !j) || (!x && j == np - 1) || (x == np - 1 && !j)))
                    qr_square(pos[x], pos[j], 2, 1);
    }
    for (i = 0; i < 9u; i++) {           /* the format's place, kept free */
        if (!(qr_m[8][i] & 2u))
            qr_set((int32_t)i, 8, 0);
        if (!(qr_m[i][8] & 2u))
            qr_set(8, (int32_t)i, 0);
        if (i < 8u) {
            qr_set(qr_n - 1 - (int32_t)i, 8, 0);
            qr_set(8, qr_n - 1 - (int32_t)i, 0);
        }
    }
    if (v >= 6u) {                       /* the version, 18 bits twice */
        uint32_t r = v + 1u, bits;
        for (i = 0; i < 12u; i++)
            r = r << 1 ^ (r >> 11) * 0x1F25u;
        bits = (v + 1u) << 12 | r;
        for (i = 0; i < 18u; i++) {
            qr_set(qr_n - 11 + (int32_t)(i % 3u), (int32_t)(i / 3u), bits >> i & 1u);
            qr_set((int32_t)(i / 3u), qr_n - 11 + (int32_t)(i % 3u), bits >> i & 1u);
        }
    }
    /* ---- the codewords, up and down in pairs of columns, with mask 0 */
    bit = 0;
    for (x = qr_n - 1, up = 1; x > 0; x -= 2, up = !up) {
        if (x == 6)
            x = 5;
        for (k = 0; k < (uint32_t)qr_n; k++)
            for (c = x; c >= x - 1; c--) {
                y = up ? qr_n - 1 - (int32_t)k : (int32_t)k;
                if (qr_m[y][c] & 2u)
                    continue;
                i = bit < 8u * RAW[v] ? cw[bit >> 3] >> (7u - (bit & 7u)) & 1u : 0u;
                bit++;
                qr_m[y][c] = (uint8_t)(i ^ (((uint32_t)(y + c) & 1u) == 0u));
            }
    }
    {   /* the format: L, mask 0 */
        const uint32_t f = 0x77C4u;
        for (i = 0; i < 15u; i++) {
            int on = f >> i & 1u;
            int32_t p = (int32_t)i;
            if (p < 6)
                qr_set(8, p, on);
            else if (p < 8)
                qr_set(8, p + 1, on);
            else if (p == 8)
                qr_set(7, 8, on);
            else
                qr_set(14 - p, 8, on);
            if (p < 8)
                qr_set(qr_n - 1 - p, 8, on);
            else
                qr_set(8, qr_n - 15 + p, on);
        }
        qr_set(8, qr_n - 8, 1);
    }
    return 1;
}
