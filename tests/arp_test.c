/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* app/arp.c against fm1-base's IP layer: cc -Ibase/wifi -Iapp tests/arp_test.c && ./a.out */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "wifi_ip.c"
static struct { struct wifi_ip ip; } wl;
static uint8_t frame[2048];
static uint32_t sent;
static uint8_t *own_frame(void) { return frame; }
static void wl_send(uint32_t n) { sent = n; }
#include "arp.c"
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void rnd(uint8_t *o, uint8_t n) { memset(o, 1, n); }
static uint32_t h_n, h_ip;
static void heard(uint32_t ip, const uint8_t *m) { h_n++; h_ip = ip; (void)m; }
static void answer(uint32_t gw, const uint8_t *gm)   /* the gateway's ARP reply, as a frame from the access point */
{
    uint8_t f[80], out[256];
    uint32_t n = 0;
    memset(f, 0, sizeof f);
    f[0] = 0x08;
    f[1] = 0x02;
    memcpy(f + 24, "\xAA\xAA\x03\0\0\0\x08\x06\0\1\x08\0\6\4\0\2", 16);
    memcpy(f + 40, gm, 6);
    wip_write_u32_be(f + 46, gw);
    memcpy(f + 50, wl.ip.mac, 6);
    wip_write_u32_be(f + 56, wl.ip.ip);
    (void)wifi_ip_rx_frame(&wl.ip, f, 60, 0, out, &n);
}
int main(void)
{
    static const uint8_t me[6] = {2, 0, 0, 0, 0, 9}, ap[6] = {2, 0, 0, 0, 0, 1}, gm[6] = {2, 0, 0, 0, 0, 7};
    const uint32_t gw = 0xC0A80101u;
    uint8_t m[6];
    wifi_ip_init(&wl.ip, me, ap, rnd);
    OK(!arp_ask(0, gw));                                    /* no address of our own yet */
    wl.ip.ip = 0xC0A80120u;
    OK(arp_ask(0, gw) && sent == 24u + 8u + 28u);
    OK(frame[16] == 0xFF && frame[30] == 8 && frame[31] == 6 && frame[39] == 1);   /* to all, ARP, a request */
    OK(wip_read_u32_be(frame + 32 + 24) == gw && !memcmp(frame + 40, me, 6));
    OK(!arp_answered(0, gw));
    answer(gw, gm);
    OK(arp_answered(0, gw));
    OK(arp_ask(0, gw) && !memcmp(frame + 16, gm, 6));       /* known: straight to it */
    OK(!arp_answered(0, gw));
    arp_give_up(0, gw);                                     /* lost: the way out is still known, the next goes to all */
    OK(arp_lookup(&wl.ip, gw, m) && !memcmp(m, gm, 6));
    OK(arp_ask(0, gw) && frame[16] == 0xFF);
    answer(gw, gm);
    OK(arp_answered(0, gw));
    OK(arp_ask(0, gw) && !memcmp(frame + 16, gm, 6));
    answer(gw, gm);                                      /* a sweep: its answers taken out, the gateway stays */
    answer(0xC0A80115u, me);
    arp_harvest(gw, 0, heard);
    OK(h_n == 2 && arp_lookup(&wl.ip, gw, m) && !arp_lookup(&wl.ip, 0xC0A80115u, m));
    arp_send(0xC0A80116u, 0);
    OK(frame[16] == 0xFF && wip_read_u32_be(frame + 56) == 0xC0A80116u);
    arp_way(0xC0A80115u, ap);
    OK(arp_lookup(&wl.ip, 0xC0A80115u, m) && !memcmp(m, ap, 6));
    puts("  ok arp");
    return 0;
}
