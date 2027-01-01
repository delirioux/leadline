/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Leadline: the access points heard, strongest first, with channel, security and signal, and a sonar ping for each as
 * it is heard: the stronger, the higher and louder. SEQ joins the picked network (pages.c, lan.c): its addresses and
 * the quality of the way to the gateway and outside. Nothing is saved: the FM-1 forgets it all when it goes off.
 * HOME changes to the Bluetooth devices that make themselves known (BLE), by name where they give one, and back.
 * SELECT picks a row, PLAY freezes the list, REC held pings the picked one only, OCT- turns the sound off and on.
 * Part of fm1-base's unity build, after the platform (gfx.c is in scope). */
#define NET_MAX 48u                      /* networks kept; the weakest makes room */
#define OLD_MS 6000u                     /* not heard for this long: shown dim */
#define GONE_MS 30000u                   /* and this long: dropped */
#define PING_MS 1000u                    /* a network pings once in this time at most (a round of the channels: 2 s) */
#define BT_PING_MS 3000u                 /* a Bluetooth device says itself many times a second */
#define TRACK_MS 90u                     /* the tracked one at nearly every beacon heard (they come each 100 ms) */
#define ROWS 5
#define ROW_H 36
#define TOP_H 24

static void wc_scan_clear(void);         /* device/wifi_own.c: its table holds 12, so it is emptied every frame here */

struct net {
    struct plat_wifi_ap ap;
    int16_t dbm16;                       /* the signal, smoothed, in 1/16 dBm */
    uint32_t heard, pinged;              /* ms */
};
/* a Bluetooth device is kept as one too: ap.bssid its address, ssid its name, ch its maker or kind (KIND), sec how
 * well it is known (BT_*), rssi its signal on the same -95 .. -35 scale: relative, the radio gives no dBm for it */
enum { BT_UNKNOWN, BT_KIND, BT_NAMED };
static struct net list[2][NET_MAX];      /* Wi-Fi, Bluetooth */
static uint32_t count[2];
#define nets list[ui.bt]
#define n_nets count[ui.bt]
enum { P_WIFI, P_BT, P_ENTRY, P_NET, P_LAN, P_QUAL, P_COMP };
static struct {
    uint8_t page, joined;                /* joined: an address, the measuring runs */
    uint32_t lost_t;                     /* the network went: said for a moment */
    uint32_t btn, sorted, drawn;
    int32_t sel, top;
    uint8_t frozen, quiet;
    uint8_t bt, bt_on, bt_asked;         /* the Bluetooth list; its scan runs; Bluetooth switched on for it */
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

static void tick_sound(uint32_t h, uint32_t ms);
/* ---- the networks */
static void net_ping(struct net *n, int fresh, uint32_t now)
{
    if (ui.track && memcmp(n->ap.bssid, ui.track_id, 6))
        return;
    if (!fresh && now - n->pinged < (ui.track ? TRACK_MS : ui.bt ? BT_PING_MS : PING_MS))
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

/* ---- Bluetooth: what a device says of itself (Core Specification Supplement, Part A) */
static const struct { uint16_t id; uint8_t service; const char *name; } KIND[] = {
    {0, 0, "unnamed"}, {0x004C, 0, "Apple device"}, {0x0006, 0, "Microsoft device"}, {0x0075, 0, "Samsung device"},
    {0x00E0, 0, "Google device"}, {0x0087, 0, "Garmin device"}, {0x009E, 0, "Bose device"}, {0x012D, 0, "Sony device"},
    {0x0057, 0, "Harman device"}, {0x00C4, 0, "LG device"}, {0x0059, 0, "Nordic device"}, {0x02E5, 0, "Espressif device"},
    {0x1812, 1, "keyboard or mouse"}, {0x180D, 1, "heart rate sensor"}, {0xFEED, 1, "Tile tracker"},
    {0xFD5A, 1, "Samsung tracker"}, {0xFE0F, 1, "Hue light"}, {0xFE2C, 1, "Fast Pair device"},
};
static uint32_t kind_find(uint32_t id, uint32_t service)
{
    uint32_t i;
    for (i = 1; i < sizeof KIND / sizeof KIND[0]; i++)
        if (KIND[i].id == id && KIND[i].service == service)
            return i;
    return 0;
}
void app_ble_device_keys(const struct plat_ble_keys *k) { (void)k; }   /* (nothing is ever paired) */
void app_ble_scan_report(const uint8_t *pdu, uint32_t n, uint32_t rssi)   /* main loop */
{
    struct plat_wifi_ap a;
    uint32_t i, k, end, weak;
    if (!ui.bt || ui.frozen || n < 8u || pdu[1] < 6u || 2u + pdu[1] > n)
        return;
    memset(&a, 0, sizeof a);
    for (i = 0; i < 6u; i++)
        a.bssid[i] = pdu[7u - i];
    weak = (rssi & 63u) + (rssi >> 8 & 63u);     /* (ble_scan.c ble_scan_strength: more is weaker) */
    a.rssi = (int8_t)(rssi ? -35 - (int)(weak * 60u / 126u) : -95);
    for (i = 8, end = 2u + pdu[1]; i + 1u < end && pdu[i]; i += 1u + pdu[i]) {
        uint32_t len = pdu[i], type = pdu[i + 1u];
        const uint8_t *d = pdu + i + 2u;
        if (i + 1u + len > end)
            break;
        len--;
        if ((type == 0x08u || type == 0x09u) && len && d[0]) {
            a.ssid_len = (uint8_t)(len > 32u ? 32u : len);
            memcpy(a.ssid, d, a.ssid_len);
            a.sec = BT_NAMED;
        } else if (type == 0xFFu && len >= 2u && !a.ch) {
            a.ch = (uint8_t)kind_find((uint32_t)d[0] | (uint32_t)d[1] << 8, 0);
        } else if (type == 0x02u || type == 0x03u || (type == 0x16u && len >= 2u)) {
            for (k = 0; k + 2u <= (type == 0x16u ? 2u : len); k += 2u) {
                uint32_t f = kind_find((uint32_t)d[k] | (uint32_t)d[k + 1u] << 8, 1);
                if (f)
                    a.ch = (uint8_t)f;           /* (what it is says more than who made it) */
            }
        }
    }
    if (a.ch && a.sec < BT_KIND)
        a.sec = BT_KIND;
    for (i = 0; i < n_nets; i++)                 /* what it said before stays: the name is in one packet of several */
        if (!memcmp(nets[i].ap.bssid, a.bssid, 6)) {
            const struct plat_wifi_ap *o = &nets[i].ap;
            if (!a.ch)
                a.ch = o->ch;
            if (o->sec == BT_NAMED && a.sec != BT_NAMED) {
                a.ssid_len = o->ssid_len;
                memcpy(a.ssid, o->ssid, sizeof a.ssid);
            }
            if (o->sec > a.sec)
                a.sec = o->sec;
            break;
        }
    net_hear(&a, plat_ms());
}
static void page_go(uint32_t page)
{
    int bt = page == P_BT;
    ui.page = (uint8_t)page;
    ui.drawn = 0;
    ui.track = ui.frozen = 0;
    if (bt == ui.bt)
        return;
    ui.bt = (uint8_t)bt;
    ui.sel = ui.top = 0;
    if (bt) {
        plat_wifi_scanning(0);           /* (its round ends first: bt_poll) */
    } else {
        plat_ble_scan(0);
        plat_ble_enable(0);
        ui.bt_on = ui.bt_asked = 0;
        if (!ui.joined)
            wc_scan_clear();
    }
}
static void bt_poll(void)                /* one radio: the Bluetooth scan starts once the Wi-Fi round is over */
{
    if (ui.bt_on || plat_wifi_state() < WIFI_ON || plat_wifi_step() == WIFI_STEP_SCAN)
        return;
    if (!ui.bt_asked) {
        plat_ble_enable(1);
        ui.bt_asked = 1;
    }
    plat_ble_scan(1);
    ui.bt_on = plat_ble_device() == BLE_DEV_SCANNING;
}

/* ---- the screen */
#define C_TEAL RGB(79, 209, 197)
#define C_ORANGE RGB(255, 138, 61)
#define C_BLUE RGB(96, 165, 250)         /* the Bluetooth page's own */
#define HOLD (ui.frozen || (ui.joined && !ui.bt))   /* the list stands still */
#ifdef PLAT_WEB
#define LOGO_TEXT (ui.bt ? "bluetooth demo" : "wi-fi demo")
#else
#define LOGO_TEXT (ui.bt ? "bluetooth" : "wi-fi")
#endif
static char *put(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}
static int32_t text_len(const char *s)   /* (the FM-1 build has no strlen) */
{
    int32_t n = 0;
    while (s[n])
        n++;
    return n;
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
/* two sizes, both to be read at arm's length: FONT_M (24) for what matters, FONT_B (16, bold) for the rest */
#define C_LAB RGB(190, 190, 198)
static void text_right(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x - text_w(&FONT_B, s), y, &FONT_B, s, c); }
static void big_right(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x - text_w(&FONT_M, s), y, &FONT_M, s, c); }

static uint32_t my_addr(void);
#include "lan.c"
static void page_go(uint32_t page);
#include "pages.c"
#include "devices.c"

static void draw_row(int32_t r, uint32_t now)
{
    int32_t i = ui.top + r, w, v, k;
    char t[36];
    cv_begin(240, ROW_H, C_BLACK);
    if (i < (int32_t)n_nets) {
        const struct net *n = &nets[i];
        int old = !HOLD && now - n->heard > OLD_MS;
        uint16_t c = old ? C_DIM : ui.bt ? C_BLUE : dbm(n) >= -60 ? C_TEAL : dbm(n) >= -75 ? C_ORANGE : C_GRAY;
        if (i == ui.sel)
            cv_rect(0, 0, 240, ROW_H - 2, C_LINE);
        ssid_text(t, n->ap.ssid, n->ap.ssid_len);
        k = text_len(t);
        if (ui.bt && n->ap.sec != BT_NAMED)
            k = (int32_t)(put(t, KIND[n->ap.ch].name) - t);
        while (k > 1 && text_w(&FONT_M, t) > 176)   /* too long: cut, two dots */
            put(t + --k - 1, "..");
        cv_text(6, 2, &FONT_M, t, old ? C_DIM : ui.bt && n->ap.sec != BT_NAMED ? C_LAB : C_WHITE);
        put_int(t, ui.bt ? (dbm(n) + 95) * 100 / 60 : dbm(n));
        big_right(234, 2, t, c);
        v = dbm(n) + 95;                 /* the bar: -95 .. -30 dBm */
        w = (v < 0 ? 0 : v > 65 ? 65 : v) * 228 / 65;
        cv_rect(6, ROW_H - 7, w, 3, c);
    }
    cv_blit(0, (uint32_t)(TOP_H + r * ROW_H));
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
    cv_begin(240, TOP_H, C_BLACK);
    cv_text(6, 3, &FONT_B, LOGO_TEXT, ui.bt ? C_BLUE : C_TEAL);
    p = put_int(t, (int32_t)n_nets);
    put(put(p, ui.bt ? " device" : " network"), n_nets == 1u ? "" : "s");
    {
        int bad = st == WIFI_FAILED && plat_wifi_fail() == WIFI_FAIL_RADIO, gone = ui.lost_t && now - ui.lost_t < 5000u;
        text_right(234, 3, bad ? "radio failed" : gone ? "network lost" : ui.joined && !ui.bt ? "joined" :
                   st < WIFI_ON && !n_nets ? "starting radio" : ui.frozen ? "frozen" : ui.track ? "tracking" : mute ? "sound off" : t,
                   bad || gone || ui.frozen || ui.track || mute ? C_ORANGE : C_LAB);
    }
    cv_rect(0, TOP_H - 2, 240, 1, C_LINE);
    cv_blit(0, 0);
    for (r = 0; r < ROWS; r++)
        draw_row(r, now);
    cv_begin(240, 240 - TOP_H - ROWS * ROW_H, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    if (ui.sel < (int32_t)n_nets) {      /* the picked one: its address, channel and security */
        const struct net *n = &nets[ui.sel];
        for (r = 0, p = t; r < 6; r++) {
            *p++ = HEX[n->ap.bssid[r] >> 4];
            *p++ = HEX[n->ap.bssid[r] & 15u];
            *p++ = r < 5 ? ':' : 0;
        }
        cv_text(6, 10, &FONT_B, t, C_LAB);
        if (!ui.bt) {
            p = put(put_int(put(t, "ch "), n->ap.ch), "  ");
            put(p, sec_name(n->ap.sec));
            text_right(234, 10, t, n->ap.sec == PLAT_WIFI_SEC_OPEN ? C_ORANGE : C_LAB);
        } else if (n->ap.sec == BT_NAMED && n->ap.ch)
            text_right(234, 10, KIND[n->ap.ch].name, C_LAB);
    }
    cv_blit(0, (uint32_t)(TOP_H + ROWS * ROW_H));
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

#ifdef PLAT_HOST
static void bt_crowd(uint32_t wobble)    /* made-up devices, as the packets they would send */
{
    static const uint8_t AD[][24] = {    /* the length, then the AD structures */
        {17, 2, 1, 6, 13, 9, 'D', 'e', 's', 'k', ' ', 's', 'p', 'e', 'a', 'k', 'e', 'r'},
        {7, 2, 1, 6, 3, 0xFF, 0x4C, 0},
        {19, 3, 3, 0x12, 0x18, 14, 9, 'P', 'o', 'c', 'k', 'e', 't', ' ', 'k', 'e', 'y', 'b', '.', '.'},
        {4, 3, 3, 0xED, 0xFE},
        {4, 3, 0xFF, 6, 0},
        {3, 2, 1, 6},
        {15, 3, 3, 0x0D, 0x18, 10, 8, 'C', 'h', 'e', 's', 't', 0xE2, 0x80, 0x99, 's'},
        {4, 200, 9, 'x', 'y'},           /* (a broken one: longer than its packet) */
    };
    uint8_t pdu[40];
    uint32_t i;
    for (i = 0; i < sizeof AD / sizeof AD[0]; i++) {
        memset(pdu, 0, sizeof pdu);
        pdu[1] = (uint8_t)(6u + AD[i][0]);
        pdu[2] = (uint8_t)i;
        pdu[7] = 0xC0;
        memcpy(pdu + 8, AD[i] + 1, AD[i][0]);
        app_ble_scan_report(pdu, 8u + AD[i][0], 1u + 5u * i + (wobble * 7u + i * 5u) % 9u);
    }
}
#endif

/* ---- a joined network */
#ifdef PLAT_WEB
static uint8_t demo_net;                 /* the browser: PLAY on the password page joins a made-up network */
static uint32_t my_addr(void) { return demo_net ? 0xC0A83214u : 0u; }
static int net_up(void) { return demo_net |= ent.joining; }
#else
static uint32_t my_addr(void) { return plat_wifi_addr(); }
static int net_up(void) { return plat_wifi_state() == WIFI_CONNECTED; }
#endif
static void tick_sound(uint32_t h, uint32_t ms)   /* an answer heard: a steady beat is a good line */
{
    if (ui.page == P_COMP || (ui.page == P_QUAL && h == lan.sel))
        ping(-40 - (int32_t)(ms > 100u ? 50u : ms / 2u));
}
static void net_leave(void)
{
#ifdef PLAT_WEB
    demo_net = ent.joining = 0;
#endif
    plat_wifi_leave();
    lan_stop();
    dev_stop();
    ui.joined = 0;
    wc_scan_clear();
    page_go(P_WIFI);
}
static void net_poll(void)
{
    entry_poll();
    if (!ui.joined && ent.joining && net_up()) {
        ui.joined = 1;
        ent.joining = 0;
        entry_wipe();
        lan_start();
        dev_start();
        if (ui.page == P_ENTRY)
            page_go(P_NET);
    } else if (ui.joined && !net_up()) {
        uint32_t t = plat_ms();
        net_leave();
        ui.lost_t = t ? t : 1u;
    }
    if (ui.joined && !ui.bt)             /* (the Bluetooth page has the radio to itself: the measuring waits) */
        lan_poll();
    if (ui.joined && ui.page == P_LAN) {
        if (!dv.round && !dv.running)    /* the first time here */
            dev_scan();
        dev_poll();
    }
}

/* ---- input and the main loop */
static void home_next(void)              /* HOME: Wi-Fi, Bluetooth; joined: and the network, its devices, the quality, the three compared */
{
    page_go(ui.page == P_ENTRY ? P_WIFI : ui.page == P_WIFI ? P_BT : ui.page == P_BT && ui.joined ? P_NET :
            ui.page == P_NET ? P_LAN : ui.page == P_LAN ? P_QUAL : ui.page == P_QUAL ? P_COMP : P_WIFI);
}
static void list_input(uint32_t btn, uint32_t down, int32_t e)
{
    if (down >> B_PLAY & 1u)
        ui.frozen = (uint8_t)!ui.frozen;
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
    if ((down >> B_SEQ & 1u) && !ui.bt) {
        if (ui.joined)
            page_go(P_NET);
        else if (ui.sel < (int32_t)n_nets && plat_wifi_state() >= WIFI_ON) {
            entry_open(&nets[ui.sel].ap);
            page_go(P_ENTRY);
        }
    }
}
static void input(void)
{
    uint32_t btn = plat_buttons(), down = btn & ~ui.btn, k, lit;
    int32_t e[NE], any = 0;
    for (k = 0; k < NE; k++)
        any |= e[k] = plat_enc((int)k);
    ui.btn = btn;
    if ((down >> B_OCTDN & 1u) && ui.page != P_ENTRY)   /* (there it is the small letters) */
        mute = (uint8_t)!mute;
    if (down >> B_HOME & 1u) {
        if (ui.page == P_ENTRY) {
            if (ent.joining)
                plat_wifi_leave();
            entry_wipe();
        }
        home_next();
    } else if (ui.page == P_ENTRY) {
        entry_input(down, e);
    } else if (ui.page <= P_BT) {
        list_input(btn, down, e[EN_SELECT]);
    } else if (ui.page == P_NET && (down >> B_SEQ & 1u)) {
        net_leave();
    } else if (ui.page == P_QUAL && e[EN_SELECT]) {
        lan.sel = (uint8_t)clamp((int32_t)lan.sel + e[EN_SELECT], 0, host[H_DEV].ip ? H_DEV : H_GG);
    } else if (ui.page == P_LAN) {
        dev_input(down, e[EN_SELECT]);
    }
    if (down || any)
        ui.drawn = 0;
    if (ui.page == P_ENTRY)
        lit = ent.set == 0 ? 1u << B_OCTDN : ent.set == 1 ? 1u << B_OCTUP : 0u;
    else
        lit = mute ? 0u : 1u << B_OCTDN;
    if (ui.page == P_ENTRY ? entry_ready() : ui.page <= P_BT && !HOLD)
        lit |= 1u << B_PLAY;
    if (ui.page == P_LAN)
        lit |= 1u << B_PLAY;
    if (ui.page == P_ENTRY || ui.page == P_NET || ui.page == P_WIFI || ui.page == P_LAN)
        lit |= 1u << B_SEQ;
    plat_leds(btn | lit, 0);
}
void app_input_only(void)
{
    input();
    net_poll();
}
void app_ui_init(void)
{
    plat_wifi_mode(WIFI_MODE_MAN);       /* the radio up, nothing joined */
    lcd_fill(0, 0, 240, 240, C_BLACK);
}
void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    net_poll();
    if (ui.bt)
        bt_poll();
    else if (!ui.quiet && plat_wifi_state() >= WIFI_ON && plat_wifi_state() != WIFI_FAILED) {
        plat_ble_enable(0);              /* the radio is up: Bluetooth stops advertising, the radio is the scan's */
        ui.quiet = 1;
    }
    plat_wifi_scanning(ui.page == P_WIFI && !HOLD);
    if (ui.page <= P_BT && !HOLD) {
        if (!ui.bt)
            harvest(now);
        if (now - ui.sorted >= 1000u) {
            ui.sorted = now;
#ifdef PLAT_WEB
            if (ui.bt)
                bt_crowd(now / 1000u);
            else
                crowd(14u, now / 1000u + 1u);
#endif
            nets_sort(now);
        }
    }
    if ((!ui.drawn || now - ui.drawn >= 200u) && !lan_busy()) {
        ui.drawn = now ? now : 1u;
        if (ui.page <= P_BT)
            draw(now);
        else
            page_draw(ui.page == P_ENTRY ? page_entry : ui.page == P_NET ? page_net : ui.page == P_LAN ? page_devices : ui.page == P_QUAL ? page_quality : page_compare);
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "nets"))
        *got = (int)n_nets;
    else if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "devices"))
        *got = (int)dv.n;
    else if (!strcmp(what, "device_names")) {
        uint32_t i;
        for (i = 0, *got = 0; i < dv.n; i++)
            *got += dev[i].know > N_MAKER;
    } else if (!strcmp(what, "picked"))    /* the character picked */
        *got = CHARS[ent.set][ent.at];
    else if (!strcmp(what, "muted"))
        *got = mute;
    else if (!strcmp(what, "typed"))     /* the password's length */
        *got = (int)ent.n;
    else if (!strcmp(what, "outside"))   /* the last byte of the address outside */
        *got = (int)(lan.ext & 255u);
    else if (!strncmp(what, "grade", 5))
        *got = q_grade((uint32_t)(what[5] - '0') % HOSTS);
    else if (!strncmp(what, "slow", 4)) {   /* slowN: host N answers after 250 ms from now on; deadN: never */
        host_ms[(uint32_t)(what[4] - '0') % HOSTS] = 250;
        *got = 1;
    } else if (!strncmp(what, "dead", 4)) {
        host_ms[(uint32_t)(what[4] - '0') % HOSTS] = 0;
        *got = 1;
    } else if (!strcmp(what, "sel"))
        *got = (int)ui.sel;
    else if (!strcmp(what, "frozen"))
        *got = ui.frozen;
    else if (!strcmp(what, "top_dbm"))
        *got = n_nets ? (int)dbm(&nets[0]) : 0;
    else if (!strcmp(what, "queued")) {  /* the pings asked for since the last time */
        *got = (int)host_queued;
        host_queued = 0;
    } else if (!strcmp(what, "bt_crowd")) {
        bt_crowd(0);
        *got = (int)n_nets;
    } else if (!strcmp(what, "named")) {
        uint32_t i;
        for (i = 0, *got = 0; i < n_nets; i++)
            *got += nets[i].ap.sec == BT_NAMED;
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
