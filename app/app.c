/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Leadline: the access points heard, strongest first, with channel, security and signal, and a sonar ping for each as
 * it is heard: the stronger, the higher and louder. It only listens: no network is joined and nothing is saved.
 * SELECT picks a row, PLAY freezes the list, REC held pings the picked one only, OCT- turns the sound off and on.
 * Part of fm1-base's unity build, after the platform (gfx.c is in scope). */
#define NET_MAX 48u                      /* networks kept; the weakest makes room */
#define OLD_MS 6000u                     /* not heard for this long: shown dim */
#define GONE_MS 30000u                   /* and this long: dropped */
#define PING_MS 1000u                    /* a network pings once in this time at most (a round of the channels: 2 s) */
#define TRACK_MS 90u                     /* the tracked one at nearly every beacon heard (they come each 100 ms) */
#define ROWS 7
#define ROW_H 25

static void wc_scan_clear(void);         /* device/wifi_own.c: its table holds 12, so it is emptied every frame here */

struct net {
    struct plat_wifi_ap ap;
    int16_t dbm16;                       /* the signal, smoothed, in 1/16 dBm */
    uint32_t heard, pinged;              /* ms */
};
static struct net nets[NET_MAX];
static uint32_t n_nets;
static struct {
    uint32_t btn, sorted, drawn;
    int32_t sel, top;
    uint8_t frozen, quiet;
    uint8_t track, track_id[6];          /* REC held: the one that pings */
} ui;

/* ---- the Wi-Fi record: in RAM only */
static uint8_t wifi_rec[PLAT_WIFI_STORE_SIZE];
uint8_t *app_wifi_store(void) { return wifi_rec; }
void app_wifi_store_dirty(void) {}

/* ---- the pings: the main loop queues them, the render plays one every 70 ms at most (a busy office is a tune) */
#define VOICES 8u
#define PQ 16u                           /* a power of two; a full queue drops the ping */
#define PING_GAP 12u                     /* blocks between two pings */
#define STEPS 16                         /* C4 .. C7, pentatonic */
static struct { uint32_t ph, inc, env, amp, at; } voice[VOICES];   /* env: Q24 */
static volatile uint8_t pq[PQ], pq_in, pq_out, mute;
static uint32_t ping_gap;
#ifdef PLAT_HOST
static uint32_t host_queued;
static int32_t host_peak;
#endif

static void ping(int32_t dbm)            /* -95 .. -35 dBm over the steps */
{
    int32_t k = (dbm + 95) * (STEPS - 1) / 60;
#ifdef PLAT_HOST
    host_queued++;
#endif
    if (mute || (uint8_t)(pq_in - pq_out) >= PQ)
        return;
    pq[pq_in & (PQ - 1u)] = (uint8_t)(k < 0 ? 0 : k >= STEPS ? STEPS - 1 : k);
    pq_in++;
}
static void ping_start(uint32_t k)
{
    static const uint32_t INC[5] = {25480122u, 28600470u, 32102942u, 38177039u, 42852281u};   /* C4 D4 E4 G4 A4 at 44.1 kHz */
    uint32_t i, v = 0;
    for (i = 1; i < VOICES; i++)         /* a free one, else the quietest */
        if (voice[i].env < voice[v].env)
            v = i;
    voice[v].inc = INC[k % 5u] << (k / 5u);
    voice[v].ph = 0;
    voice[v].env = 1u << 24;
    voice[v].amp = 10u + 2u * k;         /* (70 ms apart, the loudest together reach half scale) */
    voice[v].at = 0;
}
void app_init(void) {}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i, v;
    if (mute)
        pq_out = pq_in;
    if (ping_gap)
        ping_gap--;
    else if (pq_out != pq_in) {
        ping_start(pq[pq_out & (PQ - 1u)]);
        pq_out++;
        ping_gap = PING_GAP;
    }
    for (i = 0; i < n; i++) {
        int32_t s = 0;
        for (v = 0; v < VOICES; v++) {
            int32_t x, y;
            if (!voice[v].env)
                continue;
            x = (int32_t)voice[v].ph >> 16;                      /* a sine from two parabolas */
            y = x * (32768 - (x < 0 ? -x : x)) >> 13;
            y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;
            y = y * (int32_t)(voice[v].env >> 9) >> 15;
            if (voice[v].at < 64u)                               /* 1.5 ms in: no click */
                y = y * (int32_t)voice[v].at++ >> 6;
            s += y * (int32_t)voice[v].amp;
            voice[v].ph += voice[v].inc;
            voice[v].env -= voice[v].env >> 13;                  /* falls to a third in 0.19 s */
            if (voice[v].env < 1u << 14)
                voice[v].env = 0;
        }
        s = mute ? 0 : (s >> 4) * (int32_t)(master_q12 >> 4) / 16;
#ifdef PLAT_HOST
        if (s > host_peak)
            host_peak = s;
#endif
        lr[2 * i] = lr[2 * i + 1] = s;
    }
}
void app_panic(void)
{
    uint32_t v;
    for (v = 0; v < VOICES; v++)
        voice[v].env = 0;
    pq_out = pq_in;
}
void app_say(const char *a, const char *b) { (void)a, (void)b; }

/* ---- the networks */
static void net_ping(struct net *n, int fresh, uint32_t now)
{
    if (ui.track && memcmp(n->ap.bssid, ui.track_id, 6))
        return;
    if (!fresh && now - n->pinged < (ui.track ? TRACK_MS : PING_MS))
        return;
    n->pinged = now;
    ping((n->dbm16 - 8) / 16);
}
static void net_hear(const struct plat_wifi_ap *a, uint32_t now)
{
    uint32_t i, at = NET_MAX;
    for (i = 0; i < n_nets; i++)
        if (!memcmp(nets[i].ap.bssid, a->bssid, 6)) {
            nets[i].ap = *a;
            nets[i].dbm16 = (int16_t)(nets[i].dbm16 + (a->rssi * 16 - nets[i].dbm16) / 2);
            nets[i].heard = now;
            net_ping(&nets[i], 0, now);
            return;
        }
    if (n_nets < NET_MAX) {
        at = n_nets++;
    } else {
        int32_t weak = a->rssi * 16;
        for (i = 0; i < n_nets; i++)
            if (nets[i].dbm16 < weak) {
                weak = nets[i].dbm16;
                at = i;
            }
        if (at == NET_MAX)
            return;
    }
    nets[at].ap = *a;
    nets[at].dbm16 = (int16_t)(a->rssi * 16);
    nets[at].heard = now;
    net_ping(&nets[at], 1, now);
}
static void nets_sort(uint32_t now)      /* once a second: drop the gone ones, strongest first, the cursor follows its network */
{
    uint8_t cur[6] = {0};
    uint32_t i, j;
    int had = ui.sel > 0 && ui.sel < (int32_t)n_nets;   /* (on the top row it stays on the strongest) */
    if (ui.track) {
        memcpy(cur, ui.track_id, 6);
        had = 1;
    } else if (had)
        memcpy(cur, nets[ui.sel].ap.bssid, 6);
    for (i = 0; i < n_nets;)
        if (now - nets[i].heard > GONE_MS)
            nets[i] = nets[--n_nets];
        else
            i++;
    for (i = 1; i < n_nets; i++) {
        struct net x = nets[i];
        for (j = i; j > 0u && nets[j - 1u].dbm16 < x.dbm16; j--)
            nets[j] = nets[j - 1u];
        nets[j] = x;
    }
    for (i = 0; had && i < n_nets; i++)
        if (!memcmp(nets[i].ap.bssid, cur, 6))
            ui.sel = (int32_t)i;
}
static void harvest(uint32_t now)
{
    struct plat_wifi_ap a;
    int i;
    for (i = 0; plat_wifi_found_ap(i, &a); i++)
        net_hear(&a, now);
    if (i)
        wc_scan_clear();
}

/* ---- the screen */
#define C_TEAL RGB(79, 209, 197)
#define C_ORANGE RGB(255, 138, 61)
#ifdef PLAT_WEB
#define LOGO_TEXT "leadline demo"
#else
#define LOGO_TEXT "leadline"
#endif
static char *put(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}
static char *put_int(char *d, int32_t v)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0)
        *d++ = '-';
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) != 0u);
    while (n)
        *d++ = t[--n];
    *d = 0;
    return d;
}
static int32_t dbm(const struct net *n) { return (n->dbm16 - 8) / 16; }
static const char *sec_name(uint32_t s) { return s == PLAT_WIFI_SEC_OPEN ? "open" : s == PLAT_WIFI_SEC_PSK ? "WPA2" : "other"; }
static void text_right(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x - text_w(&FONT_XS, s), y, &FONT_XS, s, c); }

static void draw_row(int32_t r, uint32_t now)
{
    int32_t i = ui.top + r, w, v, k;
    char t[36];
    cv_begin(240, ROW_H, C_BLACK);
    if (i < (int32_t)n_nets) {
        const struct net *n = &nets[i];
        int old = !ui.frozen && now - n->heard > OLD_MS;
        uint16_t c = old ? C_DIM : dbm(n) >= -60 ? C_TEAL : dbm(n) >= -75 ? C_ORANGE : C_GRAY;
        if (i == ui.sel)
            cv_rect(0, 0, 240, ROW_H - 2, C_LINE);
        for (k = 0; k < n->ap.ssid_len && k < 32; k++)
            t[k] = n->ap.ssid[k] >= 32u && n->ap.ssid[k] < 127u ? (char)n->ap.ssid[k] : '?';
        t[k] = 0;
        while (k > 1 && text_w(&FONT_XS, t) > 138)   /* too long: cut, two dots */
            put(t + --k - 1, "..");
        cv_text(6, 3, &FONT_XS, t, old ? C_DIM : C_WHITE);
        put_int(t, n->ap.ch);
        text_right(174, 3, t, old ? C_DIM : C_GRAY);
        put_int(t, dbm(n));
        text_right(234, 3, t, c);
        v = dbm(n) + 95;                 /* the bar: -95 .. -30 dBm */
        w = (v < 0 ? 0 : v > 65 ? 65 : v) * 228 / 65;
        cv_rect(6, ROW_H - 5, w, 2, c);
    }
    cv_blit(0, (uint32_t)(36 + r * ROW_H));
}
static void draw(uint32_t now)
{
    static const char HEX[] = "0123456789ABCDEF";
    char t[48], *p;
    int32_t r;
    int st = plat_wifi_state();
    if (ui.sel >= (int32_t)n_nets)
        ui.sel = n_nets ? (int32_t)n_nets - 1 : 0;
    if (ui.sel < ui.top)
        ui.top = ui.sel;
    if (ui.sel >= ui.top + ROWS)
        ui.top = ui.sel - ROWS + 1;
    if (ui.top > 0 && ui.top + ROWS > (int32_t)n_nets)
        ui.top = (int32_t)n_nets > ROWS ? (int32_t)n_nets - ROWS : 0;
    cv_begin(240, 36, C_BLACK);
    cv_text(6, 2, &FONT_XS, LOGO_TEXT, C_TEAL);
    p = put_int(t, (int32_t)n_nets);
    put(p, n_nets == 1u ? " network" : " networks");
    text_right(234, 2, st == WIFI_FAILED ? "radio failed" : st < WIFI_ON && !n_nets ? "starting radio" : ui.frozen ? "frozen" : t,
               st == WIFI_FAILED || ui.frozen ? C_ORANGE : C_GRAY);
    cv_text(6, 19, &FONT_XS, "name", C_DIM);
    if (mute || ui.track)
        cv_text(70, 19, &FONT_XS, mute ? "sound off" : "tracking", C_ORANGE);
    text_right(174, 19, "ch", C_DIM);
    text_right(234, 19, "dBm", C_DIM);
    cv_rect(0, 34, 240, 1, C_LINE);
    cv_blit(0, 0);
    for (r = 0; r < ROWS; r++)
        draw_row(r, now);
    cv_begin(240, 240 - 36 - ROWS * ROW_H, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    if (ui.sel < (int32_t)n_nets) {      /* the picked one: its address and security */
        const struct net *n = &nets[ui.sel];
        for (r = 0, p = t; r < 6; r++) {
            *p++ = HEX[n->ap.bssid[r] >> 4];
            *p++ = HEX[n->ap.bssid[r] & 15u];
            *p++ = r < 5 ? ':' : 0;
        }
        cv_text(6, 8, &FONT_XS, t, C_GRAY);
        text_right(234, 8, sec_name(n->ap.sec), n->ap.sec == PLAT_WIFI_SEC_OPEN ? C_ORANGE : C_GRAY);
    }
    cv_blit(0, (uint32_t)(36 + ROWS * ROW_H));
}

#ifdef PLAT_HOST
/* made-up access points, for the tests, the screenshot and the browser's demo (there is no radio there) */
static void crowd(uint32_t count, uint32_t wobble)
{
    static const char *const NAME[] = {"Harbour Office", "Guest", "workshop-iot", "Boathouse 2.4", "printer-setup",
                                       "A very long network name indeed", "Crew", "lighthouse", "Galley", "Dock 7"};
    static const uint8_t CH[] = {1, 6, 11, 6, 3, 1, 11, 13, 6, 9};
    struct plat_wifi_ap a;
    uint32_t i;
    for (i = 0; i < count; i++) {
        memset(&a, 0, sizeof a);
        a.bssid[0] = 2;
        a.bssid[5] = (uint8_t)i;
        a.ch = CH[i % 10u];
        a.sec = (uint8_t)(i % 10u == 1u ? PLAT_WIFI_SEC_OPEN : i % 10u == 3u ? PLAT_WIFI_SEC_OTHER : PLAT_WIFI_SEC_PSK);
        a.rssi = (int8_t)(-41 - (int)i * 9 / 10 - (int)(i % 10u) * 3 + (wobble ? (int)((wobble * 7u + i * 5u) % 9u) - 4 : 0));
        a.ssid_len = (uint8_t)strlen(NAME[i % 10u]);
        memcpy(a.ssid, NAME[i % 10u], a.ssid_len);
        net_hear(&a, plat_ms());
    }
}
#endif

/* ---- input and the main loop */
static void input(void)
{
    uint32_t btn = plat_buttons(), down = btn & ~ui.btn;
    int32_t e = plat_enc(EN_SELECT);
    ui.btn = btn;
    if (down >> B_PLAY & 1u)
        ui.frozen = (uint8_t)!ui.frozen;
    if (down >> B_OCTDN & 1u)
        mute = (uint8_t)!mute;
    if ((down >> B_REC & 1u) && ui.sel < (int32_t)n_nets) {
        memcpy(ui.track_id, nets[ui.sel].ap.bssid, 6);
        ui.track = 1;
    }
    if (!(btn >> B_REC & 1u))
        ui.track = 0;
    if (e && !ui.track) {
        ui.sel += e;
        ui.sel = ui.sel < 0 ? 0 : ui.sel >= (int32_t)n_nets ? (n_nets ? (int32_t)n_nets - 1 : 0) : ui.sel;
        ui.drawn = 0;
    }
    plat_leds(btn | (ui.frozen ? 0u : 1u << B_PLAY) | (mute ? 0u : 1u << B_OCTDN), 0);
}
void app_input_only(void) { input(); }
void app_ui_init(void)
{
    plat_wifi_mode(WIFI_MODE_MAN);       /* the radio up, nothing joined */
    lcd_fill(0, 0, 240, 240, C_BLACK);
}
void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    if (!ui.quiet && plat_wifi_state() >= WIFI_ON && plat_wifi_state() != WIFI_FAILED) {
        plat_ble_enable(0);              /* the radio is up: Bluetooth stops advertising, the radio is the scan's */
        ui.quiet = 1;
    }
    plat_wifi_scanning(!ui.frozen);
    if (!ui.frozen) {
        harvest(now);
        if (now - ui.sorted >= 1000u) {
            ui.sorted = now;
#ifdef PLAT_WEB
            crowd(14u, now / 1000u + 1u);
#endif
            nets_sort(now);
        }
    }
    if (!ui.drawn || now - ui.drawn >= 200u) {
        ui.drawn = now ? now : 1u;
        draw(now);
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "nets"))
        *got = (int)n_nets;
    else if (!strcmp(what, "sel"))
        *got = (int)ui.sel;
    else if (!strcmp(what, "frozen"))
        *got = ui.frozen;
    else if (!strcmp(what, "top_dbm"))
        *got = n_nets ? (int)dbm(&nets[0]) : 0;
    else if (!strcmp(what, "queued")) {  /* the pings asked for since the last time */
        *got = (int)host_queued;
        host_queued = 0;
    } else if (!strcmp(what, "sounding")) {   /* any sound since the last time */
        *got = host_peak > 1000;
        host_peak = 0;
    } else if (!strcmp(what, "crowd")) {
        host_queued = 0;
        crowd(60u, 0);
        *got = (int)n_nets;
    } else
        return 0;
    return 1;
}
#endif
