/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* One Bluetooth device: who made it, how often it says something, and its signal over the last minute. */
static struct { struct net n; int8_t g[60]; uint32_t at, t; } bd;
static void bd_open(const struct net *n)
{
    memset(&bd, 0, sizeof bd);
    bd.n = *n;
    page_go(P_BTD);
}
static void bd_poll(uint32_t now)        /* a point a second; 0: not heard */
{
    uint32_t i;
    if (ui.page != P_BTD || now - bd.t < 1000u)
        return;
    bd.t = now;
    for (i = 0; i < count[1]; i++)
        if (!memcmp(list[1][i].ap.bssid, bd.n.ap.bssid, 6) && list[1][i].x.view == bd.n.x.view)
            bd.n = list[1][i];
    bd.g[bd.at] = (int8_t)(now - bd.n.heard < 3000u ? clamp(dbm(&bd.n) + 96, 1, 62) : 0);
    bd.at = (bd.at + 1u) % 60u;
}
static const char *addr_text(const struct net *n)   /* what kind of address: a changing one can't be followed for long */
{
    uint32_t top = n->ap.bssid[0] >> 6;
    return n->x.view == V_CLASSIC || !n->x.rnd ? "fixed address" : top == 3u ? "own address" : "changing address";
}
static void page_btdev(void)
{
    const struct net *n = &bd.n;
    const char *k = n->x.view == V_CLASSIC ? cod_text(n->x.cod) : KIND[n->ap.ch].name, *m;
    char t[48], *p;
    uint32_t i, gap = n->x.gap;
    head("Device", ui.track ? "following" : addr_text(n), T_BT);
    ssid_text(t, n->ap.ssid, n->ap.ssid_len);
    fit(t, &FONT_M, 228);
    cv_text(6, 25, &FONT_M, n->ap.sec == BT_NAMED ? t : k, n->ap.sec == BT_NAMED ? T_TEXT : T_LAB);
    if (n->ap.sec == BT_NAMED && n->ap.ch)
        cv_text(6, 51, &FONT_B, k, T_LAB);
    else if (n->x.view == V_CLASSIC)
        cv_text(6, 51, &FONT_B, "ready to pair", T_LAB);
    if ((!n->x.rnd && (m = oui_name(n->ap.bssid)) != 0) || (m = n->x.company && KIND[n->x.company].tag != TAG ? KIND[n->x.company].name : 0) != 0)
        if (m != k)
            text_right(234, 51, m, T_LAB);
    put_mac(t, n->ap.bssid);
    cv_text(6, 69, &FONT_B, t, T_LAB);
    put_time(put(t, "seen "), (n->heard - n->x.first) / 1000u);
    text_right(234, 69, t, KIND[n->ap.ch].tag == TAG && n->heard - n->x.first > TAG_LONG_MS ? T_WARN : T_LAB);
    if (n->x.view != V_CLASSIC) {
        if (!gap)
            put(t, "how often: listening ...");
        else if (gap < 75u)
            put(t, "speaks many times a second");
        else {                           /* in tenths of a second */
            gap = (gap + 50u) / 100u;
            gap = gap ? gap : 1u;
            p = put_int(put(t, "speaks every "), (int32_t)(gap / 10u));
            *p++ = '.';
            put(put_int(p, (int32_t)(gap % 10u)), " s");
        }
        cv_text(6, 87, &FONT_B, t, T_LAB);
        if (n->x.fixed)
            text_right(234, 87, "can't connect", T_LAB);
    }
    cv_rect(0, 107, 240, 1, T_LINE);
    for (i = 0; i < 60u && n->x.view != V_CLASSIC; i++) {
        int32_t h = bd.g[(bd.at + i) % 60u] * 96 / 62;
        if (h)
            cv_rect((int32_t)i * 4, 208 - h, 3, h, i == 59u ? T_TEXT : T_BT);
    }
    if (n->x.view == V_CLASSIC)
        cv_text(6, 140, &FONT_B, "a classic device gives no signal to follow", T_LAB);
    foot(n->x.view == V_CLASSIC ? 0 : ui.track ? "stop" : "follow by ear", "HOME: back");
}
