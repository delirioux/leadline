/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Once joined: the gateway (ARP), 1.1.1.1 and 8.8.8.8 (a DNS question) asked once a second each, a quarter of a second
 * apart, and the last 60 answers kept. The question to 1.1.1.1 is "whoami", whose answer is our address outside. */
#define Q_N 60u
#define Q_NONE 0xFFFFu                   /* no measurement yet */
#define Q_LOST 0xFFFEu
#define Q_PORT 53535u
#define Q_ARP_MS 240u                    /* the gateway is near: longer is lost */
#define Q_BUSY_MS 80u                    /* this long after a question nothing is drawn: drawing would add to the time */
enum { H_GW, H_CF, H_GG, H_DEV, HOSTS };   /* DEV: the device picked on the devices page, if one is */
#define H_CMP 3u                         /* the compare page has the first three */
static const char *const HOST_NAME[HOSTS] = {"gateway", "1.1.1.1", "8.8.8.8", ""};
static struct {
    uint32_t ip;
    uint16_t ms10[Q_N], id;              /* tenths of a millisecond; the question waiting for its answer */
    uint8_t at, wait;
    int64_t sent;                        /* us */
} host[HOSTS];
static struct {
    uint32_t t, ext, mask, dns;
    uint16_t id;
    uint8_t on, turn, sel, from_list;
} lan;
struct qs { uint32_t n, lost, last, best, mean, worst, jitter; };   /* n: answers; ms; last Q_LOST, Q_NONE */

static void tick_sound(uint32_t h, uint32_t ms);
static void lt_result(uint32_t h, int answered);

#ifdef PLAT_HOST
/* the simulator: answers after host_ms (0: none) */
static uint32_t host_ms[HOSTS] = {4, 14, 18, 7}, host_t[HOSTS];
static uint8_t host_q[HOSTS][64], host_qn[HOSTS];
static void lan_facts(void) { host[H_GW].ip = 0xC0A83201u; lan.mask = 0xFFFFFF00u; lan.dns = 0xC0A83201u; }
static int arp_ask(uint32_t k, uint32_t ip) { (void)ip; host_t[k ? H_DEV : H_GW] = plat_ms(); return 1; }
static int arp_answered(uint32_t k, uint32_t ip) { uint32_t h = k ? H_DEV : H_GW; (void)ip; return host_ms[h] && plat_ms() - host_t[h] >= host_ms[h]; }
static void arp_give_up(uint32_t k, uint32_t ip) { (void)k, (void)ip; }
static int dns_send(uint32_t h, const uint8_t *p, uint32_t n)
{
    memcpy(host_q[h], p, n);
    host_qn[h] = (uint8_t)n;
    host_t[h] = plat_ms();
    return 0;
}
#else
#include "arp.c"
static void lan_facts(void) { host[H_GW].ip = wl.ip.gw; lan.mask = wl.ip.netmask; lan.dns = wl.ip.dns; }
static int dns_send(uint32_t h, const uint8_t *p, uint32_t n) { return plat_net_udp_send(Q_PORT, host[h].ip, 53u, p, n); }
#endif

static void q_put(uint32_t h, uint32_t v)
{
    host[h].ms10[host[h].at] = (uint16_t)v;
    host[h].at = (uint8_t)((host[h].at + 1u) % Q_N);
    host[h].wait = 0;
    lt_result(h, v < Q_LOST);
}
static void q_done(uint32_t h, int64_t at)
{
    int64_t us = at - host[h].sent;
    uint32_t v = us < 0 ? 0u : us > 999900 ? 9999u : (uint32_t)us / 100u;
    q_put(h, v);
    tick_sound(h, v / 10u);
}
/* ---- DNS */
static uint32_t dns_skip(const uint8_t *p, uint32_t n, uint32_t o)   /* past a name; n: it ran out */
{
    while (o < n && p[o]) {
        if ((p[o] & 0xC0u) == 0xC0u)
            return o + 2u < n ? o + 2u : n;
        o += 1u + p[o];
    }
    return o + 1u < n ? o + 1u : n;
}
static uint32_t dns_whoami(const uint8_t *p, uint32_t n)   /* the address in the TXT answer, 0 none */
{
    uint32_t o, i, l, v = 0, part = 0, dots = 0, digits = 0;
    if (n < 12u || (p[3] & 15u) || !(p[6] | p[7]) || p[4] || p[5] != 1u)
        return 0;
    o = dns_skip(p, n, 12u) + 4u;
    if (o >= n)
        return 0;
    o = dns_skip(p, n, o);
    if (o + 11u > n || p[o] || p[o + 1u] != 16u)
        return 0;
    l = p[o + 10u];
    o += 11u;
    if (o + l > n)
        return 0;
    for (i = 0; i <= l; i++) {
        uint8_t c = i < l ? p[o + i] : '.';
        if (c >= '0' && c <= '9' && digits < 3u) {
            part = part * 10u + c - '0';
            digits++;
        } else if (c == '.' && digits && part < 256u && dots < 4u) {
            v = v << 8 | part;
            part = digits = 0;
            dots++;
        } else
            return 0;
    }
    return dots == 4u ? v : 0u;
}
static void dns_rx(void *ctx, uint32_t ip, uint16_t port, const uint8_t *p, uint32_t n, int64_t at)
{
    uint32_t h;
    (void)ctx;
    for (h = H_CF; h <= H_GG; h++)
        if (host[h].wait && ip == host[h].ip && port == 53u && n >= 12u && (p[2] & 0x80u) &&
            ((uint32_t)p[0] << 8 | p[1]) == host[h].id) {
            uint32_t a = h == H_CF ? dns_whoami(p, n) : 0u;
            if (a)
                lan.ext = a;
            q_done(h, at);
            return;
        }
}
static int dns_ask(uint32_t h)
{
    static const uint8_t WHO[] = "\006whoami\012cloudflare\000\000\020\000\003";   /* TXT, class CH */
    static const uint8_t DNS[] = "\003dns\006google\000\000\001\000\001";            /* A, class IN */
    const uint8_t *q = h == H_CF ? WHO : DNS;
    uint32_t n = h == H_CF ? sizeof WHO - 1u : sizeof DNS - 1u;
    uint8_t b[48];
    memset(b, 0, sizeof b);
    b[0] = (uint8_t)(host[h].id >> 8);
    b[1] = (uint8_t)host[h].id;
    b[2] = 1;                            /* recursion asked */
    b[5] = 1;
    memcpy(b + 12, q, n);
    return dns_send(h, b, 12u + n) == 0;
}
#ifdef PLAT_HOST
static void host_answers(void)
{
    uint32_t h;
    for (h = H_CF; h <= H_GG; h++)
        if (host[h].wait && host_ms[h] && plat_ms() - host_t[h] >= host_ms[h]) {
            static const uint8_t TXT[] = "\300\014\000\020\000\003\000\000\000\000\000\014\013203.0.113.7";
            uint8_t a[96];
            uint32_t n = host_qn[h];
            memcpy(a, host_q[h], n);
            a[2] = 0x81;
            if (h == H_CF) {
                a[7] = 1;
                memcpy(a + n, TXT, sizeof TXT - 1u);
                n += sizeof TXT - 1u;
            }
            dns_rx(0, host[h].ip, 53, a, n, plat_wifi_us());
        }
}
#endif
/* ---- the round */
static void q_clear(uint32_t h)
{
    uint32_t i;
    memset(&host[h], 0, sizeof host[h]);
    for (i = 0; i < Q_N; i++)
        host[h].ms10[i] = Q_NONE;
}
static void lan_start(void)
{
    uint32_t h;
    for (h = 0; h < HOSTS; h++)
        q_clear(h);
    lan.sel = 0;
    host[H_CF].ip = 0x01010101u;
    host[H_GG].ip = 0x08080808u;
    lan.ext = 0;
    lan.turn = HOSTS - 1u;
    lan.t = plat_ms();
    lan.id = (uint16_t)(plat_wifi_us() >> 3);
    lan_facts();
#ifndef PLAT_HOST
    memset(arpq, 0, sizeof arpq);
#endif
    (void)plat_net_udp_open(Q_PORT, dns_rx, 0);
    lan.on = 1;
}
static void lan_stop(void)
{
    if (lan.on)
        plat_net_udp_close(Q_PORT);
    lan.on = 0;
}
static void lan_poll(void)
{
    uint32_t h, now = plat_ms();
    if (!lan.on)
        return;
#ifdef PLAT_HOST
    host_answers();
#endif
    for (h = H_GW; h < HOSTS; h += H_DEV)
        if (host[h].wait) {
            if (arp_answered(h / H_DEV, host[h].ip))
                q_done(h, plat_wifi_us());
            else if (now - lan.t >= Q_ARP_MS) {   /* (its turn is the latest one until then) */
                arp_give_up(h / H_DEV, host[h].ip);
                q_put(h, Q_LOST);
            }
        }
    if (now - lan.t < 250u)
        return;
    lan.t = now;
    h = lan.turn = (uint8_t)((lan.turn + 1u) % HOSTS);
    if (host[h].wait)                    /* a second without an answer */
        q_put(h, Q_LOST);
    lan_facts();
    if (!host[h].ip)
        return;
    host[h].id = ++lan.id;
    host[h].sent = plat_wifi_us();
    host[h].wait = 1;
    if (!(h == H_GW || h == H_DEV ? arp_ask(h / H_DEV, host[h].ip) : dns_ask(h)))
        q_put(h, Q_LOST);
}
static int lan_busy(void) { return lan.on && host[lan.turn].wait && plat_ms() - lan.t < Q_BUSY_MS; }

static uint32_t q_at(uint32_t h, uint32_t i) { return host[h].ms10[(host[h].at + i) % Q_N]; }   /* 0 the oldest */
static void q_stats(uint32_t h, struct qs *s)
{
    uint32_t i, sum = 0, jit = 0, nj = 0, prev = Q_NONE;
    memset(s, 0, sizeof *s);
    s->best = 0xFFFFFFFFu;
    for (i = 0; i < Q_N; i++) {
        uint32_t v = q_at(h, i);
        if (v == Q_NONE)
            continue;
        if (v == Q_LOST) {
            s->lost++;
            prev = Q_NONE;
            continue;
        }
        s->n++;
        sum += v;
        s->best = v < s->best ? v : s->best;
        s->worst = v > s->worst ? v : s->worst;
        if (prev != Q_NONE) {            /* the change from one answer to the next, on average */
            jit += v > prev ? v - prev : prev - v;
            nj++;
        }
        prev = v;
    }
    i = q_at(h, Q_N - 1u);
    s->last = i >= Q_LOST ? i : (i + 5u) / 10u;
    s->best = s->n ? (s->best + 5u) / 10u : 0u;
    s->worst = (s->worst + 5u) / 10u;
    s->mean = s->n ? (sum / s->n + 5u) / 10u : 0u;
    s->jitter = nj ? (jit / nj + 5u) / 10u : 0u;
}
static uint32_t q_loss(const struct qs *s) { return s->n + s->lost ? (s->lost * 100u + (s->n + s->lost) / 2u) / (s->n + s->lost) : 0u; }
enum { Q_OK, Q_WAIT, Q_POOR, Q_DEAD };
static int q_grade(uint32_t h)
{
    struct qs s;
    q_stats(h, &s);
    if (s.n + s.lost < 8u)
        return Q_WAIT;
    if (!s.n)
        return Q_DEAD;
    return s.lost >= 2u || s.jitter > 20u || s.mean > (h == H_GW || h == H_DEV ? 30u : 100u) ? Q_POOR : Q_OK;
}
/* what the three say together */
static int q_verdict(const char **a, const char **b)   /* 1: a warning */
{
    int g = q_grade(H_GW), c = q_grade(H_CF), o = q_grade(H_GG);
    *b = "";
    if (g == Q_WAIT || c == Q_WAIT || o == Q_WAIT) {
        *a = "Measuring ...";
        return 0;
    }
    if (g == Q_DEAD && c == Q_DEAD && o == Q_DEAD) {
        *a = "Nothing answers";
        *b = "joined, but no way through";
    } else if (g == Q_POOR || g == Q_DEAD) {
        *a = g == Q_DEAD ? "No gateway" : "Wi-Fi is unsteady";
        *b = g == Q_DEAD ? "but the outside answers" : "come closer, or busy channel";
    } else if (c == Q_DEAD && o == Q_DEAD) {
        *a = "No answer outside";
        *b = "no internet, or DNS blocked";
    } else if (c != Q_OK && o != Q_OK) {
        *a = "Line is unsteady";
        *b = "Wi-Fi is fine, look outside";
    } else if (c != Q_OK || o != Q_OK) {
        *a = c != Q_OK ? "1.1.1.1 is poor" : "8.8.8.8 is poor";
        *b = "only that one, not this network";
    } else {
        *a = "All good";
        return 0;
    }
    return 1;
}
