/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* One network from the list: what it says of itself, and its access points. And once joined, the radio link itself:
 * how often a packet had to be sent again (the radio's own counts, over its last ten seconds). */
static struct { struct net n; int32_t sel, top, asel; } nw;
static void nw_open(const struct net *n)
{
    nw.n = *n;
    nw.sel = nw.top = nw.asel = 0;
    page_go(P_NETW);
}
static int nw_same(const struct net *n) { return nw.n.ap.ssid_len && n->ap.ssid_len == nw.n.ap.ssid_len && !memcmp(n->ap.ssid, nw.n.ap.ssid, n->ap.ssid_len); }
static int32_t nw_points(void)
{
    uint32_t i;
    int32_t k = 0;
    for (i = 0; i < count[0]; i++)
        k += nw_same(&list[0][i]);
    return k;
}
static const char *gen_text(uint32_t g) { return g == 7u ? "Wi-Fi 7" : g == 6u ? "Wi-Fi 6" : g == 4u ? "Wi-Fi 4" : "before Wi-Fi 4"; }
static const char *maker_of(const uint8_t *m) { return m[0] & 2u ? 0 : oui_name(m); }   /* (a made-up address has none) */
static char *put_chan(char *p, const struct net *n) { return put(put_int(put(p, "channel "), n->ap.ch), n->ap.wide ? ", 40 MHz" : ", 20 MHz"); }
static void page_netw(void)
{
    char t[64], c[16], *p;
    const char *m;
    uint32_t i;
    int32_t k, y, pts = nw_points();
    for (i = 0; i < count[0]; i++)
        if (!memcmp(list[0][i].ap.bssid, nw.n.ap.bssid, 6))
            nw.n = list[0][i];           /* (fresh; the last of it when it is gone) */
    put(put_int(t, dbm(&nw.n)), " dBm");
    head("Network", plat_ms() - nw.n.heard > OLD_MS ? "not heard now" : t, T_GOOD);
    ssid_text(t, nw.n.ap.ssid, nw.n.ap.ssid_len);
    fit(t, &FONT_M, 228);
    cv_text(6, 25, &FONT_M, nw.n.ap.ssid_len ? t : "(hidden)", nw.n.ap.ssid_len ? T_TEXT : T_LAB);
    cv_text(6, 51, &FONT_B, sec_text(nw.n.x.sec), nw.n.x.sec & (SC_WPA2 | SC_WPA3 | SC_ENT) ? T_GOOD : T_WARN);
    text_right(234, 51, gen_text(nw.n.x.gen), T_LAB);
    put_chan(t, &nw.n);
    cv_text(6, 69, &FONT_B, t, T_LAB);
    if ((m = maker_of(nw.n.ap.bssid)) != 0)
        text_right(234, 69, m, T_LAB);
    if (nw.n.x.load) {
        p = put(put_int(t, nw.n.x.stations), nw.n.x.stations == 1u ? " device, air " : " devices, air ");
        put(put_int(p, (nw.n.x.util * 100 + 127) / 255), "% busy");
    } else
        put_mac(t, nw.n.ap.bssid);
    cv_text(6, 87, &FONT_B, t, nw.n.x.load && nw.n.x.util > 128u ? T_WARN : T_LAB);
    if (nw.n.x.wps)
        text_right(234, 87, "! WPS on", T_WARN);
    cv_rect(0, 107, 240, 1, T_LINE);
    for (k = 0, y = 111; k < 2; k++) {
        struct row r = {k ? "Access points" : "Connect", c, k ? "every place it is sent from" : "to measure it from inside", 0, T_TEXT, T_GOOD, -1};
        c[0] = 0;
        if (k)
            put_int(c, pts);
        else if (!nw.n.ap.ssid_len || nw.n.ap.sec != PLAT_WIFI_SEC_PSK) {
            r.c = T_DIM;
            r.sub = nw.n.ap.ssid_len ? "only WPA2 with a password" : "not without its name";
        }
        y = row_draw(y, k == nw.sel, &r);
    }
    foot("open", "HOME: back");
}
static void page_points(void)            /* walk around: the strongest is on top, and where none is strong there is a gap */
{
    char t[40], a[48], b[24], c[16];
    int32_t n = nw_points(), k = 0, y = TOP_H;
    uint32_t i, now = plat_ms();
    nw.asel = clamp(nw.asel, 0, n ? n - 1 : 0);
    nw.top = window_top(nw.top, nw.asel, n, ROWS);
    ssid_text(t, nw.n.ap.ssid, nw.n.ap.ssid_len);
    fit(t, &FONT_B, 130);
    put(put_int(a, n), n == 1 ? " place" : " places");
    head(t, a, T_GOOD);
    for (i = 0; i < count[0]; i++) {
        const struct net *w = &list[0][i];
        struct row r = {t, c, a, b, 0, 0, 0};
        int32_t v = dbm(w) + 95;
        const char *m;
        if (!nw_same(w) || k++ < nw.top || k > nw.top + ROWS)
            continue;
        put_mac(t, w->ap.bssid);
        put_int(c, dbm(w));
        put_chan(a, w);
        b[0] = 0;
        if (w->x.load)
            put(put_int(b, w->x.stations), " devices");
        else if ((m = maker_of(w->ap.bssid)) != 0)
            put(b, m);
        r.c = now - w->heard > OLD_MS ? T_DIM : T_TEXT;
        r.rc = now - w->heard > OLD_MS ? T_DIM : dbm(w) >= -70 ? T_GOOD : T_WARN;
        r.bar = (v < 0 ? 0 : v > 65 ? 65 : v) * 228 / 65;
        y = row_draw(y, k - 1 == nw.asel, &r);
    }
    more(nw.top, n, ROWS, TOP_H);
    if (!n)
        cv_text(8, 100, &FONT_M, "Not heard now", T_LAB);
    foot(0, "HOME: back");
}
#ifdef PLAT_HOST
static uint32_t host_retry;              /* the simulator: percent sent again */
static int radio_quality(struct plat_wifi_quality *q)
{
    memset(q, 0, sizeof *q);
    q->rssi = -58, q->tx = 50, q->secs = 10;
    q->retried = (uint16_t)(host_retry / 2u);
    return 1;
}
#else
static int radio_quality(struct plat_wifi_quality *q) { return plat_wifi_quality(q); }
#endif
static void page_radio(void)
{
    struct plat_wifi_quality q;
    struct plat_wifi_ap a;
    char t[48];
    const char *m, *v, *w = "";
    int ok = radio_quality(&q), warn = 1;
    uint32_t again = q.tx ? (q.retried * 100u + q.tx / 2u) / q.tx : 0u, lost = q.tx ? (q.lost * 100u + q.tx / 2u) / q.tx : 0u;
    head("Radio", "last 10 s", T_GOOD);
    cv_text(6, 28, &FONT_M, "Signal", T_TEXT);
    put(put_int(t, q.rssi), " dBm");
    big_right(234, 28, q.rssi ? t : "...", !q.rssi ? T_DIM : q.rssi >= -70 ? T_GOOD : T_WARN);
    cv_text(6, 56, &FONT_M, "Sent again", T_TEXT);
    put(put_int(t, (int32_t)again), "%");
    big_right(234, 56, q.tx ? t : "...", !q.tx ? T_DIM : again > 25u ? T_WARN : T_GOOD);
    cv_text(6, 84, &FONT_M, "Never arrived", T_TEXT);
    put(put_int(t, (int32_t)lost), "%");
    big_right(234, 84, q.tx ? t : "...", !q.tx ? T_DIM : lost > 2u ? T_WARN : T_GOOD);
    put(put_int(put(t, "of "), q.tx), " packets");
    cv_text(6, 113, &FONT_B, t, T_LAB);
    memset(&a, 0, sizeof a);
    if (plat_wifi_joining(&a)) {
        put_mac(t, a.bssid);
        cv_text(6, 133, &FONT_B, t, T_LAB);
        if ((m = maker_of(a.bssid)) != 0)
            text_right(234, 133, m, T_LAB);
        put_int(put(t, "channel "), a.ch);
        text_right(234, 113, t, T_LAB);
    }
    if (!ok || q.secs < 3u || q.tx < 8u)
        v = "Measuring ...", warn = 0;
    else if (q.rssi && q.rssi < -75)
        v = "Too far away", w = "closer, or another access point";
    else if (lost > 2u || again > 25u)
        v = "Noise on the air", w = "the signal is fine: try another channel";
    else
        v = "The radio is fine", w = "slow? then it is behind the router", warn = 0;
    cv_rect(0, 158, 240, 1, T_LINE);
    put(put(t, warn ? "! " : ""), v);
    cv_text(6, 164, &FONT_M, t, warn ? T_WARN : w[0] ? T_GOOD : T_LAB);
    cv_text(6, 192, &FONT_B, w, T_LAB);
    foot(0, "HOME: back");
}
