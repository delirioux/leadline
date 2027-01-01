/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* The long test: runs by itself from the moment a network is joined. Every interruption is kept with when, how long and
 * where: the Wi-Fi gone, the router silent, or the line beyond it. The network is joined again by itself (app.c). */
#define LT_MAX 32u
enum { LT_OK, LT_ROUTER, LT_LINE, LT_WIFI };
static const char *const LT_NAME[] = {"", "router", "line", "Wi-Fi"};
static struct {
    uint32_t start, from, sent[H_CMP], lost[H_CMP], n, longest;   /* n: interruptions in all; longest: seconds */
    uint8_t run[H_CMP], seen[H_CMP], now, longest_kind;   /* run: lost in a row; seen: it did answer once */
    struct { uint32_t at, s; uint8_t kind; } ev[LT_MAX];   /* at: ms of its start; s: seconds, of the one going on so far */
    int32_t top;
} lt;
static void lt_start(void)
{
    memset(&lt, 0, sizeof lt);
    lt.start = plat_ms();
}
static uint32_t lt_since(uint32_t ms) { return (plat_ms() - ms) / 1000u; }
static void lt_state(uint32_t kind, uint32_t ago)   /* what is wrong from now on, since ago ms */
{
    uint32_t i = (lt.n - 1u) % LT_MAX;
    if (lt.now) {                        /* the one going on: its length */
        lt.ev[i].s = lt_since(lt.ev[i].at);
        if (lt.ev[i].s >= lt.longest) {
            lt.longest = lt.ev[i].s;
            lt.longest_kind = lt.now;
        }
    }
    if (kind == lt.now)
        return;
    lt.now = (uint8_t)kind;
    if (kind) {
        i = lt.n++ % LT_MAX;
        lt.ev[i].at = plat_ms() - ago;
        lt.ev[i].kind = (uint8_t)kind;
        lt.ev[i].s = ago / 1000u;
    }
}
static void lt_result(uint32_t h, int answered)   /* one question's end */
{
    if (h >= H_CMP)
        return;
    lt.sent[h]++;
    if (answered) {
        lt.run[h] = 0;
        lt.seen[h] = 1;
    } else {
        lt.lost[h]++;
        lt.run[h] += lt.run[h] < 255u;
    }
    {   /* three in a row; one that never answered does not count (a network may block it) */
        int r = lt.seen[H_GW] && lt.run[H_GW] >= 3u, c = lt.seen[H_CF], g = lt.seen[H_GG],
            o = (c || g) && (!c || lt.run[H_CF] >= 3u) && (!g || lt.run[H_GG] >= 3u);
        lt_state(r && (o || !(c || g)) ? LT_ROUTER : o ? LT_LINE : LT_OK, 3000u);
    }
}
static char *put_time(char *d, uint32_t s)   /* 12 s, 3 min, 1:23 h */
{
    if (s < 100u)
        return put(put_int(d, (int32_t)s), " s");
    if (s < 6000u)
        return put(put_int(d, (int32_t)(s / 60u)), " min");
    d = put_int(d, (int32_t)(s / 3600u));
    d = put(d, s / 60u % 60u < 10u ? ":0" : ":");
    return put(put_int(d, (int32_t)(s / 60u % 60u)), " h");
}
static char *lt_says(char *t)            /* "3 interruptions" */
{
    if (!lt.n)
        return put(t, "No interruptions");
    return put(put_int(t, (int32_t)lt.n), lt.n == 1u ? " interruption" : " interruptions");
}
static void page_long(void)
{
    char t[48], *p;
    int32_t i, n = lt.n < LT_MAX ? (int32_t)lt.n : (int32_t)LT_MAX, y;
    put_time(put(t, "for "), lt_since(lt.start));
    head("Long test", t, T_GOOD);
    lt_says(t);
    cv_text(6, 27, &FONT_M, t, lt.n ? T_WARN : T_GOOD);
    if (lt.n) {
        p = put_time(put(t, "the longest "), lt.longest);
        put(put(p, ", the "), LT_NAME[lt.longest_kind]);
    } else
        put(t, "leave it here as long as you like");
    cv_text(6, 53, &FONT_B, t, T_LAB);
    cv_rect(0, 74, 240, 1, T_LINE);
    lt.top = clamp(lt.top, 0, n > 5 ? n - 5 : 0);
    for (i = lt.top, y = 78; i < n && i < lt.top + 5; i++, y += 27) {   /* the newest first */
        uint32_t k = (lt.n - 1u - (uint32_t)i) % LT_MAX;
        int going = !i && lt.now;
        cv_text(6, y, &FONT_M, LT_NAME[lt.ev[k].kind], T_TEXT);
        put_time(t, lt.ev[k].s);
        big_right(140, y, t, going ? T_WARN : T_TEXT);
        if (going)
            put(t, "now");
        else
            put(put_time(t, lt_since(lt.ev[k].at)), " ago");
        text_right(232, y + 5, t, T_LAB);
    }
    more(lt.top, n, 5, 78);
    foot(0, "HOME: back");
}
