/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "beacon.c"
static uint8_t f[300];
static uint32_t n;
static void head(int priv) { memset(f, 0, sizeof f); f[0] = 0x80; f[34] = priv ? 0x11 : 1; n = 36; }
static void el(uint32_t id, const char *p, uint32_t l) { f[n++] = (uint8_t)id; f[n++] = (uint8_t)l; memcpy(f + n, p, l); n += l; }
static struct beacon b;
static int is(const char *s) { beacon_read(f, n, &b); return b.ok && !strcmp(sec_text(b.sec), s); }
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
#define RSN(c, a) "\1\0\0\x0F\xAC\4\1\0\0\x0F\xAC\4" c a
int main(void)
{
    uint32_t i, k;
    head(0); OK(is("open"));
    head(1); OK(is("WEP, broken"));
    head(1); el(48, RSN("\1\0", "\0\x0F\xAC\2\0\0"), 20); OK(is("WPA2"));
    head(1); el(48, RSN("\1\0", "\0\x0F\xAC\10\0\0"), 20); OK(is("WPA3"));
    head(1); el(48, RSN("\2\0", "\0\x0F\xAC\2\0\x0F\xAC\10\0\0"), 24); OK(is("WPA2 and WPA3"));
    head(1); el(48, RSN("\1\0", "\0\x0F\xAC\1\0\0"), 20); OK(is("company login"));
    head(0); el(48, RSN("\1\0", "\0\x0F\xAC\x12\0\0"), 20); OK(is("open, encrypted"));
    head(1); el(221, "\0\x50\xF2\1\1\0", 6); OK(is("old WPA, weak"));
    head(1); el(11, "\x0C\0\x80\0\0", 5); el(7, "NL \1\x0D\x14", 6); el(45, "abc", 3); el(255, "\x23zz", 3); el(221, "\0\x50\xF2\4", 4);
    beacon_read(f, n, &b);
    OK(b.load && b.stations == 12 && b.util == 128 && !strcmp(b.cc, "NL") && b.gen == 6 && b.wps);
    srand(1);
    for (i = 0; i < 200000u; i++) {      /* rubbish, in a block of exactly its size */
        uint32_t l = (uint32_t)rand() % 120u;
        uint8_t *q = malloc(l ? l : 1);
        for (k = 0; k < l; k++)
            q[k] = k == 0 ? 0x80 : k >= 36u && rand() % 3 ? (uint8_t)(rand() % 2 ? 48 : rand() % 30) : (uint8_t)rand();
        beacon_read(q, l, &b);
        free(q);
    }
    printf("beacon_test: ok\n");
    return 0;
}
