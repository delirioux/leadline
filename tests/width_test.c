/* SPDX-License-Identifier: GPL-3.0-only */
/* How wide a network is, from its beacon's HT operation element (802.11-2020 9.4.2.56). */
#include <stdio.h>
#include <string.h>
#include "wifi_nets.h"
#include "wifi_nets.c"
static int width(int ht, int b1, uint32_t l, uint32_t cut)
{
    uint8_t f[120] = {0x80};
    uint32_t n = 36;
    struct wn_ap a;
    f[n++] = 0; f[n++] = 1; f[n++] = 'x';
    f[n++] = 3; f[n++] = 1; f[n++] = 6;
    if (ht) { f[n++] = 61; f[n++] = (uint8_t)l; f[n] = 6; if (l > 1) f[n + 1] = (uint8_t)b1; n += l; }
    return wn_parse_beacon(f, n - cut, 6, -50, &a) && a.ch == 6 ? a.wide : 99;
}
#define OK(x) do { if (!(x)) { printf("FAIL %s\n", #x); return 1; } } while (0)
int main(void)
{
    OK(width(0, 0, 0, 0) == 0);          /* 802.11b/g: none */
    OK(width(1, 0, 22, 0) == 0);
    OK(width(1, 5, 22, 0) == 1);         /* above */
    OK(width(1, 7, 22, 0) == -1);        /* below */
    OK(width(1, 1, 22, 0) == 0);         /* a second channel named, 20 MHz in use */
    OK(width(1, 6, 22, 0) == 0);         /* reserved */
    OK(width(1, 0, 1, 0) == 0);          /* too short */
    OK(width(1, 5, 22, 3) == 0);         /* cut off: not read */
    printf("width_test: ok\n");
    return 0;
}
