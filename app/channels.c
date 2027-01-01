/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Where it is crowded: the strongest network on each channel, how many there are, and which of 1, 6 and 11 is the quietest.
 * A network is 20 MHz wide and a channel 5, so one is heard on the four on each side of it too, less and less. */
static uint32_t chan_best(uint32_t cost[14])
{
    uint32_t i, c, b;
    memset(cost, 0, 14u * sizeof cost[0]);
    for (i = 0; i < count[0]; i++) {
        int32_t v = dbm(&list[0][i]) + 95, ch = list[0][i].ap.ch;
        uint32_t w = 1u << (v < 0 ? 0 : v > 66 ? 11 : v / 6);
        for (c = 1; c <= 13u; c++) {
            int32_t d = (int32_t)c - ch;
            d = d < 0 ? -d : d;
            if (d < 5)
                cost[c] += w * (d ? 5u - (uint32_t)d : 6u);
        }
    }
    b = cost[6] < cost[1] ? 6u : 1u;
    return cost[11] < cost[b] ? 11u : b;
}
static void page_channels(void)
{
    uint32_t cost[14], best = chan_best(cost), c, i;
    char t[40];
    put(put_int(t, (int32_t)count[0]), " networks");
    head("Channels", t, T_GOOD);
    for (c = 1; c <= 13u; c++) {
        int32_t x = 5 + ((int32_t)c - 1) * 18, h, top = -100;
        uint32_t n = 0;
        for (i = 0; i < count[0]; i++)
            if (list[0][i].ap.ch == c) {
                n++;
                top = dbm(&list[0][i]) > top ? dbm(&list[0][i]) : top;
            }
        h = n ? (top + 100) * 100 / 70 : 0;
        h = h > 104 ? 104 : n && h < 4 ? 4 : h;
        cv_rect(x, 148 - h, 14, h, c == best ? T_GOOD : c == 1u || c == 6u || c == 11u ? T_BT : T_DIM);
        if (n) {
            put_int(t, (int32_t)n);
            cv_text(x + 7 - text_w(&FONT_B, t) / 2, 130 - h, &FONT_B, t, T_TEXT);
        }
        put_int(t, (int32_t)c);
        if (c == best)
            cv_rect(x - 2, 151, 18, 18, T_GOOD);
        cv_text(x + 7 - text_w(&FONT_B, t) / 2, 152, &FONT_B, t, c == best ? TH.on : T_LAB);
    }
    cv_rect(0, 148, 240, 1, T_LINE);
    if (count[0]) {
        put_int(put(t, "Best: channel "), (int32_t)best);
        cv_text(6, 172, &FONT_M, t, T_GOOD);
        cv_text(6, 197, &FONT_B, "of 1, 6 and 11, the three that fit", T_LAB);
    } else
        cv_text(6, 172, &FONT_M, "Listening ...", T_LAB);
    foot(0, "HOME: back");
}
