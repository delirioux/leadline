/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* The network check, while its page is open: who hands out addresses (two that do is a classic cause of trouble), whether
 * a login page is in between, and whether there is a second router behind the first. An address is asked for and never
 * taken; the login page is looked for with the page Android asks (connectivitycheck.gstatic.com/generate_204). */
enum { CK_WAIT, CK_GOOD, CK_BAD, CK_NONE };   /* NONE: no answer, nothing to say */
enum { PT_NAME, PT_SYN, PT_GET, PT_END };
#define CK_MS 6000u
static const char CK_HOST[] = "connectivitycheck.gstatic.com";
static struct {
    uint8_t on, done, asks, port_st, tries, portal, nat, pmp, n;
    uint16_t id, code;
    uint32_t t0, t_dhcp, t_web, t_nat, xid, web, seq, ack, srv[4], beyond;   /* beyond: the router's own address outside, or the second hop */
} ck;
#ifdef PLAT_HOST
static uint32_t host_ck;                 /* bit 0 a second DHCP server, 1 a login page, 2 a second router */
#endif
static int ck_on(void) { return ck.on; }
static int shared_ip(uint32_t ip) { return ip >> 22 == 0x64400000u >> 22; }   /* 100.64/10: the provider's, for many homes */
static uint32_t ck_dhcp(uint8_t *b, const uint8_t *mac)   /* a DISCOVER with its UDP head */
{
    static const uint8_t OPT[] = {99, 130, 83, 99, 53, 1, 1, 55, 3, 1, 3, 6, 255};
    memset(b, 0, 308);
    be16(b, 68);
    be16(b + 2, 67);
    be16(b + 4, 308);                    /* (no checksum: none needed over IPv4) */
    b[8] = b[9] = 1;
    b[10] = 6;
    be32(b + 12, ck.xid);
    be16(b + 18, 0x8000u);               /* answered to everyone: so we hear them all */
    memcpy(b + 36, mac, 6);
    memcpy(b + 244, OPT, sizeof OPT);
    return 308;
}
static void ck_offer(uint32_t src, const uint8_t *p, uint32_t n)   /* UDP to port 68 */
{
    uint32_t o, type = 0, id = src, i;
    if (n < 8u + 240u || p[8] != 2u || get32(p + 12) != ck.xid || get32(p + 244) != 0x63825363u)
        return;
    for (o = 248; o < n && p[o] != 255u; ) {
        uint32_t l;
        if (!p[o]) {
            o++;
            continue;
        }
        if (o + 2u > n || o + 2u + (l = p[o + 1u]) > n)
            return;
        if (p[o] == 53u && l == 1u)
            type = p[o + 2u];
        else if (p[o] == 54u && l == 4u)
            id = get32(p + o + 2u);
        o += 2u + l;
    }
    if (type != 2u)
        return;
    for (i = 0; i < ck.n; i++)
        if (ck.srv[i] == id)
            return;
    if (ck.n < 4u)
        ck.srv[ck.n++] = id;
}
static void ck_tcp(uint32_t flags, const char *s)
{
    uint8_t b[160];
    uint32_t n = s ? (uint32_t)text_len(s) : 0u;
    (void)raw_send(ck.web, 6, 64, b, tcp_seg(b, my_addr(), ck.web, ck.id, 80, ck.seq, ck.ack, flags, (const uint8_t *)s, n));
}
static void ck_web(const uint8_t *p, uint32_t n)
{
    uint32_t h = (p[12] >> 4) * 4u, f = p[13];
    if (get16(p) != 80u || get16(p + 2) != ck.id || h < 20u || h > n)
        return;
    if (f & TCP_RST) {
        ck.port_st = PT_END;
        ck.portal = CK_NONE;
    } else if (ck.port_st == PT_SYN && (f & (TCP_SYN | TCP_ACK)) == (TCP_SYN | TCP_ACK) && get32(p + 8) == ck.seq + 1u) {
        ck.seq++;
        ck.ack = get32(p + 4) + 1u;
        ck.port_st = PT_GET;
        ck.tries = 0;
        ck.t_web = plat_ms() - 2000u;    /* (now) */
    } else if (ck.port_st == PT_GET && n >= h + 12u && !memcmp(p + h, "HTTP/1.", 7)) {
        const uint8_t *c = p + h + 9u;
        ck.code = (uint16_t)((c[0] - '0') * 100 + (c[1] - '0') * 10 + (c[2] - '0'));
        ck.portal = ck.code == 204u ? CK_GOOD : CK_BAD;
        ck.seq = get32(p + 8);
        ck.ack = get32(p + 4) + (n - h);
        ck_tcp(TCP_RST | TCP_ACK, 0);    /* enough read */
        ck.port_st = PT_END;
    }
}
static void ck_nat(uint32_t ip, int sure)
{
    ck.beyond = ip;
    ck.nat = shared_ip(ip) || private_ip(ip) ? CK_BAD : CK_GOOD;
    ck.pmp = (uint8_t)sure;
}
static void ck_raw(uint32_t src, uint32_t proto, const uint8_t *p, uint32_t n)
{
    struct raw r;
    if (proto == 17u)
        ck_offer(src, p, n);
    else if (proto == 6u && n >= 20u && src == ck.web)
        ck_web(p, n);
    else if (proto == 1u) {
        raw_read(1, p, n, &r);
        if (r.what == RAW_HOP && r.id == ck.id && ck.nat == CK_WAIT && src != host[H_GW].ip)
            ck_nat(src, 0);
    }
}
static void ck_rx(void *ctx, uint32_t ip, uint16_t port, const uint8_t *p, uint32_t n, int64_t at)
{
    (void)ctx, (void)at;
    if (port == 5351u && ip == host[H_GW].ip && n >= 12u && p[1] == 128u && !get16(p + 2) && get32(p + 8))
        ck_nat(get32(p + 8), 1);
    else if (port == 53u && ip == lan.dns && n >= 12u && get16(p) == ck.id && (p[2] & 0x80u) && ck.port_st == PT_NAME) {
        uint32_t o = dns_skip(p, n, 12) + 4u, i, a = get16(p + 6);
        for (i = 0; i < a && o < n; i++) {
            o = dns_skip(p, n, o);
            if (o + 10u > n || o + 10u + get16(p + o + 8u) > n)
                return;
            if (get16(p + o) == 1u && get16(p + o + 8u) == 4u) {
                ck.web = get32(p + o + 10u);
                ck.port_st = PT_SYN;
                ck.tries = 0;
                ck.t_web = plat_ms() - 2000u;
                return;
            }
            o += 10u + get16(p + o + 8u);
        }
    }
}
#ifdef PLAT_HOST
static void ck_host(uint32_t to, uint32_t proto, const uint8_t *p, uint32_t n)   /* the simulator's network answers */
{
    uint8_t b[400];
    uint32_t i;
    memset(b, 0, sizeof b);
    if (proto == 17u) {
        for (i = 0; i < 1u + (host_ck & 1u); i++) {
            memcpy(b, p, n);
            b[8] = 2;
            b[250] = 2;
            be32(b + 244 + 7, 0x3604C0A8u);
            be16(b + 244 + 11, 0x3201u + i * 0x58u);
            b[244 + 13] = 255;
            ck_raw(0xC0A83201u + i * 0x58u, 17, b, n);
        }
    } else if (proto == 6u && (p[13] & TCP_SYN)) {
        ck_raw(to, 6, b, tcp_seg(b, to, 0, 80, get16(p), 9000, get32(p + 4) + 1u, TCP_SYN | TCP_ACK, 0, 0));
    } else if (proto == 6u && n > 20u) {
        const char *s = host_ck & 2u ? "HTTP/1.1 302 Found\r\n" : "HTTP/1.1 204 No Content\r\n";
        ck_raw(to, 6, b, tcp_seg(b, to, 0, 80, get16(p), 9001, get32(p + 4) + n - 20u, TCP_ACK, (const uint8_t *)s, text_len(s)));
    } else if (!proto) {                 /* UDP: the name, the router's address outside */
        if (to == 53u) {
            memcpy(b, p, n);
            b[2] = 0x81, b[7] = 1;
            be16(b + n, 0xC00Cu), be16(b + n + 2, 1), be16(b + n + 4, 1), be16(b + n + 10, 4);
            be32(b + n + 12, 0xCB007105u);
            ck_rx(0, lan.dns, 53, b, n + 16u, 0);
        } else {
            b[1] = 128;
            be32(b + 8, host_ck & 4u ? 0xC0A80117u : 0xCB007163u);
            ck_rx(0, host[H_GW].ip, 5351, b, 12, 0);
        }
    }
}
static void ck_udp(uint32_t ip, uint32_t port, const uint8_t *p, uint32_t n) { (void)ip; ck_host(port, 0, p, n); }
static void ck_mac(uint8_t *m) { memset(m, 2, 6); }
#else
static void ck_udp(uint32_t ip, uint32_t port, const uint8_t *p, uint32_t n) { (void)plat_net_udp_send(T_PORT, ip, (uint16_t)port, p, n); }
static void ck_mac(uint8_t *m) { memcpy(m, wl.ip.mac, 6); }
#endif
static void ck_start(void)
{
    uint32_t r = (uint32_t)plat_wifi_us() * 2654435761u;
    memset(&ck, 0, sizeof ck);
    ck.on = 1;
    ck.xid = r ^ 0x4C454144u;
    ck.id = (uint16_t)(42000u + (r >> 16) % 16000u);
    ck.seq = r;
    ck.t0 = plat_ms();
    ck.t_dhcp = ck.t_web = ck.t_nat = ck.t0 - 2000u;
    (void)plat_net_udp_open(T_PORT, ck_rx, 0);
}
static void ck_stop(void)
{
    if (ck.on)
        plat_net_udp_close(T_PORT);
    ck.on = 0;
}
static void ck_poll(void)
{
    uint32_t now = plat_ms();
    uint8_t b[320], mac[6];
    if (!ck.on || ck.done)
        return;
    if (now - ck.t0 >= CK_MS) {
        ck.done = 1;
        ck.portal = ck.portal ? ck.portal : CK_NONE;
        ck.nat = ck.nat ? ck.nat : CK_NONE;
        return;
    }
    if (ck.asks < 3u && now - ck.t_dhcp >= 1500u) {
        ck.t_dhcp = now;
        ck.asks++;
        ck_mac(mac);
        (void)raw_send(0xFFFFFFFFu, 17, 64, b, ck_dhcp(b, mac));
    } else if (ck.port_st < (uint32_t)PT_END && ck.tries < 4u && now - ck.t_web >= 1000u) {
        ck.t_web = now;
        ck.tries++;
        if (ck.port_st == PT_NAME)
            ck_udp(lan.dns, 53, b, ask_end(b, ask_text(b, ask_head(b, ck.id, 0x0100u), CK_HOST), 1u));
        else if (ck.port_st == PT_SYN)
            ck_tcp(TCP_SYN, 0);
        else
            ck_tcp(TCP_ACK | TCP_PSH, "GET /generate_204 HTTP/1.1\r\nHost: connectivitycheck.gstatic.com\r\nConnection: close\r\n\r\n");
    } else if (ck.nat == CK_WAIT && now - ck.t_nat >= 1000u) {   /* the router itself first (NAT-PMP), then who is behind it */
        ck.t_nat = now;
        if (now - ck.t0 < 2500u) {
            b[0] = b[1] = 0;
            ck_udp(host[H_GW].ip, 5351, b, 2);
        } else
            (void)raw_send(0x01010101u, 1, 2, b, icmp_echo(b, ck.id, 1));
    }
}
static int32_t ck_row(int32_t y, const char *name, const char *right, int warn, const char *sub)
{
    cv_text(6, y, &FONT_M, name, T_TEXT);
    big_right(234, y, right, warn ? T_WARN : !right[0] || right[0] == '.' ? T_DIM : T_GOOD);
    cv_text(6, y + 24, &FONT_B, sub, T_LAB);
    return y + 45;
}
static void page_check(void)
{
    char t[40], s[72], *p = s;
    uint32_t i;
    int32_t y = TOP_H + 3;
    int bad = ck.n > 1u || ck.portal == CK_BAD || ck.nat == CK_BAD;
    head("Network check", ck.done ? "done" : "asking ...", T_GOOD);
    for (i = 0, s[0] = 0; i < ck.n && i < 2u; i++)
        p = put_ip(put(p, i ? ", " : ""), ck.srv[i]);
    put(put_int(put(t, ck.n > 1u ? "! " : ""), ck.n), "");
    y = ck_row(y, "Address servers", ck.n ? t : ck.done ? "none heard" : "...", ck.n > 1u, ck.n ? s : "who hands out addresses (DHCP)");
    y = ck_row(y, "Login page", ck.portal == CK_GOOD ? "no" : ck.portal == CK_BAD ? "! yes" : ck.portal ? "no answer" : "...", ck.portal == CK_BAD,
               ck.portal == CK_BAD ? "something answers in its place" : ck.portal == CK_NONE ? "blocked, or no internet" : "as in hotels");
    if (ck.beyond)
        put_ip(put(t, ck.pmp ? "outside it: " : "behind it: "), ck.beyond);
    else
        put(t, ck.done ? "the router does not say" : "a router behind the router");
    y = ck_row(y, "Second router", ck.nat == CK_GOOD ? "no" : ck.nat == CK_BAD ? shared_ip(ck.beyond) ? "shared" : ck.pmp ? "! yes" : "! maybe" : ck.nat ? "unknown" : "...",
               ck.nat == CK_BAD, t);
    cv_rect(0, 163, 240, 1, T_LINE);
    cv_text(6, 167, &FONT_M, !ck.done && !bad ? "Checking ..." : bad ? "! Look at this" : "Nothing odd", bad ? T_WARN : ck.done ? T_GOOD : T_LAB);
    cv_text(6, 194, &FONT_B, ck.n > 1u ? "only one should give out addresses" : ck.portal == CK_BAD ? "log in with a phone or computer first" :
            ck.nat == CK_BAD ? shared_ip(ck.beyond) ? "your provider shares one address" : "port forwarding needs both routers" : "", T_LAB);
    foot(0, "HOME: back");
}
