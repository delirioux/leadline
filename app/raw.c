/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* ICMP and TCP packets of our own: an echo, the first packet of a connection, and what comes back (the base's raw_rx,
 * patches/fm1-base.patch). An open port's answer is reset at once; the one connection
 * made is the login page's check (check.c). (tests/raw_test.c) */
static void be16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void be32(uint8_t *p, uint32_t v) { be16(p, v >> 16); be16(p + 2, v & 0xFFFFu); }
static uint32_t get16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t get32(const uint8_t *p) { return get16(p) << 16 | get16(p + 2); }
static uint32_t ck_add(uint32_t s, const uint8_t *p, uint32_t n)
{
    for (; n > 1u; n -= 2u, p += 2)
        s += get16(p);
    return n ? s + ((uint32_t)p[0] << 8) : s;
}
static uint32_t ck_end(uint32_t s)
{
    while (s >> 16)
        s = (s & 0xFFFFu) + (s >> 16);
    return ~s & 0xFFFFu;
}
static uint32_t icmp_echo(uint8_t *b, uint32_t id, uint32_t seq)   /* -> 32 bytes */
{
    uint32_t i;
    memset(b, 0, 8);
    b[0] = 8;
    be16(b + 4, id);
    be16(b + 6, seq);
    for (i = 8; i < 32u; i++)
        b[i] = (uint8_t)i;
    be16(b + 2, ck_end(ck_add(0, b, 32)));
    return 32;
}
#define TCP_RST 4u
#define TCP_SYN 2u
#define TCP_ACK 16u
#define TCP_PSH 8u
static uint32_t tcp_seg(uint8_t *b, uint32_t me, uint32_t to, uint32_t sport, uint32_t dport, uint32_t seq, uint32_t ack, uint32_t flags,
                        const uint8_t *d, uint32_t n)   /* -> 20 + n */
{
    uint8_t ps[12];
    memset(b, 0, 20);
    be32(b + 8, ack);
    if (n)
        memcpy(b + 20, d, n);
    be16(b, sport);
    be16(b + 2, dport);
    be32(b + 4, seq);
    b[12] = 5u << 4;
    b[13] = (uint8_t)flags;
    be16(b + 14, 1024);
    be32(ps, me);
    be32(ps + 4, to);
    be16(ps + 8, 6);
    be16(ps + 10, 20u + n);
    be16(b + 16, ck_end(ck_add(ck_add(0, ps, 12), b, 20u + n)));
    return 20u + n;
}
static uint32_t tcp_head(uint8_t *b, uint32_t me, uint32_t to, uint32_t sport, uint32_t dport, uint32_t seq, uint32_t flags)   /* -> 20 */
{
    return tcp_seg(b, me, to, sport, dport, seq, 0, flags, 0, 0);
}
/* what came back */
enum { RAW_NONE, RAW_ECHO, RAW_HOP, RAW_STOP, RAW_OPEN, RAW_CLOSED };   /* HOP: a router let it die; STOP: unreachable */
struct raw { uint32_t what, id, seq, port; };   /* id, seq: the echo's; port, id: the far port and ours */
static void raw_read(uint8_t proto, const uint8_t *p, uint32_t n, struct raw *r)
{
    memset(r, 0, sizeof *r);
    if (proto == 1u && n >= 8u) {
        if (p[0] == 0u) {
            r->what = RAW_ECHO;
            r->id = get16(p + 4);
            r->seq = get16(p + 6);
        } else if ((p[0] == 11u || p[0] == 3u) && n >= 8u + 20u) {   /* our own packet's head comes with it */
            uint32_t h = (p[8] & 15u) * 4u;
            if (h >= 20u && n >= 8u + h + 8u && p[8 + 9] == 1u && p[8 + h] == 8u) {
                r->what = p[0] == 11u ? RAW_HOP : RAW_STOP;
                r->id = get16(p + 8 + h + 4);
                r->seq = get16(p + 8 + h + 6);
            }
        }
    } else if (proto == 6u && n >= 20u) {
        uint32_t f = p[13];
        r->port = get16(p);
        r->id = get16(p + 2);
        r->seq = get32(p + 8);
        r->what = f & TCP_RST ? RAW_CLOSED : (f & (TCP_SYN | TCP_ACK)) == (TCP_SYN | TCP_ACK) ? RAW_OPEN : RAW_NONE;
    }
}
#ifndef PLAT_HOST
static int raw_send(uint32_t to, uint32_t proto, uint32_t ttl, const uint8_t *p, uint32_t n)   /* 1: sent */
{
    uint8_t *f = own_frame(), *h, mac[6];
    uint32_t o;
    if (!wl.ip.ip || !get_dst_mac(&wl.ip, to, mac))
        return 0;
    o = build_80211_data_hdr(&wl.ip, mac, 0x0800u, f);
    h = f + o;
    memset(h, 0, 20);
    h[0] = 0x45;
    be16(h + 2, 20u + n);
    be16(h + 4, wl.ip.tx_seq);
    h[8] = (uint8_t)ttl;
    h[9] = (uint8_t)proto;
    be32(h + 12, proto == 17u ? 0u : wl.ip.ip);   /* (UDP: only the DHCP question, from no address yet) */
    be32(h + 16, to);
    be16(h + 10, ck_end(ck_add(0, h, 20)));
    memcpy(h + 20, p, n);
    wl_send(o + 20u + n);
    return 1;
}
#endif
