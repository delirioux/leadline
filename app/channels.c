/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Where it is crowded: an arc for each network, as high as it is strong and as wide as the band it takes (20 MHz is four
 * channels, 40 MHz eight), and which of 1, 6 and 11 is the quietest. KNOB 1 picks one: its name, channel and width. */
static struct { uint8_t on, id[6]; } ch_pick;
static int32_t chan_at(void)             /* the picked one's place in the list, -1 none (or gone) */
{
    uint32_t i;
    for (i = 0; ch_pick.on && i < count[0]; i++)
        if (!memcmp(list[0][i].ap.bssid, ch_pick.id, 6))
            return (int32_t)i;
    return -1;
}
static void chan_turn(int32_t turn)      /* strongest first; before the first: none */
{
    int32_t i;
    if (!turn)
        return;
    i = clamp(chan_at() + turn, -1, (int32_t)count[0] - 1);
    ch_pick.on = i >= 0;
    if (i >= 0)
        memcpy(ch_pick.id, list[0][i].ap.bssid, 6);
}
static uint32_t chan_best(uint32_t cost[14])
{
    uint32_t i, c, b;
    memset(cost, 0, 14u * sizeof cost[0]);
    for (i = 0; i < count[0]; i++) {
        int32_t v = dbm(&list[0][i]) + 95, w40 = list[0][i].ap.wide, mid = list[0][i].ap.ch + 2 * w40;
        uint32_t w = 1u << (v < 0 ? 0 : v > 66 ? 11 : v / 6);
        for (c = 1; c <= 13u; c++) {
            int32_t d = (int32_t)c - mid;
            d = (d < 0 ? -d : d) - (w40 ? 2 : 0);   /* (40 MHz: full strength two channels further) */
            if (d < 5)
                cost[c] += w * (d > 0 ? 5u - (uint32_t)d : 6u);
        }
    }
    b = cost[6] < cost[1] ? 6u : 1u;
    return cost[11] < cost[b] ? 11u : b;
}
#define CH_X(c2) (4 + ((c2) + 2) * 29 / 4)   /* c2: twice a channel; -1 .. 15 over the screen's width */
#define CH_Y 150
static void chan_arc(const struct net *n, uint16_t c, int fill)
{
    int32_t mid = CH_X(2 * (n->ap.ch + 2 * n->ap.wide)), r = n->ap.wide ? 58 : 29, x, y0 = CH_Y - 1, h = (dbm(n) + 100) * 116 / 70;
    h = h > 116 ? 116 : h < 5 ? 5 : h;
    for (x = -r; x <= r; x++) {
        int32_t y = CH_Y - 1 - h * (r * r - x * x) / (r * r), t = y < y0 ? y : y0, b = y < y0 ? y0 : y;
        if (fill)
            cv_rect(mid + x, y, 1, CH_Y - y, T_SEL);
        cv_rect(mid + x, t, 1, b - t + 2 > CH_Y - t ? CH_Y - t : b - t + 2, c);   /* (down to the last one's: no gaps) */
        y0 = y;
    }
}
static void page_channels(void)
{
    uint32_t cost[14], best = chan_best(cost), now = plat_ms(), c;
    int32_t i, at = chan_at();
    char t[48];
    put(put_int(t, (int32_t)count[0]), " networks");
    head("Channels", t, T_GOOD);
    if (at >= 0 && list[0][at].ap.ch <= 13u)
        chan_arc(&list[0][at], T_SEL, 1);
    for (i = (int32_t)count[0] - 1; i >= 0; i--)   /* the strongest on top */
        if (i != at && list[0][i].ap.ch <= 13u)
            chan_arc(&list[0][i], at >= 0 || now - list[0][i].heard > OLD_MS ? T_DIM : list[0][i].ap.wide ? T_WARN : T_GOOD, 0);
    if (at >= 0 && list[0][at].ap.ch <= 13u)
        chan_arc(&list[0][at], list[0][at].ap.wide ? T_WARN : T_GOOD, 0);
    cv_rect(0, CH_Y, 240, 1, T_LINE);
    for (c = 1; c <= 13u; c++) {
        int32_t x = CH_X(2 * (int32_t)c);
        if (c == 10u || c == 12u)        /* (no room: two digits each) */
            continue;
        put_int(t, (int32_t)c);
        if (c == best && count[0])
            cv_rect(x - 9, 153, 18, 17, T_GOOD);
        cv_text(x - text_w(&FONT_B, t) / 2, 153, &FONT_B, t, c == best && count[0] ? TH.on : T_LAB);
    }
    if (at >= 0) {
        const struct net *n = &list[0][at];
        ssid_text(t, n->ap.ssid, n->ap.ssid_len);
        fit(t, &FONT_M, 228);
        cv_text(6, 172, &FONT_M, t, n->ap.wide ? T_WARN : T_GOOD);
        put(put_int(put(put_int(put(t, "channel "), n->ap.ch), n->ap.wide ? ", 40 MHz, " : ", 20 MHz, "), dbm(n)), " dBm");
        cv_text(6, 197, &FONT_B, t, T_LAB);
    } else if (count[0]) {
        put_int(put(t, "Best: channel "), (int32_t)best);
        cv_text(6, 172, &FONT_M, t, T_GOOD);
        cv_text(6, 197, &FONT_B, "20 MHz", T_GOOD);
        cv_text(66, 197, &FONT_B, "40 MHz", T_WARN);
        text_right(234, 197, "KNOB 1: which", T_LAB);
    } else
        cv_text(6, 172, &FONT_M, "Listening ...", T_LAB);
    foot(0, "HOME: back");
}
