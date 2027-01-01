/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* The devices on the network joined: every address asked by ARP (three rounds, only while the page is open), then who
 * they are: the maker of the MAC, the router's name for them, mDNS, NetBIOS, SSDP. SEQ measures the picked one. */
#include "oui.h"
#include "names.c"
#define DEV_MAX 96u
#define D_ROUNDS 3u
#define D_ASK_MS 12u                     /* between two addresses asked: 254 in three seconds */
#define D_NAME_MS 70u                    /* between two questions for a name */
#define D_PORT 53536u
static struct dev {
    uint32_t ip;
    uint8_t mac[6], has_mac, know, asked;   /* know: N_* of its name; asked: the questions put, D_ROUTER .. */
    char name[NAME_MAX + 1u];
} dev[DEV_MAX];                          /* by address */
static struct {
    uint32_t n, lo, size, at, t, name_t;
    uint16_t id;
    uint8_t round, running, part, step;  /* part: a bigger network than is asked; step: the questions to all */
    int32_t sel, top;
} dv;

static struct dev *dev_get(uint32_t ip)   /* its entry, a new one if need be; 0: not of this network, or full */
{
    uint32_t i, k;
    if (!ip || ((ip ^ my_addr()) & lan.mask) || ip == (ip | ~lan.mask) || ip == (ip & lan.mask))
        return 0;
    for (i = 0; i < dv.n && dev[i].ip < ip; i++)
        ;
    if (i < dv.n && dev[i].ip == ip)
        return &dev[i];
    if (dv.n >= DEV_MAX)
        return 0;
    for (k = dv.n++; k > i; k--)
        dev[k] = dev[k - 1u];
    memset(&dev[i], 0, sizeof dev[i]);
    dev[i].ip = ip;
    if ((int32_t)i <= dv.sel && dv.sel + 1 < (int32_t)dv.n && dv.sel)
        dv.sel++;                        /* (the cursor stays on its device) */
    if (ui.page == P_LAN)
        ping(-50);
    return &dev[i];
}
static void dev_heard(uint32_t ip, const uint8_t *mac)
{
    struct dev *d = dev_get(ip);
    const char *m;
    if (!d)
        return;
    memcpy(d->mac, mac, 6);
    d->has_mac = 1;
    if (d->know <= N_MAKER && (m = oui_name(mac)) != 0) {
        put(d->name, m);
        d->know = N_MAKER;
    }
}
static void dev_name(uint32_t ip, uint32_t know, const char *name)
{
    struct dev *d = know ? dev_get(ip) : 0;
    if (d && know >= d->know) {
        put(d->name, name);
        d->know = (uint8_t)know;
    }
}
static uint32_t rdns_ip(const uint8_t *p, uint32_t n)   /* the address an in-addr.arpa question was about: answers carry it */
{
    uint32_t i, k, o = 12, ip = 0;
    for (i = 0; i < 4u; i++) {
        uint32_t v = 0, l = o < n ? p[o] : 0u;
        if (!l || l > 3u || o + 1u + l >= n)
            return 0;
        for (k = 1; k <= l; k++)
            v = v * 10u + (uint32_t)(p[o + k] - '0');
        ip |= (v & 255u) << (8u * i);
        o += 1u + l;
    }
    return ip;
}
static void dev_rx(void *ctx, uint32_t ip, uint16_t port, const uint8_t *p, uint32_t n, int64_t at)
{
    char name[NAME_MAX + 1u];
    uint32_t k;
    (void)ctx, (void)at;
    if (port == 53u) {                   /* the router, about another */
        k = name_dns(p, n, name);
        if (k == N_HOST && nm_u16(p + 4) == 1u)
            dev_name(rdns_ip(p, n), N_ROUTER, name);
    } else if (port == 137u)
        dev_name(ip, name_netbios(p, n, name), name);
    else if (port == 5353u)
        dev_name(ip, name_dns(p, n, name), name);
    else
        dev_name(ip, name_ssdp(p, n, name), name);
}
/* ---- asking */
#ifdef PLAT_HOST
/* the simulator: a household, its answers put straight in */
static void sweep_ask(uint32_t ip)
{
    static const struct { uint8_t ip, mac[6], know; const char *name; } HOME[] = {
        {1, {0xB8, 0x27, 0xEB, 0, 0, 1}, N_ROUTER, "router"}, {20, {0xB8, 0x27, 0xEB, 0, 0, 2}, N_HOST, "pihole"},
        {23, {0xDA, 1, 2, 3, 4, 5}, N_NONE, ""}, {31, {0x00, 0x11, 0x32, 1, 2, 3}, N_NETBIOS, "NAS-ATTIC"},
        {44, {0x94, 0x9F, 0x3E, 1, 2, 3}, N_SSDP, "Sonos"}, {52, {0x3C, 0x2A, 0xF4, 1, 2, 3}, N_SERVICE, "Brother HL-L2350DW series"},
        {77, {0x00, 0x00, 0x01, 1, 2, 3}, N_NONE, ""}, {90, {0xF4, 0xF5, 0xD8, 1, 2, 3}, N_FRIENDLY, "Living Room"},
    };
    uint32_t i;
    for (i = 0; i < sizeof HOME / sizeof HOME[0]; i++)
        if ((ip & 255u) == HOME[i].ip) {
            dev_heard(ip, HOME[i].mac);
            dev_name(ip, HOME[i].know, HOME[i].name);
        }
}
static void sweep_take(void) {}
static void dev_send(const struct dev *d, uint32_t ip, uint16_t port, const uint8_t *p, uint32_t n) { (void)d, (void)ip, (void)port, (void)p, (void)n; }
static void dev_measure(const struct dev *d) { (void)d; }
#else
static void sweep_ask(uint32_t ip) { arp_send(ip, 0); }
static void sweep_take(void) { arp_harvest(host[H_GW].ip, host[H_DEV].wait ? host[H_DEV].ip : 0u, dev_heard); }
static void dev_send(const struct dev *d, uint32_t ip, uint16_t port, const uint8_t *p, uint32_t n)   /* d: straight to it */
{
    if (d && d->ip != host[H_GW].ip)
        arp_way(d->ip, d->mac);
    (void)plat_net_udp_send(D_PORT, ip, port, p, n);
}
static void dev_measure(const struct dev *d)
{
    memset(&arpq[1], 0, sizeof arpq[1]);
    if (d->has_mac) {
        memcpy(arpq[1].mac, d->mac, 6);
        arpq[1].had = 1;
    }
}
#endif
static int private_ip(uint32_t ip) { return ip >> 24 == 10u || ip >> 20 == 0xAC1u || ip >> 16 == 0xC0A8u; }

static void dev_scan(void)               /* from the start; what is known stays */
{
    uint32_t host_bits = ~lan.mask, i;
    dv.part = host_bits > 1023u;
    if (dv.part)
        host_bits = 255u;                /* (the 254 around us) */
    dv.lo = (my_addr() & ~host_bits) + 1u;
    dv.size = host_bits > 1u ? host_bits - 1u : 0u;
    dv.at = dv.round = dv.step = 0;
    dv.running = 1;
    dv.t = dv.name_t = plat_ms();
    for (i = 0; i < dv.n; i++)
        dev[i].asked = 0;
}
static void dev_start(void)              /* a network joined */
{
    memset(&dv, 0, sizeof dv);
    dv.id = (uint16_t)(plat_wifi_us() >> 5);
    (void)plat_net_udp_open(D_PORT, dev_rx, 0);
}
static void dev_stop(void) { plat_net_udp_close(D_PORT); dv.running = 0; }

enum { D_ROUTER = 1, D_MDNS = 2, D_NETBIOS = 4, D_AGAIN = 8 };
static void dev_ask_name(void)           /* one question: first those to all, then each device in turn */
{
    static const char *const SERVICE[] = {"_googlecast._tcp.local", "_airplay._tcp.local", "_ipp._tcp.local", "_smb._tcp.local",
                                          "_http._tcp.local", "_hap._tcp.local"};
    static const char SEARCH[] = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
                                 "ST: upnp:rootdevice\r\n\r\n";
    const uint32_t ns = sizeof SERVICE / sizeof SERVICE[0];
    uint8_t b[80];
    uint32_t i, dns = private_ip(lan.dns) ? lan.dns : host[H_GW].ip;   /* (addresses of this network are no one's business outside) */
    if (dv.step < 2u * (ns + 1u)) {      /* twice: one may get lost */
        uint32_t k = dv.step++ % (ns + 1u);
        if (k == ns)
            dev_send(0, 0xEFFFFFFAu, 1900u, (const uint8_t *)SEARCH, sizeof SEARCH - 1u);
        else
            dev_send(0, 0xE00000FBu, 5353u, b, ask_service(b, ++dv.id, SERVICE[k]));
        return;
    }
    for (i = 0; i < dv.n; i++) {
        struct dev *d = &dev[i];
        if (!(d->asked & D_ROUTER)) {
            d->asked |= D_ROUTER;
            if (private_ip(dns)) {
                dev_send(0, dns, 53u, b, ask_address(b, ++dv.id, d->ip, 1));
                return;
            }
        }
        if (!(d->asked & D_MDNS)) {
            d->asked |= D_MDNS;
            dev_send(0, 0xE00000FBu, 5353u, b, ask_address(b, ++dv.id, d->ip, 0));
            return;
        }
        if (!(d->asked & D_NETBIOS) && d->has_mac) {
            d->asked |= D_NETBIOS;
            dev_send(d, d->ip, 137u, b, ask_netbios(b, ++dv.id));
            return;
        }
    }
    for (i = 0; i < dv.n; i++)           /* once more those with no name */
        if (dev[i].know < N_NETBIOS && !(dev[i].asked & D_AGAIN)) {
            dev[i].asked = D_AGAIN;
            return;
        }
}
static void dev_poll(void)               /* every pass while the page is open */
{
    uint32_t now = plat_ms();
    sweep_take();
    if (dv.running && now - dv.t >= D_ASK_MS) {
        uint32_t ip = 0, k;
        dv.t = now;
        while (dv.at < dv.size) {        /* (the later rounds: who has not answered yet) */
            ip = dv.lo + dv.at++;
            for (k = 0; k < dv.n && !(dev[k].ip == ip && dev[k].has_mac); k++)
                ;
            if (k == dv.n && ip != my_addr())
                break;
            ip = 0;
        }
        if (ip)
            sweep_ask(ip);
        else {
            dv.at = 0;
            dv.t = now + 400u - D_ASK_MS;   /* a rest: the slow ones */
            if (++dv.round >= D_ROUNDS)
                dv.running = 0;
        }
    } 
    if (now - dv.name_t >= D_NAME_MS) {
        dv.name_t = now;
        dev_ask_name();
    }
}
static void dev_input(uint32_t down, int32_t e)
{
    dv.sel = clamp(dv.sel + e, 0, dv.n ? (int32_t)dv.n - 1 : 0);
    if (down >> B_PLAY & 1u)
        dev_scan();
    if ((down >> B_SEQ & 1u) && dv.n) {
        const struct dev *d = &dev[dv.sel];
        if (host[H_DEV].ip != d->ip) {
            q_clear(H_DEV);
            host[H_DEV].ip = d->ip;
            dev_measure(d);
        }
        lan.sel = H_DEV;
        page_go(P_QUAL);
    }
}
static const char *dev_called(const struct dev *d) { return d->know ? d->name : "unnamed"; }
static void page_devices(void)
{
    char t[40], s[NAME_MAX + 1u], *p;
    int32_t i, k;
    if (dv.sel < dv.top)
        dv.top = dv.sel;
    if (dv.sel >= dv.top + ROWS)
        dv.top = dv.sel - ROWS + 1;
    p = put_int(t, (int32_t)dv.n);
    p = put(p, dv.n == 1u ? " device" : " devices");
    if (dv.running)
        put(put_int(put(p, "  "), (int32_t)((dv.round * dv.size + dv.at) * 100u / (D_ROUNDS * (dv.size ? dv.size : 1u)))), "%");
    else if (dv.part)
        put(p, " (part)");
    head("devices", t, C_TEAL);
    for (i = 0; i < ROWS && dv.top + i < (int32_t)dv.n; i++) {
        const struct dev *d = &dev[dv.top + i];
        int32_t y = TOP_H + i * ROW_H, w;
        if (dv.top + i == dv.sel)
            cv_rect(0, y, 240, ROW_H - 2, C_LINE);
        t[0] = '.';
        put_int(t + 1, (int32_t)(d->ip & 255u));
        big_right(234, y + 4, t, C_TEAL);
        w = 222 - text_w(&FONT_M, t);
        p = (char *)dev_called(d);
        ssid_text(s, (const uint8_t *)p, text_len(p));
        for (k = text_len(s); k > 1 && text_w(&FONT_M, s) > w;)
            put(s + --k - 1, "..");
        cv_text(6, y + 4, &FONT_M, s, d->know > N_MAKER ? C_WHITE : C_LAB);
    }
    cv_rect(0, TOP_H + ROWS * ROW_H, 240, 1, C_LINE);
    if (dv.n) {
        static const char HEX[] = "0123456789ABCDEF";
        const struct dev *d = &dev[dv.sel];
        const char *m = d->has_mac ? oui_name(d->mac) : 0;
        put_ip(t, d->ip);
        cv_text(6, 206, &FONT_B, t, C_WHITE);
        text_right(234, 206, "SEQ measures", C_LAB);
        for (i = 0, p = t; i < 6 && d->has_mac; i++) {
            *p++ = HEX[d->mac[i] >> 4];
            *p++ = HEX[d->mac[i] & 15u];
            *p++ = ':';
        }
        if (d->has_mac) {
            p[-1] = 0;
            cv_text(6, 222, &FONT_B, t, C_LAB);
            if (m)
                text_right(234, 222, m, C_LAB);
        }
    } else
        cv_text(6, 214, &FONT_B, dv.running ? "looking ..." : "PLAY looks again", C_LAB);
}
