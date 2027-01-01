/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Tests asked for: a device's ping and open ports, the route to 1.1.1.1, the DNS servers. One at a time, while its page
 * is open. A port is asked for a connection and the answer reset: nothing is logged in to, nothing is sent. */
#define T_PORT 53537u
enum { T_NONE, T_PING, T_PORTS, T_ROUTE, T_DNS };
static const struct { uint16_t port; const char *name; } PORT[] = {
    {21, "FTP"}, {22, "SSH"}, {23, "Telnet"}, {25, "mail"}, {53, "DNS"}, {80, "web"}, {110, "mail"}, {135, "Windows"}, {139, "file sharing"},
    {143, "mail"}, {443, "web, secure"}, {445, "file sharing"}, {515, "printer"}, {548, "Apple files"}, {554, "camera"}, {631, "printer"},
    {1883, "MQTT"}, {3306, "MySQL"}, {3389, "remote desktop"}, {5000, "NAS or UPnP"}, {5060, "phone"}, {5900, "VNC"}, {8006, "Proxmox"},
    {8080, "web"}, {8443, "web, secure"}, {8883, "MQTT, secure"}, {9100, "printer"}, {32400, "Plex"},
};
#define PORTS (sizeof PORT / sizeof PORT[0])
#define HOPS 24u
#define DNS_N 5u
static struct {
    uint8_t kind, done, at, round;
    uint16_t id;
    uint32_t t, ip;                      /* ms of the last packet; who */
    int64_t sent;
    uint8_t mac[6], has_mac;
    uint8_t port[PORTS];                 /* RAW_OPEN, RAW_CLOSED, 0 no answer */
    struct { uint32_t ip; uint16_t ms; uint8_t state; } hop[HOPS];   /* state: 0 not asked, 1 waiting, 2 answered, 3 silent */
    uint32_t hops;
    uint8_t reached;
    uint32_t ping_ms, pings;             /* the best of three; how many came back */
    struct { uint32_t ip, sum, n, lies; } dns[3];
    int32_t top;
} tl;
static void raw_rx(void *ctx, int64_t now, uint32_t src, uint8_t proto, const uint8_t *p, uint32_t n);
static int ck_on(void);
static void ck_raw(uint32_t src, uint32_t proto, const uint8_t *p, uint32_t n);
static void ck_host(uint32_t to, uint32_t proto, const uint8_t *p, uint32_t n);

#ifdef PLAT_HOST
/* the simulator: a device with three open ports, a route of five hops (the third silent), servers that answer */
static int raw_send(uint32_t to, uint32_t proto, uint32_t ttl, const uint8_t *p, uint32_t n)
{
    if (ck_on()) {
        ck_host(to, proto, p, n);
        return 1;
    }
    {
    static const uint32_t WAY[] = {0xC0A83201u, 0x0A140001u, 0, 0xC6336401u};
    uint8_t b[64];
    memset(b, 0, sizeof b);
    if (proto == 6u) {
        uint32_t d = get16(p + 2);
        if (!(p[13] & TCP_SYN) || d == 9100u)
            return 1;
        tcp_head(b, to, 0, d, get16(p), 1, d == 22u || d == 80u || d == 445u ? TCP_SYN | TCP_ACK : TCP_RST);
        raw_rx(0, plat_wifi_us() + 2000, to, 6, b, 20);
    } else if (ttl > 4u) {
        memcpy(b, p, n);
        b[0] = 0;
        raw_rx(0, plat_wifi_us() + 14000, to, 1, b, n);
    } else if (WAY[ttl - 1u]) {
        b[0] = 11;
        b[8] = 0x45;
        b[17] = 1;
        memcpy(b + 28, p, 8);
        raw_rx(0, plat_wifi_us() + 1000 + 3000 * (int64_t)ttl, WAY[ttl - 1u], 1, b, 36);
    }
    }
    return 1;
}
static void tl_rx(void *ctx, uint32_t ip, uint16_t port, const uint8_t *p, uint32_t n, int64_t at);
static int tl_dns(uint32_t ip, const uint8_t *p, uint32_t n)
{
    uint8_t b[64];
    memcpy(b, p, n);
    b[2] = 0x81;
    b[3] = 3;
    tl_rx(0, ip, 53, b, n, plat_wifi_us() + (ip == 0x01010101u ? 15000 : 24000));
    return 0;
}
static void tl_way(void) {}
static void raw_hook(void) {}
#else
static int tl_dns(uint32_t ip, const uint8_t *p, uint32_t n) { return plat_net_udp_send(T_PORT, ip, 53u, p, n); }
static void tl_way(void)                 /* a device's packets go straight to it */
{
    if (tl.has_mac && tl.ip != host[H_GW].ip)
        arp_way(tl.ip, tl.mac);
}
static void raw_hook(void) { wl.ip.raw_rx = raw_rx; }   /* (each join starts the IP layer afresh) */
#endif

static uint32_t tl_ms(int64_t now)
{
    int64_t us = now - tl.sent;
    return us < 500 ? 0u : us > 9999000 ? 9999u : ((uint32_t)us + 500u) / 1000u;
}
static void raw_rx(void *ctx, int64_t now, uint32_t src, uint8_t proto, const uint8_t *p, uint32_t n)
{
    struct raw r;
    uint32_t i;
    (void)ctx;
    if (ck_on()) {
        ck_raw(src, proto, p, n);
        return;
    }
    raw_read(proto, p, n, &r);
    if (tl.done)
        return;
    if (tl.kind == T_PORTS && src == tl.ip && r.id == tl.id) {
        for (i = 0; i < PORTS; i++)
            if (PORT[i].port == r.port && !tl.port[i] && (r.what == RAW_OPEN || r.what == RAW_CLOSED)) {
                tl.port[i] = (uint8_t)r.what;
                if (r.what == RAW_OPEN) {
                    uint8_t b[20];
                    (void)raw_send(src, 6, 64, b, tcp_head(b, my_addr(), src, r.id, r.port, r.seq, TCP_RST));
                    ping(-50);
                }
            }
    } else if (tl.kind == T_PING && r.what == RAW_ECHO && src == tl.ip && r.id == tl.id && r.seq == tl.at) {
        uint32_t ms = tl_ms(now);
        tl.ping_ms = !tl.pings || ms < tl.ping_ms ? ms : tl.ping_ms;
        tl.pings++;
    } else if (tl.kind == T_ROUTE && r.what >= RAW_ECHO && r.what <= RAW_STOP && r.id == tl.id && r.seq == tl.at && tl.at &&
               tl.hop[tl.at - 1u].state == 1u) {
        tl.hop[tl.at - 1u].ip = src;
        tl.hop[tl.at - 1u].ms = (uint16_t)tl_ms(now);
        tl.hop[tl.at - 1u].state = 2;
        ping(-50);
        if (r.what != RAW_HOP) {
            tl.reached = src == tl.ip;
            tl.done = 1;
        }
    }
}
static void tl_rx(void *ctx, uint32_t ip, uint16_t port, const uint8_t *p, uint32_t n, int64_t at)
{
    uint32_t k = tl.at % 3u;
    (void)ctx;
    if (tl.kind != T_DNS || tl.done || port != 53u || n < 12u || !(p[2] & 0x80u) || get16(p) != tl.id || ip != tl.dns[k].ip || !tl.sent)
        return;
    if ((p[3] & 15u) == 3u || !(p[3] & 15u)) {
        tl.dns[k].n++;
        tl.dns[k].sum += tl_ms(at);
        if (!(p[3] & 15u) && get16(p + 6))
            tl.dns[k].lies++;            /* an address for a name that does not exist */
    }
    tl.sent = 0;                         /* (the next one may go) */
}
static void tl_start(uint32_t kind, uint32_t ip, const uint8_t *mac)
{
    uint16_t id = (uint16_t)(tl.id + 1u + (plat_ms() & 255u));
    memset(&tl, 0, sizeof tl);
    tl.id = (uint16_t)(40000u + id % 20000u);
    tl.kind = (uint8_t)kind;
    tl.ip = ip;
    if (mac) {
        memcpy(tl.mac, mac, 6);
        tl.has_mac = 1;
    }
    tl.t = plat_ms() - 1000u;
    if (kind == T_DNS) {
        tl.dns[0].ip = lan.dns;
        tl.dns[1].ip = 0x01010101u;
        tl.dns[2].ip = 0x08080808u;
        (void)plat_net_udp_open(T_PORT, tl_rx, 0);
    }
}
static void tl_stop(void)
{
    if (tl.kind == T_DNS)
        plat_net_udp_close(T_PORT);
    tl.kind = T_NONE;
}
static void tl_poll(void)
{
    uint32_t now = plat_ms(), gone = now - tl.t;
    uint8_t b[64];
    if (!tl.kind || tl.done)
        return;
    if (tl.kind == T_PORTS && gone >= 25u) {
        while (tl.at < PORTS && tl.port[tl.at])
            tl.at++;
        if (tl.at < PORTS) {
            tl.t = now;
            tl_way();
            (void)raw_send(tl.ip, 6, 64, b, tcp_head(b, my_addr(), tl.ip, tl.id, PORT[tl.at++].port, now * 2654435761u, TCP_SYN));
        } else if (gone >= 700u) {       /* the silent ones twice more */
            tl.at = 0;
            if (++tl.round >= 3u)
                tl.done = 1;
        }
    } else if (tl.kind == T_PING && gone >= 400u) {
        if (tl.at == 3u) {
            tl.done = 1;
            return;
        }
        tl.t = now;
        tl.at++;
        tl_way();
        tl.sent = plat_wifi_us();
        (void)raw_send(tl.ip, 1, 64, b, icmp_echo(b, tl.id, tl.at));
    } else if (tl.kind == T_ROUTE && (!tl.at || tl.hop[tl.at - 1u].state == 2u || gone >= 1200u)) {
        uint32_t i;
        if (tl.at && tl.hop[tl.at - 1u].state == 1u && ++tl.round < 2u)
            tl.at--;                     /* once more */
        else {
            if (tl.at && tl.hop[tl.at - 1u].state == 1u)
                tl.hop[tl.at - 1u].state = 3;
            tl.round = 0;
        }
        for (i = tl.at; i && tl.hop[i - 1u].state == 3u; i--)
            ;
        if (tl.at >= HOPS || tl.at - i >= 6u) {   /* six silent in a row: no more to learn */
            tl.at = (uint8_t)i;
            tl.hops = i;
            tl.done = 1;
            return;
        }
        tl.hop[tl.at++].state = 1;
        tl.hops = tl.at;
        tl.t = now;
        tl.sent = plat_wifi_us();
        (void)raw_send(tl.ip, 1, tl.at, b, icmp_echo(b, tl.id, tl.at));
    } else if (tl.kind == T_DNS && (gone >= 1500u || (!tl.sent && gone >= 120u))) {
        static const char HEX[] = "0123456789abcdef";
        char name[28];
        uint32_t i, r, n;
        if (tl.round)
            tl.at++;
        tl.round = 1;
        if (tl.at >= 3u * DNS_N) {
            tl.done = 1;
            return;
        }
        r = (uint32_t)plat_wifi_us() * 2654435761u;   /* a name no one has asked before: the server must go and look */
        for (i = 0; i < 8u; i++)
            name[i] = HEX[r >> (4u * i) & 15u];
        put(name + 8, ".example.com");
        tl.t = now;
        n = ask_end(b, ask_text(b, ask_head(b, ++tl.id, 0x0100u), name), 1u);
        tl.sent = plat_wifi_us();
        if (!tl.dns[tl.at % 3u].ip || tl_dns(tl.dns[tl.at % 3u].ip, b, n) < 0)
            tl.sent = 0;
    }
}
/* ---- their pages */
static void page_ports(void)
{
    char t[40];
    uint32_t i, open = 0, quiet = 0;
    int32_t k = 0, y = TOP_H + 2;
    for (i = 0; i < PORTS; i++) {
        open += tl.port[i] == RAW_OPEN;
        quiet += !tl.port[i];
    }
    put_ip(t, tl.ip);
    head("Open ports", t, T_GOOD);
    tl.top = clamp(tl.top, 0, open > 6u ? (int32_t)open - 6 : 0);
    for (i = 0; i < PORTS; i++) {
        if (tl.port[i] != RAW_OPEN || k++ < tl.top || k > tl.top + 6)
            continue;
        put_int(t, PORT[i].port);
        cv_text(6, y, &FONT_M, t, T_GOOD);
        cv_text(76, y, &FONT_M, PORT[i].name, T_TEXT);
        y += 27;
    }
    more(tl.top, (int32_t)open, 6, TOP_H);
    if (!open)
        cv_text(8, 90, &FONT_M, !tl.done ? "Asking ..." : "None of them open", T_LAB);
    if (tl.done && !open)
        cv_text(8, 120, &FONT_B, quiet == PORTS ? "no answer at all: a firewall?" : "it says no to all of them", T_LAB);
    put(put_int(put(t, "of "), PORTS), tl.done ? " common ones" : " ...");
    foot(0, "HOME: back");
    cv_text(6, FOOT_Y + 4, &FONT_B, t, T_LAB);
}
static void page_route(void)
{
    char t[40];
    int32_t i, y = TOP_H + 2, n = (int32_t)tl.hops;
    head("Route to 1.1.1.1", !tl.done ? "looking ..." : tl.reached ? "arrived" : "! not reached", T_GOOD);
    if (!tl.done)
        tl.top = n;                      /* (it follows the newest) */
    tl.top = clamp(tl.top, 0, n > 7 ? n - 7 : 0);
    for (i = tl.top; i < n && i < tl.top + 7; i++, y += 27) {
        put_int(t, i + 1);
        text_right(24, y + 5, t, T_LAB);
        if (tl.hop[i].state == 2u) {
            put_ip(t, tl.hop[i].ip);
            cv_text(32, y, &FONT_M, t, T_TEXT);
            put_int(t, tl.hop[i].ms);
            big_right(232, y, t, T_GOOD);
        } else
            cv_text(32, y, &FONT_M, tl.hop[i].state == 3u ? "says nothing" : "...", T_DIM);
    }
    more(tl.top, n, 7, TOP_H);
    foot(0, "HOME: back");
}
static void page_dns(void)
{
    char t[40];
    uint32_t i, best = 0, lies = 0;
    const char *a, *b = "";
    int warn = 1;
    head("DNS", tl.done ? "5 new names each" : "asking ...", T_GOOD);
    for (i = 0; i < 3u; i++) {
        int32_t y = TOP_H + 4 + (int32_t)i * 44;
        uint32_t ms = tl.dns[i].n ? tl.dns[i].sum / tl.dns[i].n : 0u;
        cv_text(6, y, &FONT_M, i ? HOST_NAME[i] : "this network", T_TEXT);
        if (tl.dns[i].n) {
            put(put_int(t, (int32_t)ms), " ms");
            big_right(234, y, t, T_GOOD);
        } else
            big_right(234, y, tl.done ? "! none" : "...", tl.done ? T_WARN : T_DIM);
        if (!i) {
            put_ip(t, tl.dns[0].ip);
            cv_text(6, y + 24, &FONT_B, t, T_LAB);
        }
        put(put_int(put(t, "answered "), (int32_t)tl.dns[i].n), " of 5");
        if (tl.done)
            text_right(234, y + 24, t, tl.dns[i].n < DNS_N - 1u ? T_WARN : T_LAB);
        lies += tl.dns[i].lies;
        if (i && tl.dns[i].n && (!best || ms < best))
            best = ms;
    }
    if (!tl.done)
        a = "Measuring ...", warn = 0;
    else if (tl.dns[0].lies)
        a = "It makes names up", b = "an address for what does not exist";
    else if (!tl.dns[0].n)
        a = best ? "This network's is dead" : "No DNS at all", b = best ? "the others work: set one of those" : "no internet, or all blocked";
    else if (tl.dns[0].n < DNS_N - 1u)
        a = "It misses questions", b = "names will fail now and then";
    else if (best && tl.dns[0].sum / tl.dns[0].n > 3u * best + 40u)
        a = "It is slow", b = "pages start late";
    else
        a = "DNS is good", b = lies ? "but 1.1.1.1 or 8.8.8.8 is tampered with" : best ? "" : "only this network's is allowed", warn = 0;
    cv_rect(0, 162, 240, 1, T_LINE);
    put(put(t, warn ? "! " : ""), a);
    cv_text(6, 166, &FONT_M, t, warn ? T_WARN : tl.done ? T_GOOD : T_LAB);
    cv_text(6, 194, &FONT_B, b, T_LAB);
    foot(0, "HOME: back");
}
