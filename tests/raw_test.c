/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* app/raw.c with fm1-base's (patched) IP layer: what is sent, what comes back, and damaged packets */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "wifi_ip.c"
static struct { struct wifi_ip ip; } wl;
static uint8_t frame[2048];
static uint32_t sent;
static uint8_t *own_frame(void) { return frame; }
static void wl_send(uint32_t n) { sent = n; }
#include "raw.c"
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void rnd(uint8_t *o, uint8_t n) { memset(o, 1, n); }
static struct raw got;
static uint32_t from, calls;
static void rx(void *c, int64_t t, uint32_t src, uint8_t proto, const uint8_t *p, uint32_t n)
{
    (void)c, (void)t;
    from = src;
    calls++;
    raw_read(proto, p, n, &got);
}
static const uint32_t ME = 0xC0A80120u, FAR = 0xC0A80115u;
static uint32_t in(uint8_t *f, uint32_t src, uint32_t dst, uint32_t proto, const uint8_t *p, uint32_t n)   /* a frame from the access point */
{
    memset(f, 0, 32 + 20 + n);
    f[0] = 8;
    f[1] = 2;
    memcpy(f + 4, wl.ip.mac, 6);
    memcpy(f + 24, "\xAA\xAA\x03\0\0\0\x08\0", 8);
    f[32] = 0x45;
    be16(f + 34, 20 + n);
    f[40] = 64;
    f[41] = (uint8_t)proto;
    be32(f + 44, src);
    be32(f + 48, dst);
    memcpy(f + 52, p, n);
    return 52 + n;
}
static void give(const uint8_t *f, uint32_t n)
{
    uint8_t *b = malloc(n ? n : 1), o[256];
    uint32_t l = 0;
    memcpy(b, f, n);
    memset(&got, 0, sizeof got);
    if (wifi_ip_early_filter(&wl.ip, b, n))
        (void)wifi_ip_rx_frame(&wl.ip, b, n, 0, o, &l);
    free(b);
}
int main(void)
{
    static const uint8_t me[6] = {2, 0, 0, 0, 0, 9}, ap[6] = {2, 0, 0, 0, 0, 1}, fm[6] = {2, 0, 0, 0, 0, 7};
    uint8_t p[128], f[256], q[64];
    uint32_t n, i, k;
    wifi_ip_init(&wl.ip, me, ap, rnd);
    n = icmp_echo(p, 7, 3);
    OK(!raw_send(FAR, 1, 64, p, n));                     /* no address yet */
    wl.ip.ip = ME;
    wifi_ip_arp_learn(&wl.ip, FAR, fm);
    OK(raw_send(FAR, 1, 5, p, n) && sent == 32 + 20 + 32 && frame[40] == 5 && frame[41] == 1 && !memcmp(frame + 16, fm, 6));
    OK(ck_end(ck_add(0, frame + 32, 20)) == 0 && ck_end(ck_add(0, frame + 52, 32)) == 0);   /* both sums hold */
    p[0] = 0;
    n = in(f, FAR, ME, 1, p, 32);
    give(f, n);
    OK(!calls);                                          /* nobody asked: dropped as before */
    wl.ip.raw_rx = rx;
    give(f, n);
    OK(calls == 1 && from == FAR && got.what == RAW_ECHO && got.id == 7 && got.seq == 3);
    memset(q, 0, 8);                                     /* a router: time exceeded, our packet's head in it */
    q[0] = 11;
    memcpy(q + 8, frame + 32, 28);
    n = in(f, 0x0A000001u, ME, 1, q, 36);
    give(f, n);
    OK(got.what == RAW_HOP && from == 0x0A000001u && got.id == 7 && got.seq == 3);
    n = tcp_head(p, ME, FAR, 40001, 443, 99, TCP_SYN);
    OK(raw_send(FAR, 6, 64, p, n) && sent == 32 + 40);
    be32(q, ME), be32(q + 4, FAR), be16(q + 8, 6), be16(q + 10, 20);
    OK(ck_end(ck_add(ck_add(0, q, 12), frame + 52, 20)) == 0);
    tcp_head(p, FAR, ME, 443, 40001, 5, TCP_SYN | TCP_ACK);
    be32(p + 8, 100);
    n = in(f, FAR, ME, 6, p, 20);
    give(f, n);
    OK(got.what == RAW_OPEN && got.port == 443 && got.id == 40001 && got.seq == 100);
    f[52 + 13] = TCP_RST | TCP_ACK;
    give(f, n);
    OK(got.what == RAW_CLOSED);
    be32(f + 48, FAR);                                   /* to another: not ours */
    k = calls;
    give(f, n);
    OK(calls == k);
    for (i = 0; i < 60000; i++) {                        /* cut short and damaged: nothing read past the end (-fsanitize) */
        uint8_t g[256];
        uint32_t m = i & 1 ? in(g, FAR, ME, 1, q, 36) : in(g, FAR, ME, 6, p, 20), c = (uint32_t)rand() % (m + 1);
        for (k = (uint32_t)rand() % 4; k && c; k--)
            g[(uint32_t)rand() % c] = (uint8_t)rand();
        give(g, c);
    }
    puts("  ok raw");
    return 0;
}
