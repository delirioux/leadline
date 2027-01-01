/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* What a network says of itself in its beacon (802.11-2020 9.4.2): how it is locked, its Wi-Fi generation, how busy its
 * channel is. Every length is checked: anyone can send a beacon. (tests/beacon_test.c) */
enum { SC_WEP = 1, SC_WPA = 2, SC_WPA2 = 4, SC_WPA3 = 8, SC_ENT = 16, SC_OWE = 32 };   /* ENT: a login for each person (802.1X) */
struct beacon {
    uint8_t ok, sec, gen, wps, load, util;   /* gen: 0 b/g, 4 n, 6 ax, 7 be; load: the next two were said */
    uint16_t stations;
    char cc[3];
};
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t bc_rsn(const uint8_t *p, uint32_t n)   /* an RSN element's key managements */
{
    uint32_t o = 6, c, s = 0;
    if (n < 8u)
        return 0;
    c = le16(p + o);                     /* the pairwise ciphers, skipped */
    if (c > 16u || o + 2u + 4u * c + 2u > n)
        return 0;
    o += 2u + 4u * c;
    c = le16(p + o);
    for (o += 2; c && o + 4u <= n; c--, o += 4u) {
        uint32_t k = p[o + 3u];
        if (p[o] || p[o + 1u] != 0x0Fu || p[o + 2u] != 0xACu)
            continue;
        s |= k == 2u || k == 4u || k == 6u ? SC_WPA2 : k == 8u || k == 9u || k == 24u || k == 25u ? SC_WPA3 :
             k == 1u || k == 3u || k == 5u || (k >= 11u && k <= 13u) ? SC_ENT : k == 18u ? SC_OWE : 0;
    }
    return s;
}
static void beacon_read(const uint8_t *f, uint32_t n, struct beacon *b)
{
    uint32_t i = 36, rsn = 0;
    memset(b, 0, sizeof *b);
    if (n < 36u || (f[0] != 0x80u && f[0] != 0x50u))
        return;
    b->ok = 1;
    for (; i + 2u <= n && i + 2u + f[i + 1u] <= n; i += 2u + f[i + 1u]) {
        const uint8_t *p = f + i + 2u;
        uint32_t id = f[i], l = f[i + 1u];
        if (id == 48u) {
            rsn = 1;
            b->sec |= (uint8_t)bc_rsn(p, l);
        } else if (id == 7u && l >= 3u && p[0] >= 'A' && p[0] <= 'Z' && p[1] >= 'A' && p[1] <= 'Z') {
            b->cc[0] = (char)p[0];
            b->cc[1] = (char)p[1];
        } else if (id == 11u && l >= 5u) {
            b->load = 1;
            b->stations = (uint16_t)le16(p);
            b->util = p[2];
        } else if (id == 45u && b->gen < 4u)
            b->gen = 4;
        else if (id == 255u && l && p[0] == 35u && b->gen < 6u)
            b->gen = 6;
        else if (id == 255u && l && p[0] == 108u)
            b->gen = 7;
        else if (id == 221u && l >= 4u && !p[0] && p[1] == 0x50u && p[2] == 0xF2u) {
            if (p[3] == 1u) {
                rsn = 1;
                b->sec |= SC_WPA;
            } else if (p[3] == 4u)
                b->wps = 1;
        }
    }
    if (!rsn && (f[34] & 0x10u))         /* locked, and not by any of these */
        b->sec = SC_WEP;
}
static const char *sec_text(uint32_t s)
{
    return s & SC_ENT ? s & (SC_WPA2 | SC_WPA3) ? "WPA2, login or password" : "company login" :
           (s & SC_WPA2) && (s & SC_WPA3) ? "WPA2 and WPA3" : s & SC_WPA3 ? "WPA3" : s & SC_WPA2 ? s & SC_WPA ? "WPA and WPA2" : "WPA2" :
           s & SC_WPA ? "old WPA, weak" : s & SC_WEP ? "WEP, broken" : s & SC_OWE ? "open, encrypted" : "open";
}
