/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* The report: what was measured, as plain text in a QR code for a phone to read. It goes nowhere by itself. */
#include "qr.c"
static uint32_t report_n;
static char *rep_host(char *p, uint32_t h)
{
    struct qs s;
    q_stats(h, &s);
    p = put(put(p, HOST_NAME[h]), ": ");
    if (!s.n)
        return put(p, "no answer\n");
    p = put(put_int(p, (int32_t)s.mean), " ms, jitter ");
    p = put(put_int(p, (int32_t)s.jitter), ", loss ");
    return put(put_int(p, (int32_t)q_loss(&s)), "%\n");
}
static void report_make(void)
{
    static char t[640];
    char n[33], *p = t;
    const char *a, *b;
    (void)q_verdict(&a, &b);
    ssid_text(n, ent.ap.ssid, ent.ap.ssid_len);
    p = put(put(put(p, "Leadline\n"), n), " (ch ");
    p = put(put_int(put(put_int(p, ent.ap.ch), ", "), plat_wifi_rssi()), " dBm)\n");
    p = put(put(p, a), b[0] ? ": " : "\n");
    if (b[0])
        p = put(put(p, b), "\n");
    p = rep_host(rep_host(rep_host(p, H_GW), H_CF), H_GG);
    p = put(lt_says(p), " in ");
    p = put(put_time(p, lt_since(lt.start)), "\n");
    if (lt.n)
        p = put(put(put(put_time(put(p, "Longest "), lt.longest), " ("), LT_NAME[lt.longest_kind]), ")\n");
    if (dv.n)
        p = put(put_int(put(p, "Devices: "), (int32_t)dv.n), "\n");
    p = put(put_ip(put(p, "IP "), my_addr()), ", router ");
    p = put(put_ip(p, host[H_GW].ip), ", DNS ");
    p = put_ip(p, lan.dns);
    if (lan.ext)
        p = put_ip(put(p, "\nOutside "), lan.ext);
    report_n = (uint32_t)(p - t);
    (void)qr_make((const uint8_t *)t, report_n > 425u ? 425u : report_n);
}
static void page_report(void)
{
    int32_t x, y, k = 232 / (qr_n + 6), o = (240 - qr_n * k) / 2;   /* black on white whatever the theme: phones want it so */
    cv_rect(0, 0, 240, 240, 0xFFFF);
    for (y = 0; y < qr_n; y++)
        for (x = 0; x < qr_n; x++)
            if (qr_m[y][x] & 1u)
                cv_rect(o + x * k, o + y * k, k, k, 0);
}
