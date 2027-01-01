/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Leadline: what is on the air, and how good the network is. Three things to know: KNOB 1 (or SELECT) chooses, SEQ is
 * OK, HOME goes back; the foot of each page says what SEQ does, and only the buttons that do something are lit.
 *   the main page   not joined: Wi-Fi and Bluetooth, counted live; joined: the verdict on the network, and the way on
 *   lists           Wi-Fi (SEQ joins), Bluetooth (SEQ follows one by ear); each ping the stronger, the higher
 *   joined          lan.c measures, devices.c finds the devices, pages.c draws
 *   system          theme, sound, brightness: kept in flash. The network and its password never are.
 * Part of fm1-base's unity build, after the platform (gfx.c is in scope). */
#include "look.c"
#include "beacon.c"
#define NET_MAX 48u                      /* networks kept; the weakest makes room */
#define OLD_MS 6000u                     /* not heard for this long: shown dim */
#define GONE_MS 30000u                   /* and this long: dropped */
#define PING_MS 1000u                    /* a network pings once in this time at most (a round of the channels: 2 s) */
#define BT_PING_MS 3000u                 /* a Bluetooth device says itself many times a second */
#define TRACK_MS 90u                     /* the tracked one at nearly every beacon heard (they come each 100 ms) */
#define HOLD_MS 5000u                    /* a list stands still this long after KNOB 1 turned */
#define CALM 96                          /* 6 dB, in 1/16: a place up only for who is clearly stronger */
#define ROWS 5

static void wc_scan_clear(void);         /* device/wifi_own.c: its table holds 12, so it is emptied every frame here */

struct info {                            /* what else is known of it */
    uint8_t sec, gen, wps, load, util;   /* Wi-Fi: beacon.c */
    uint16_t stations;
    uint8_t view, rnd, fixed, company, conn, peer[6];   /* Bluetooth: V_*; a random address; takes no connection; its maker (KIND);
                                          * a request's: to connect, and to whom */
    uint32_t cod, first, said, gap, low, low_t;   /* the class of a classic one; first heard; the time between two packets */
};
struct net {
    struct plat_wifi_ap ap;
    struct info x;
    int16_t dbm16;                       /* the signal, smoothed, in 1/16 dBm */
    uint32_t heard, pinged;              /* ms */
};
/* a Bluetooth device is kept as one too: ap.bssid its address, ssid its name, ch its maker or kind (KIND), sec how
 * well it is known (BT_*), rssi its signal on the same -95 .. -35 scale: relative, the radio gives no dBm for it */
enum { BT_UNKNOWN, BT_KIND, BT_NAMED };
enum { V_NEAR, V_TAGS, V_CLASSIC, V_ASK, VIEWS };   /* the Bluetooth page's lists, by KNOB 2 */
#define TAG_LONG_MS 600000u              /* a tracker with us this long: said in orange */
static struct net list[2][NET_MAX];      /* Wi-Fi, Bluetooth */
static uint32_t count[2];
#define nets list[ui.bt]
#define n_nets count[ui.bt]
enum { P_HOME, P_WIFI, P_BT, P_ENTRY, P_NET, P_LAN, P_QUAL, P_COMP, P_SYS, P_ABOUT,
       P_CHAN, P_DEV, P_TESTS, P_LONG, P_DNS, P_ROUTE, P_PORTS, P_REPORT,
       P_NETW, P_POINTS, P_RADIO, P_CHECK, P_BTD };
static struct {
    uint8_t page, joined, relink;                /* joined: an address, the measuring runs; relink: the network went, joined again when it is back */
    uint32_t relink_t;
    uint32_t lost_t;                     /* the network went: said for a moment */
    uint32_t btn, sorted, drawn;
    int32_t sel, top, hsel, htop, ssel, tsel, dsel;  /* the lists', the main, system, tests and device page's */
    uint32_t turn_t;                     /* the main page: since when the radio is on this one */
    uint8_t quiet, held;                 /* held: KNOB 1 chose in this list, at hold_t */
    uint32_t hold_t;
    uint8_t view, classic;               /* V_*; the classic search has the radio */
    uint8_t bt, bt_on, bt_asked;         /* the Bluetooth list; its scan runs; Bluetooth switched on for it */
    uint8_t track_ch;                    /* its channel: the scan stays there, so it pings at every beacon */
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
static volatile uint8_t pq[PQ], pq_in, pq_out;
#define mute set.silent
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
    voice[v].amp = 4u + k * 2u / 3u;     /* (1.0: 9 dB softer than it was) */
    voice[v].at = 0;
}
void app_init(void) { set_load(); }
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
            voice[v].env -= voice[v].env >> (11u + set.ping);    /* falls to a third in 0.05, 0.09 or 0.19 s */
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
static int front(const struct net *n);   /* in the list on screen: those come first */
static uint32_t shown(void)
{
    uint32_t i;
    for (i = 0; i < n_nets && front(&nets[i]); i++)
        ;
    return i;
}
static void net_ping(struct net *n, int fresh, uint32_t now)
{
    if (ui.page != P_WIFI && ui.page != P_BT && !(ui.page == P_BTD && ui.track))
        return;                          /* (the main page counts in silence) */
    if (ui.bt && ui.page == P_BT && !front(n))
        return;
    if (ui.track && memcmp(n->ap.bssid, ui.track_id, 6))
        return;
    if (!fresh && now - n->pinged < (ui.track ? TRACK_MS : ui.bt ? BT_PING_MS : PING_MS))
        return;
    n->pinged = now;
    ping((n->dbm16 - 8) / 16);
}
static struct net *net_hear(const struct plat_wifi_ap *a, uint32_t now)   /* 0: no room for it */
{
    uint32_t i, at = NET_MAX;
    for (i = 0; i < n_nets; i++)
        if (!memcmp(nets[i].ap.bssid, a->bssid, 6)) {
            nets[i].ap = *a;
            nets[i].dbm16 = (int16_t)(nets[i].dbm16 + (a->rssi * 16 - nets[i].dbm16) / (ui.bt && !ui.track ? 4 : 2));   /* (Bluetooth jumps about) */
            nets[i].heard = now;
            net_ping(&nets[i], 0, now);
            return &nets[i];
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
            return 0;
    }
    memset(&nets[at].x, 0, sizeof nets[at].x);
    nets[at].x.first = now;
    nets[at].ap = *a;
    nets[at].dbm16 = (int16_t)(a->rssi * 16);
    nets[at].heard = now;
    net_ping(&nets[at], 1, now);
    return &nets[at];
}
static void nets_sort(uint32_t now)      /* once a second: drop the gone ones, strongest first, the cursor follows its network */
{
    uint8_t cur[6] = {0};
    uint32_t i, j;
    int had = (ui.sel > 0 || ui.held) && ui.sel < (int32_t)n_nets;   /* (until the knob turns it stays on the strongest) */
    if (ui.track) {
        memcpy(cur, ui.track_id, 6);
        had = 1;
    } else if (had)
        memcpy(cur, nets[ui.sel].ap.bssid, 6);
    for (i = j = 0; i < n_nets; i++)     /* (the order of the others stays) */
        if (now - nets[i].heard <= GONE_MS) {
            if (i != j)
                nets[j] = nets[i];
            j++;
        }
    n_nets = j;
    for (i = 1; i < n_nets; i++) {
        struct net x = nets[i];
        for (j = i; j > 0u && (front(&nets[j - 1u]) == front(&x) ? nets[j - 1u].dbm16 + CALM <= x.dbm16 : front(&x)); j--)
            nets[j] = nets[j - 1u];
        nets[j] = x;
    }
    for (i = 0; had && i < n_nets; i++)
        if (!memcmp(nets[i].ap.bssid, cur, 6))
            ui.sel = (int32_t)i;
}
static uint8_t hearing;                  /* the scan runs for a list */
void app_wifi_beacon(const uint8_t *f, uint32_t len, const struct plat_wifi_ap *a)   /* main loop: each beacon heard */
{
    struct beacon b;
    struct net *n;
    if (!hearing || ui.bt)
        return;
    beacon_read(f, len, &b);
    if (!b.ok || (n = net_hear(a, plat_ms())) == 0)
        return;
    n->x.sec = b.sec;
    n->x.gen = b.gen;
    n->x.wps = b.wps;
    n->x.load = b.load;
    n->x.util = b.util;
    n->x.stations = b.stations;
}

/* ---- Bluetooth: what a device says of itself (Core Specification Supplement, Part A) */
enum { MAKER, SERVICE, APPLE, TAG };   /* by the company, by a service, by Apple's own type; a tag: a tracker, found by its service */
static const struct { uint16_t id; uint8_t tag; const char *name; } KIND[] = {
    {0, MAKER, "unnamed"}, {0x004C, MAKER, "Apple"}, {0x0006, MAKER, "Microsoft"}, {0x0075, MAKER, "Samsung"},
    {0x00E0, MAKER, "Google"}, {0x0087, MAKER, "Garmin"}, {0x009E, MAKER, "Bose"}, {0x012D, MAKER, "Sony"},
    {0x0057, MAKER, "Harman"}, {0x00C4, MAKER, "LG"}, {0x0059, MAKER, "Nordic"}, {0x02E5, MAKER, "Espressif"},
    {0x1812, SERVICE, "keyboard or mouse"}, {0x180D, SERVICE, "heart rate sensor"}, {0xFE0F, SERVICE, "Hue light"},
    {0xFE2C, SERVICE, "Fast Pair device"}, {0x181A, SERVICE, "climate sensor"}, {0xFCD2, SERVICE, "home sensor"}, {0xFEAA, SERVICE, "beacon"},
    {0x02, APPLE, "beacon"}, {0x07, APPLE, "AirPods"}, {0x10, APPLE, "iPhone, iPad or Mac"}, {0x0F, APPLE, "iPhone, iPad or Mac"},
    {0x09, APPLE, "AirPlay device"}, {0x0C, APPLE, "iPhone, iPad or Mac"},
    {0x100, APPLE, "Apple device, offline"}, {0x103, APPLE, "AirPods"}, {0x112, APPLE, "Find My, owner near"}, {0xFCB2, SERVICE, "tracker, owner near"},
    {0x101, TAG, "AirTag"}, {0x102, TAG, "Find My tracker"}, {0xFEED, TAG, "Tile tracker"}, {0xFEEC, TAG, "Tile tracker"}, {0xFD5A, TAG, "Samsung tracker"},
    {0xFE33, TAG, "Chipolo tracker"}, {0xFCB2, TAG, "tracker, no owner near"}, {0x0040, TAG, "Google tracker"},
};
#define APPLE_FIND 0x12u                 /* Apple's "Find My": not only tags say it, iPhones, Macs and AirPods do too */
/* which of them (the status byte's bits 4 and 5, as AirGuard of TU Darmstadt reads them), and whether its owner is near: the long
 * form, 25 bytes with a key to be found by, is sent only away from the owner */
static uint32_t kind_find(uint32_t id, uint32_t tag);
static uint32_t kind_apple(const uint8_t *d, uint32_t n)   /* d: after the company, n bytes: type, length, status */
{
    uint32_t k = n >= 3u ? d[2] >> 4 & 3u : 0u;
    if (d[0] != APPLE_FIND)
        return kind_find(d[0], APPLE);
    if (k == 0u || k == 3u)
        return kind_find(0x100u + k, APPLE);
    return d[1] >= 25u ? kind_find(0x100u + k, TAG) : kind_find(0x112u, APPLE);
}
#define TAG_GOOGLE 0x40u
static uint32_t kind_find(uint32_t id, uint32_t tag)
{
    uint32_t i;
    for (i = 1; i < sizeof KIND / sizeof KIND[0]; i++)
        if (KIND[i].id == id && KIND[i].tag == tag)
            return i;
    return 0;
}
static int front(const struct net *n)
{
    return !ui.bt || (ui.view == V_TAGS ? n->x.view == V_NEAR && KIND[n->ap.ch].tag == TAG : n->x.view == ui.view);
}
void app_ble_device_keys(const struct plat_ble_keys *k) { (void)k; }   /* (nothing is ever paired) */
static void bt_asks(const uint8_t *pdu, uint32_t n, int8_t rssi)   /* SCAN_REQ, CONNECT_IND: who wants something of whom */
{
    struct plat_wifi_ap a;
    struct net *w;
    uint32_t i;
    if (ui.view != V_ASK || ui.page != P_BT || n < 14u || pdu[1] < 12u)
        return;
    memset(&a, 0, sizeof a);
    for (i = 0; i < 6u; i++)
        a.bssid[i] = pdu[7u - i];
    a.bssid[0] ^= 0x20u;                 /* (kept apart from the same device in the other list) */
    a.rssi = rssi;
    if ((w = net_hear(&a, plat_ms())) == 0)
        return;
    w->x.view = V_ASK;
    w->x.conn |= (pdu[0] & 15u) == 5u;
    for (i = 0; i < 6u; i++)
        w->x.peer[i] = pdu[13u - i];
}
void app_ble_scan_report(const uint8_t *pdu, uint32_t n, uint32_t rssi)   /* main loop */
{
    struct plat_wifi_ap a;
    struct net *w;
    uint32_t i, k, end, weak, maker = 0, t = pdu[0] & 15u, now = plat_ms();
    if (!ui.bt || n < 8u || pdu[1] < 6u || 2u + pdu[1] > n)
        return;
    memset(&a, 0, sizeof a);
    for (i = 0; i < 6u; i++)
        a.bssid[i] = pdu[7u - i];
    weak = (rssi & 63u) + (rssi >> 8 & 63u);     /* (ble_scan.c ble_scan_strength: more is weaker) */
    a.rssi = (int8_t)(rssi ? -35 - (int)(weak * 60u / 126u) : -95);
    if (t == 3u || t == 5u) {
        bt_asks(pdu, n, a.rssi);
        return;
    }
    for (i = 8, end = t == 1u ? 0u : 2u + pdu[1]; i + 1u < end && pdu[i]; i += 1u + pdu[i]) {
        uint32_t len = pdu[i], type = pdu[i + 1u], f = 0;
        const uint8_t *d = pdu + i + 2u;
        if (i + 1u + len > end)
            break;
        len--;
        if ((type == 0x08u || type == 0x09u) && len && d[0]) {
            a.ssid_len = (uint8_t)(len > 32u ? 32u : len);
            memcpy(a.ssid, d, a.ssid_len);
            a.sec = BT_NAMED;
        } else if (type == 0xFFu && len >= 2u) {
            maker = kind_find(le16(d), MAKER);
            if (le16(d) == 0x004Cu && len >= 4u)
                f = kind_apple(d + 2, len - 2u);
            f = f ? f : a.ch ? 0 : maker;
        } else if (type == 0x02u || type == 0x03u || (type == 0x16u && len >= 2u)) {
            for (k = 0; k + 2u <= (type == 0x16u ? 2u : len); k += 2u) {
                uint32_t g = kind_find(le16(d + k), TAG);
                g = g ? g : kind_find(le16(d + k), SERVICE);
                f = g ? g : f;           /* (what it is says more than who made it) */
            }
            if (type == 0x16u && len >= 4u && le16(d) == 0xFCB2u && (d[3] & 1u))
                f = kind_find(0xFCB2u, SERVICE);   /* (it says that its owner is near) */
            if (type == 0x16u && len >= 3u && le16(d) == 0xFEAAu && (d[2] & 0xFEu) == TAG_GOOGLE)
                f = kind_find(TAG_GOOGLE, TAG);
        }
        if (f && KIND[a.ch].tag != TAG)
            a.ch = (uint8_t)f;
    }
    if (a.ch && a.sec < BT_KIND)
        a.sec = BT_KIND;
    for (i = 0; i < n_nets; i++)                 /* what it said before stays: the name is in one packet of several */
        if (!memcmp(nets[i].ap.bssid, a.bssid, 6)) {
            const struct plat_wifi_ap *o = &nets[i].ap;
            if (!a.ch || (KIND[a.ch].tag == MAKER && o->ch))
                a.ch = o->ch;
            if (o->sec == BT_NAMED && a.sec != BT_NAMED) {
                a.ssid_len = o->ssid_len;
                memcpy(a.ssid, o->ssid, sizeof a.ssid);
            }
            if (o->sec > a.sec)
                a.sec = o->sec;
            break;
        }
    if ((w = net_hear(&a, now)) == 0)
        return;
    w->x.rnd = pdu[0] >> 6 & 1u;
    if (maker)
        w->x.company = (uint8_t)maker;
    if (t != 4u) {                       /* how often: the shortest time between two in five seconds (some are missed) */
        uint32_t g = now - w->x.said;
        w->x.fixed = t == 2u || t == 6u;
        if (w->x.said && g >= 15u && (!w->x.low || g < w->x.low))
            w->x.low = g;
        if (g >= 15u)
            w->x.said = now;
        if (now - w->x.low_t >= 5000u) {
            if (w->x.low)
                w->x.gap = w->x.low;
            w->x.low = 0;
            w->x.low_t = now;
        }
    }
}
/* ---- classic Bluetooth: who answers the search (only what is ready to pair does) */
#define CQ 8u                            /* a power of two */
static struct { uint8_t a[6]; uint32_t cod; char name[17]; } cq[CQ];
static volatile uint8_t cq_in, cq_out;
void app_bt_classic(const uint8_t addr[6], uint32_t cod, const char *name)   /* any context: handed to the main loop */
{
    uint32_t i, k = cq_in;
    if ((uint8_t)(k - cq_out) >= CQ)
        return;
    for (i = 0; i < 6u; i++)
        cq[k % CQ].a[i] = addr[5u - i];
    cq[k % CQ].cod = cod;
    for (i = 0; name && name[i] && i < 16u; i++)
        cq[k % CQ].name[i] = name[i];
    cq[k % CQ].name[i] = 0;
    __asm__ volatile("" ::: "memory");
    cq_in = (uint8_t)(k + 1u);
}
static const char *cod_text(uint32_t cod)
{
    static const char *const MAJOR[] = {"device", "computer", "phone", "network device", "audio or video", "keyboard or mouse", "printer or camera",
                                        "wearable", "toy", "health device"};
    uint32_t m = cod >> 8 & 31u, k = cod >> 2 & 63u;
    if (m == 4u)
        return k == 1u || k == 2u ? "headset" : k == 5u ? "speaker" : k == 6u ? "headphones" : k == 8u ? "car" : MAJOR[4];
    return m < 10u ? MAJOR[m] : MAJOR[0];
}
static void classic_poll(void)
{
    while (cq_out != cq_in) {
        uint32_t k = cq_out % CQ, i;
        struct plat_wifi_ap a;
        struct net *w;
        memset(&a, 0, sizeof a);
        memcpy(a.bssid, cq[k].a, 6);
        a.rssi = -60;
        for (i = 0; i < n_nets; i++)
            if (!memcmp(nets[i].ap.bssid, a.bssid, 6) && nets[i].x.view == V_CLASSIC)
                a = nets[i].ap;
        if (cq[k].name[0]) {
            a.ssid_len = (uint8_t)text_len(cq[k].name);
            memcpy(a.ssid, cq[k].name, a.ssid_len);
            a.sec = BT_NAMED;
        }
        if (ui.bt && ui.view == V_CLASSIC && (w = net_hear(&a, plat_ms())) != 0) {
            w->x.view = V_CLASSIC;
            if (cq[k].cod)
                w->x.cod = cq[k].cod;
        }
        cq_out++;
    }
}
#if defined(PLAT_HOST) || !FM1B_BT_AUDIO
static void classic_scan(int on) { (void)on; }
#else
static void classic_scan(int on)         /* again and again: each round takes ten seconds */
{
    if (!on) {
        plat_bta_scan(0);
        plat_bta_on(0);
    } else {
        if (plat_bta_state() == PLAT_BTA_OFF)
            plat_bta_on(1);
        if (plat_bta_state() != PLAT_BTA_OFF && plat_bta_state() != PLAT_BTA_SCANNING)
            plat_bta_scan(1);
    }
}
#endif
static void bt_view(uint32_t v)          /* another list */
{
    ui.view = (uint8_t)v;
    ui.sel = ui.top = ui.held = 0;
    ui.track = 0;
    ui.sorted = 0;
    if (ui.classic && v != V_CLASSIC) {
        classic_scan(0);
        ui.classic = 0;
        ui.bt_on = 0;                    /* (bt_poll starts the other scan again) */
    }
}
static void radio_bt(int bt)             /* the one radio: Bluetooth's scan, or Wi-Fi's */
{
    if (bt == ui.bt)
        return;
    bt_view(V_NEAR);
    ui.bt = (uint8_t)bt;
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
static void tl_page(uint32_t page);
static void page_go(uint32_t page)
{
    if (ui.page == P_SYS && set_t)
        set_save();
    if (page == P_WIFI || page == P_BT || page == P_HOME || page == P_CHAN) {
        radio_bt(page == P_BT);
        if (ui.page == P_HOME)
            ui.sel = ui.top = ui.held = 0;
    }
    if (ui.page != page)
        tl_page(page);
    ui.page = (uint8_t)page;
    ui.turn_t = plat_ms();
    ui.drawn = 0;
    ui.track = 0;
}
static void bt_poll(void)                /* one radio: the Bluetooth scan starts once the Wi-Fi round is over */
{
    classic_poll();
    if (ui.view == V_CLASSIC && (ui.bt_on || ui.classic)) {
        if (!ui.classic)
            plat_ble_scan(0);
        ui.classic = 1;
        classic_scan(1);
        return;
    }
    if (ui.bt_on || plat_wifi_state() < WIFI_ON || plat_wifi_step() == WIFI_STEP_SCAN)
        return;
    if (!ui.bt_asked) {
        plat_ble_enable(1);
        ui.bt_asked = 1;
    }
    plat_ble_scan(1);
    ui.bt_on = plat_ble_device() == BLE_DEV_SCANNING;
}

/* ---- the lists */
static int32_t dbm(const struct net *n) { return (n->dbm16 - 8) / 16; }
static char *put_mac(char *d, const uint8_t *m)
{
    static const char HEX[] = "0123456789ABCDEF";
    int i;
    for (i = 0; i < 6; i++) {
        *d++ = HEX[m[i] >> 4];
        *d++ = HEX[m[i] & 15u];
        if (i < 5)
            *d++ = ':';
    }
    *d = 0;
    return d;
}
static uint32_t my_addr(void);
static void page_go(uint32_t page);
static void net_leave(void);
#include "lan.c"
#include "pages.c"
#include "raw.c"
#include "longtest.c"
#include "devices.c"
#include "tools.c"
#include "check.c"
#include "channels.c"
#include "report.c"
#include "radio.c"
#include "btdev.c"
static void tl_page(uint32_t page)       /* another page: its test ends, the new one's begins */
{
    tl_stop();
    ck_stop();
    if (page == P_CHECK)
        ck_start();
    if (page == P_DEV || page == P_PORTS)
        tl_start(page == P_DEV ? T_PING : T_PORTS, dev[dv.sel].ip, dev[dv.sel].has_mac ? dev[dv.sel].mac : 0);
    else if (page == P_ROUTE || page == P_DNS)
        tl_start(page == P_DNS ? T_DNS : T_ROUTE, 0x01010101u, 0);
}

static const char *radio_says(void)      /* something to know before the count, 0: nothing */
{
    int st = plat_wifi_state();
    return st == WIFI_FAILED && plat_wifi_fail() == WIFI_FAIL_RADIO ? "! radio failed" :
           ui.lost_t && plat_ms() - ui.lost_t < 8000u ? "! network lost" :
           st < WIFI_ON && !count[0] ? "starting radio" : 0;
}
static void page_list(void)
{
    char t[40], a[40], b[40], c[24];
    static const char *const VIEW[] = {"Bluetooth", "Trackers", "Ready to pair", "Who asks"};
    int32_t i, y = TOP_H, n = (int32_t)shown();
    uint32_t now = plat_ms();
    ui.sel = clamp(ui.sel, 0, n ? n - 1 : 0);
    ui.top = window_top(ui.top, ui.sel, n, ROWS);
    put(put(put_int(t, n), ui.bt ? " device" : " network"), n == 1 ? "" : "s");
    head(ui.bt ? VIEW[ui.view] : "Wi-Fi", radio_says() ? radio_says() : ui.track ? "following one" : mute ? "sound off" : t, ui.bt ? T_BT : T_GOOD);
    for (i = ui.top; i < n && i < ui.top + ROWS; i++) {
        const struct net *w = &nets[i];
        int old = now - w->heard > OLD_MS, known = !ui.bt || w->ap.sec == BT_NAMED;
        struct row r = {t, c, a, b, 0, 0, 0};
        int32_t v = dbm(w) + 95;         /* -95 .. -30 dBm */
        if (known && w->ap.ssid_len)
            ssid_text(t, w->ap.ssid, w->ap.ssid_len);
        else
            put(t, !ui.bt ? "(hidden)" : w->x.view == V_CLASSIC ? cod_text(w->x.cod) : KIND[w->ap.ch].name);
        put_int(c, ui.bt ? v * 100 / 60 : dbm(w));
        r.c = old ? T_DIM : known ? T_TEXT : T_LAB;
        r.rc = old ? T_DIM : ui.bt ? T_BT : dbm(w) >= -75 ? T_GOOD : T_WARN;
        r.bar = (v < 0 ? 0 : v > 65 ? 65 : v) * 228 / 65;
        if (ui.view == V_ASK) {
            uint8_t m[6];
            uint32_t j;
            memcpy(m, w->ap.bssid, 6);
            m[0] ^= 0x20u;
            put_mac(t, m);
            put_mac(put(a, w->x.conn ? "connects to " : "asks "), w->x.peer);
            for (j = 0; j < count[1]; j++)   /* by name, when it is known */
                if (list[1][j].ap.sec == BT_NAMED && !memcmp(list[1][j].ap.bssid, w->x.peer, 6))
                    ssid_text(put(a, w->x.conn ? "connects to " : "asks "), list[1][j].ap.ssid, list[1][j].ap.ssid_len > 20u ? 20u : list[1][j].ap.ssid_len);
            b[0] = 0;
            r.c = old ? T_DIM : T_TEXT;
        } else if (w->x.view == V_CLASSIC && ui.bt) {
            put(a, known ? cod_text(w->x.cod) : "no name");
            b[0] = c[0] = 0;
            r.bar = -1;
        } else if (ui.view == V_TAGS) {
            put_mac(a, w->ap.bssid);
            put_time(b, (w->heard - w->x.first) / 1000u);
            r.c = old ? T_DIM : w->heard - w->x.first > TAG_LONG_MS ? T_WARN : T_TEXT;
        } else if (ui.bt) {
            b[0] = 0;
            if (known && w->ap.ch)
                put(a, KIND[w->ap.ch].name);
            else
                put_mac(a, w->ap.bssid);
        } else {
            put(put(a, w->x.sec & (SC_WPA2 | SC_WPA3 | SC_ENT | SC_OWE) ? "" : "! "), sec_text(w->x.sec));
            put_int(put(b, "channel "), w->ap.ch);
        }
        y = row_draw(y, i == ui.sel, &r);
    }
    more(ui.top, n, ROWS, TOP_H);
    if (!n) {
        static const char *const SAY[] = {"", "AirTags and the like, and for how long", "only what is in pairing mode answers", "phones that look for or connect to a device"};
        cv_text(8, 90, &FONT_M, "Listening ...", T_LAB);
        if (ui.bt)
            cv_text(8, 120, &FONT_B, SAY[ui.view], T_LAB);
    }
    foot(!n || ui.view == V_ASK ? 0 : "open", ui.bt ? "KNOB 2: other lists" : "REC: follow");
}

/* ---- the main page */
enum { M_WIFI, M_BT, M_QUAL, M_LAN, M_NET, M_LEAVE, M_SYS, M_CHAN, M_TESTS, M_REPORT };
static const struct { const char *name, *what; } MENU[] = {
    {"Wi-Fi", "networks around you"}, {"Bluetooth", "devices around you"}, {"Quality", "how good the connection is"},
    {"Devices", "what is on this network"}, {"Addresses", "yours, the router's, outside"}, {"Disconnect", "leave this network"},
    {"System", "theme, sound, brightness"}, {"Channels", "where it is crowded"}, {"Tests", "dropouts, radio, DNS, route"},
    {"Report", "a QR code for your phone"},
};
static const uint8_t M_OFF[] = {M_WIFI, M_BT, M_CHAN, M_SYS}, M_ON[] = {M_QUAL, M_LAN, M_TESTS, M_REPORT, M_NET, M_BT, M_LEAVE, M_SYS};
static const uint8_t *menu(int32_t *n)
{
    *n = ui.joined ? (int32_t)sizeof M_ON : (int32_t)sizeof M_OFF;
    return ui.joined ? M_ON : M_OFF;
}
static void page_home(void)
{
    int32_t n, i, y = TOP_H, vis = ROWS;
    const uint8_t *m = menu(&n);
    char t[40], c[16], *p;
    if (ui.joined) {                     /* first of all: is it good? */
        const char *a, *b;
        int warn = q_verdict(&a, &b);
        struct qs g, o;
        ssid_text(t, ent.ap.ssid, ent.ap.ssid_len);
        fit(t, &FONT_B, 160);
        put(put_int(c, plat_wifi_rssi()), " dBm");
        head(t, c, T_LAB);
        if (ui.relink) {
            warn = 1;
            a = "Connection lost";
            b = "trying to get it back";
        }
        put(put(t, warn ? "! " : ""), a);
        cv_text(6, 27, &FONT_M, t, warn ? T_WARN : T_GOOD);
        q_stats(H_GW, &g);
        q_stats(H_CF, &o);
        if (!warn && g.n && o.n) {
            p = put(put_int(put(t, "router "), (int32_t)g.mean), " ms, outside ");
            put(put_int(p, (int32_t)o.mean), " ms");
            b = t;
        }
        cv_text(6, 53, &FONT_B, b, T_LAB);
        cv_rect(0, 74, 240, 1, T_LINE);
        y = 77;
        vis = 3;
    } else
        head("leadline", radio_says() ? radio_says() : "not connected", T_GOOD);
    ui.hsel = clamp(ui.hsel, 0, n - 1);
    ui.htop = window_top(ui.htop, ui.hsel, n, vis);
    more(ui.htop, n, vis, y);
    for (i = ui.htop; i < n && i < ui.htop + vis; i++) {
        struct row r = {MENU[m[i]].name, c, MENU[m[i]].what, 0, T_TEXT, m[i] == M_BT ? T_BT : T_GOOD, -1};
        c[0] = 0;
        if (!ui.joined && m[i] <= M_BT && count[m[i]])
            put_int(c, (int32_t)count[m[i]]);
        else if (m[i] == M_LAN && dv.n)
            put_int(c, (int32_t)dv.n);
        y = row_draw(y, i == ui.hsel, &r);
    }
    foot("open", mute ? "sound off" : 0);
}
static void home_open(void)
{
    static const uint8_t TO[] = {P_WIFI, P_BT, P_COMP, P_LAN, P_NET, P_HOME, P_SYS, P_CHAN, P_TESTS, P_REPORT};
    int32_t n;
    uint32_t k = menu(&n)[ui.hsel];
    if (k == M_LEAVE)
        net_leave();
    else {
        if (k == M_REPORT)
            report_make();
        page_go(TO[k]);
    }
}
/* ---- the tests page, and a device's */
static const struct { const char *name, *what; } TEST[] = {
    {"Long test", "runs by itself, every dropout kept"}, {"Network check", "DHCP, login page, second router"},
    {"Radio", "is it the signal or the noise?"}, {"DNS", "is the name server good?"}, {"Route", "the way out, hop by hop"},
};
static void page_tests(void)
{
    char c[16];
    int32_t i, y = TOP_H;
    head("Tests", "", T_GOOD);
    for (i = 0; i < 5; i++) {
        struct row r = {TEST[i].name, c, TEST[i].what, 0, T_TEXT, lt.n ? T_WARN : T_GOOD, -1};
        c[0] = 0;
        if (!i)
            put(put_int(put(c, lt.n ? "! " : ""), (int32_t)lt.n), "");
        y = row_draw(y, i == ui.tsel, &r);
    }
    foot("open", "HOME: back");
}
static void page_dev(void)
{
    const struct dev *d = &dev[clamp(dv.sel, 0, (int32_t)DEV_MAX - 1)];
    const char *m = d->has_mac ? oui_name(d->mac) : 0;
    char t[40], s[NAME_MAX + 1u];
    int32_t i, y;
    ssid_text(s, (const uint8_t *)dev_called(d), text_len(dev_called(d)));
    fit(s, &FONT_M, 226);
    head("Device", "", T_GOOD);
    cv_text(6, 27, &FONT_M, s, T_TEXT);
    put_ip(t, d->ip);
    cv_text(6, 54, &FONT_B, t, T_LAB);
    if (m)
        text_right(234, 54, m, T_LAB);
    if (d->has_mac) {
        put_mac(t, d->mac);
        cv_text(6, 72, &FONT_B, t, T_LAB);
    }
    if (tl.kind == T_PING) {
        if (tl.pings)
            put(put_int(put(t, "ping "), (int32_t)tl.ping_ms), " ms");
        else
            put(t, tl.done ? "no ping" : "ping ...");
        text_right(234, 72, t, tl.pings ? T_GOOD : T_LAB);
    }
    cv_rect(0, 93, 240, 1, T_LINE);
    for (i = 0, y = 97; i < 2; i++) {
        struct row r = {i ? "Open ports" : "Quality", "", i ? "what it has on offer" : "how well it answers", 0, T_TEXT, T_GOOD, -1};
        y = row_draw(y, i == ui.dsel, &r);
    }
    foot("open", "HOME: back");
}

#include "about.c"
/* ---- the system page */
enum { S_THEME, S_SOUND, S_PING, S_BRIGHT, S_ABOUT, S_ROWS };
static void page_system(void)
{
    static const char *const NAME[] = {"Theme", "Sound", "Ping", "Brightness", "About"}, *const BR[] = {"25%", "50%", "75%", "100%"};
    int32_t i, y = TOP_H;
    head("System", set_t ? "saving ..." : "saved", T_GOOD);
    for (i = 0; i < S_ROWS; i++) {
        struct row r = {NAME[i], "", "", 0, T_TEXT, T_GOOD, -1};
        if (i == S_THEME) {
            r.name = i == ui.ssel ? TH.name : NAME[i];
            r.sub = TH.what;
            r.sub2 = "theme";
        } else if (i == S_SOUND) {
            r.right = mute ? "off" : "on";
            r.sub = "pings and ticks";
            r.sub2 = "volume: MASTER";
        } else if (i == S_PING) {
            static const char *const LEN[] = {"short", "medium", "long"};
            r.right = LEN[set.ping];
            r.sub = "how long each one sounds";
        } else if (i == S_BRIGHT) {
            r.right = BR[set.bright];
            r.sub = "of the screen";
        } else {
            r.right = APP_VERSION;
            r.sub = "who made it";
        }
        y = row_draw(y, i == ui.ssel, &r);
    }
    foot(ui.ssel == S_ABOUT ? "open" : "change", "HOME: back");
}
static void sys_ok(void)
{
    if (ui.ssel == S_THEME)
        set.theme = (uint8_t)((set.theme + 1u) % THEMES);
    else if (ui.ssel == S_SOUND)
        set.silent = !set.silent;
    else if (ui.ssel == S_PING) {
        set.ping = (uint8_t)((set.ping + 1u) % 3u);
        ping(-55);                       /* (to hear it) */
    } else if (ui.ssel == S_BRIGHT) {
        set.bright = (uint8_t)((set.bright + 1u) % 4u);
        plat_backlight(4u + 4u * set.bright);
    } else {
        about_top = 0;
        page_go(P_ABOUT);
        return;
    }
    set_changed();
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
        a.wide = (int8_t)(i % 10u == 3u ? 1 : i % 10u == 7u ? -1 : 0);
        a.sec = (uint8_t)(i % 10u == 1u ? PLAT_WIFI_SEC_OPEN : i % 10u == 3u ? PLAT_WIFI_SEC_OTHER : PLAT_WIFI_SEC_PSK);
        a.rssi = (int8_t)(-41 - (int)i * 9 / 10 - (int)(i % 10u) * 3 + (wobble ? (int)((wobble * 7u + i * 5u) % 9u) - 4 : 0));
        a.ssid_len = (uint8_t)strlen(NAME[i % 10u]);
        memcpy(a.ssid, NAME[i % 10u], a.ssid_len);
        {
            static const uint8_t SEC[] = {SC_WPA2 | SC_WPA3, 0, SC_WPA2, SC_ENT, SC_WEP, SC_WPA2, SC_WPA3, SC_WPA2, SC_WPA2, SC_WPA | SC_WPA2};
            struct net *n = net_hear(&a, plat_ms());
            if (!n)
                continue;
            n->x.sec = SEC[i % 10u];
            n->x.gen = (uint8_t)(i % 3u ? 4 : 6);
            n->x.load = i % 2u == 0u;
            n->x.stations = (uint16_t)(3u + i % 17u);
            n->x.util = (uint8_t)(40u + i * 31u % 160u);
            n->x.wps = i % 10u == 2u;
        }
    }
}
#endif

#ifdef PLAT_HOST
static void bt_crowd(uint32_t wobble)    /* made-up devices, as the packets they would send */
{
    static const uint8_t AD[][34] = {    /* the length, then the AD structures */
        {17, 2, 1, 6, 13, 9, 'D', 'e', 's', 'k', ' ', 's', 'p', 'e', 'a', 'k', 'e', 'r'},
        {7, 2, 1, 6, 3, 0xFF, 0x4C, 0},
        {19, 3, 3, 0x12, 0x18, 14, 9, 'P', 'o', 'c', 'k', 'e', 't', ' ', 'k', 'e', 'y', 'b', '.', '.'},
        {4, 3, 3, 0xED, 0xFE},
        {4, 3, 0xFF, 6, 0},
        {3, 2, 1, 6},
        {15, 3, 3, 0x0D, 0x18, 10, 8, 'C', 'h', 'e', 's', 't', 0xE2, 0x80, 0x99, 's'},
        {4, 200, 9, 'x', 'y'},           /* (a broken one: longer than its packet) */
        {31, 30, 0xFF, 0x4C, 0, 0x12, 25, 0x10},   /* an AirTag away from its owner */
        {31, 30, 0xFF, 0x4C, 0, 0x12, 25, 0x00},   /* an iPhone without a network, AirPods, a tag with its owner: no trackers */
        {31, 30, 0xFF, 0x4C, 0, 0x12, 25, 0x30},
        {8, 7, 0xFF, 0x4C, 0, 0x12, 2, 0x10, 0},
        {8, 7, 0x16, 0xB2, 0xFC, 1, 1, 0, 0},
        {8, 7, 0xFF, 0x4C, 0, 0x10, 2, 1, 2},
    };
    uint8_t pdu[40];
    uint32_t i;
    for (i = 0; i < sizeof AD / sizeof AD[0]; i++) {
        memset(pdu, 0, sizeof pdu);
        pdu[0] = i == 6u ? 0x42 : 0x40;
        pdu[1] = (uint8_t)(6u + AD[i][0]);
        pdu[2] = (uint8_t)i;
        pdu[7] = 0xC0;
        memcpy(pdu + 8, AD[i] + 1, AD[i][0]);
        app_ble_scan_report(pdu, 8u + AD[i][0], 1u + 5u * i + (wobble * 7u + i * 5u) % 9u);
    }
    for (i = 3; i < 6u; i += 2u) {       /* who asks, who connects */
        memset(pdu, 0, sizeof pdu);
        pdu[0] = (uint8_t)i;
        pdu[1] = i == 3u ? 12 : 34;
        pdu[2] = (uint8_t)(0x30u + i);
        pdu[7] = 0x5A;
        pdu[8] = i == 3u ? 0 : 2;
        pdu[13] = 0xC0;
        app_ble_scan_report(pdu, 2u + pdu[1], 30);
    }
    {
        static const uint8_t A1[6] = {1, 2, 3, 4, 5, 6}, A2[6] = {9, 2, 3, 4, 5, 6};
        app_bt_classic(A1, 0x240414u, 0);
        app_bt_classic(A1, 0, "Kitchen speaker");
        app_bt_classic(A2, 0x5A020Cu, 0);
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
    if ((ui.page == P_COMP && h < H_CMP) || (ui.page == P_QUAL && h == lan.sel))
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
    tl_stop();
    ck_stop();
    ui.relink = 0;
    ui.joined = 0;
    wc_scan_clear();
    count[0] = count[1] = 0;
    ui.hsel = ui.htop = 0;
    page_go(P_HOME);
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
        lt_start();
        ui.hsel = ui.htop = 0;
        page_go(P_HOME);
    } else if (ui.joined && !net_up()) {   /* gone: kept trying, so that a long test goes on by itself */
        uint32_t now = plat_ms();
        if (!ui.relink) {
            ui.relink = ui.bt ? 2 : 1;   /* (2: while Bluetooth had the radio: our own doing, no interruption) */
            ui.relink_t = now;
        } else if (!ui.bt && now - ui.relink_t >= 6000u && plat_wifi_state() != WIFI_JOINING && plat_wifi_state() != WIFI_ADDRESS) {
            ui.relink_t = now;
            (void)plat_wifi_join_ssid(ent.ap.ssid, ent.ap.ssid_len, 0);   /* (its key is still in memory) */
        }
        if (ui.relink == 1)
            lt_state(LT_WIFI, 0);        /* (and how long already) */
    } else if (ui.joined && ui.relink) {
        uint32_t h;
        if (ui.relink == 1)
            lt_state(LT_OK, 0);
        ui.relink = 0;
        for (h = 0; h < H_CMP; h++)
            lt.run[h] = 0;
        for (h = 0; h < HOSTS; h++)
            host[h].wait = 0;
        lan.ext = 0;
        ui.lost_t = 0;
    }
    if (ui.joined && !ui.bt && !ui.relink) {   /* (the Bluetooth page has the radio to itself: the measuring waits) */
        raw_hook();
        lan_poll();
        tl_poll();
        ck_poll();
        if (ui.page == P_LAN) {
            if (!dv.round && !dv.running)    /* the first time here */
                dev_scan();
            dev_poll();
        }
    }
}

/* ---- input and the main loop */
static void back(void)                   /* HOME: one step */
{
    page_go(ui.page == P_ENTRY || ui.page == P_POINTS ? P_NETW : ui.page == P_NETW ? P_WIFI : ui.page == P_BTD ? P_BT : (ui.page == P_QUAL && lan.from_list) || ui.page == P_PORTS ? P_DEV : ui.page == P_DEV ? P_LAN :
            ui.page == P_ABOUT ? P_SYS : ui.page == P_LONG || ui.page == P_CHECK || ui.page == P_RADIO || ui.page == P_DNS || ui.page == P_ROUTE ? P_TESTS : P_HOME);
}
static void list_input(uint32_t btn, uint32_t down, int32_t e)
{
    int some = ui.sel < (int32_t)shown();
    if (some && (down >> B_REC & 1u) && ui.view < V_CLASSIC) {   /* follow while REC is held */
        memcpy(ui.track_id, nets[ui.sel].ap.bssid, 6);
        ui.track_ch = nets[ui.sel].ap.ch;
        ui.track = 1;
    } else if (!(btn >> B_REC & 1u))
        ui.track = 0;
    if (e) {
        ui.held = 1;
        ui.hold_t = plat_ms();
    }
    if (!ui.track)
        ui.sel = clamp(ui.sel + e, 0, shown() ? (int32_t)shown() - 1 : 0);
    if ((down >> B_SEQ & 1u) && some && ui.view != V_ASK) {
        if (ui.bt)
            bd_open(&nets[ui.sel]);
        else
            nw_open(&nets[ui.sel]);
    }
}
static void netw_ok(void)
{
    if (nw.sel)
        page_go(P_POINTS);
    else if (nw.n.ap.ssid_len && plat_wifi_state() >= WIFI_ON) {
        entry_open(&nw.n.ap);
        page_go(P_ENTRY);
    }
}
static void input(void)
{
    uint32_t btn = plat_buttons(), down = btn & ~ui.btn, k, lit, ok;
    int32_t e[NE], any = 0, turn;
    for (k = 0; k < NE; k++)
        any |= e[k] = plat_enc((int)k);
    ui.btn = btn;
    turn = e[EN_K1] + e[EN_SELECT];      /* (SELECT too: for the left hand, and who is used to it) */
    ok = down >> B_SEQ & 1u;
    if ((down >> B_OCTDN & 1u) && ui.page != P_ENTRY) {   /* (there it is the small letters) */
        set.silent = !set.silent;
        set_changed();
    }
    if (down >> B_HOME & 1u) {
        if (ui.page == P_ENTRY) {
            if (ent.joining)
                plat_wifi_leave();
            entry_wipe();
        }
        back();
    } else if (ui.page == P_HOME) {
        int32_t n;
        (void)menu(&n);
        ui.hsel = clamp(ui.hsel + turn, 0, n - 1);
        if (ok)
            home_open();
    } else if (ui.page == P_ENTRY) {
        e[EN_K1] = turn;
        entry_input(down, e);
    } else if (ui.page == P_WIFI || ui.page == P_BT) {
        if (ui.bt && e[EN_K2])
            bt_view((uint32_t)clamp((int32_t)ui.view + (e[EN_K2] > 0 ? 1 : -1), 0, VIEWS - 1));
        list_input(btn, down, turn);
    } else if (ui.page == P_NETW) {
        nw.sel = clamp(nw.sel + turn, 0, 1);
        if (ok)
            netw_ok();
    } else if (ui.page == P_POINTS) {
        nw.asel += turn;
    } else if (ui.page == P_BTD) {
        if (ok && bd.n.x.view != V_CLASSIC) {
            memcpy(ui.track_id, bd.n.ap.bssid, 6);
            ui.track = ui.track ? 0 : 2;
        }
    } else if (ui.page == P_LAN) {
        dev_input(down, turn);
    } else if (ui.page == P_TESTS) {
        static const uint8_t TO[] = {P_LONG, P_CHECK, P_RADIO, P_DNS, P_ROUTE};
        ui.tsel = clamp(ui.tsel + turn, 0, 4);
        if (ok)
            page_go(TO[ui.tsel]);
    } else if (ui.page == P_DEV) {
        ui.dsel = clamp(ui.dsel + turn, 0, 1);
        if (ok && ui.dsel)
            page_go(P_PORTS);
        else if (ok)
            dev_quality();
    } else if (ui.page == P_CHAN) {
        chan_turn(turn);
    } else if (ui.page == P_LONG) {
        lt.top += turn;
    } else if (ui.page == P_PORTS || ui.page == P_ROUTE) {
        tl.top += turn;
    } else if (ui.page == P_ABOUT) {
        about_top = clamp(about_top + turn, 0, ABOUT_N - ABOUT_VIS);
    } else if (ui.page == P_SYS) {
        ui.ssel = clamp(ui.ssel + turn, 0, S_ROWS - 1);
        if (ok)
            sys_ok();
    } else if ((ui.page == P_QUAL || ui.page == P_COMP) && turn) {   /* all of them, then one by one */
        int32_t v = clamp((ui.page == P_COMP ? 0 : lan.sel + 1) + turn, 0, host[H_DEV].ip ? H_DEV + 1 : H_GG + 1);
        lan.from_list = 0;
        if (v)
            lan.sel = (uint8_t)(v - 1);
        ui.page = v ? P_QUAL : P_COMP;
    }
    if (down || any)
        ui.drawn = 0;
    if (ui.page == P_ENTRY)
        lit = (ent.set ? 1u << B_OCTDN : 0u) | (ent.set < CH_SETS - 1 ? 1u << B_OCTUP : 0u) | (entry_ready() ? 1u << B_PLAY : 0u) |
              (ent.joining ? 0u : 1u << B_SEQ) | (ent.n ? 1u << B_REC : 0u);
    else
        lit = (mute ? 0u : 1u << B_OCTDN) |
              (ui.page == P_HOME || ((ui.page == P_WIFI || ui.page == P_BT) && shown() && ui.view != V_ASK) || ui.page == P_NETW || (ui.page == P_BTD && bd.n.x.view != V_CLASSIC) || (ui.page == P_LAN && dv.n) ||
               ui.page == P_SYS || ui.page == P_TESTS || ui.page == P_DEV ? 1u << B_SEQ : 0u);
    if (ui.page != P_HOME)
        lit |= 1u << B_HOME;
    if ((ui.page == P_WIFI || (ui.page == P_BT && ui.view < V_CLASSIC)) && shown())
        lit |= 1u << B_REC;
    plat_leds(btn | lit, 0);
}
/* ---- the start: the logo, while the radio warms up behind it */
#include "logo.h"
#define LOGO_MS 1400u
void app_splash(void)
{
    uint32_t y, i, n = 0, c = 0, at = 0;
    for (y = 0; y < 240u; y += 120u) {
        cv_begin(240, 120, 0);
        for (i = 0; i < 240u * 120u; i++, n--) {
            if (!n) {                    /* the next run: 1 .. 15, or sixteens */
                uint32_t b = LOGO[at++];
                c = LOGO_PAL[b & 15u];
                n = b >> 4 == 15u ? LOGO[at++] * 16u : (b >> 4) + 1u;
            }
            cv_px[i] = swap16(c);
        }
        cv_blit(0, y);
    }
}
void app_input_only(void)
{
    if (plat_ms() >= LOGO_MS)
        input();
    net_poll();
}
void app_ui_init(void)
{
    plat_wifi_mode(WIFI_MODE_MAN);       /* the radio up, nothing joined */
    plat_backlight(4u + 4u * set.bright);
    if (plat_ms() < LOGO_MS)
        app_splash();                    /* (still the start: the logo stays) */
    else
        lcd_fill(0, 0, 240, 240, T_BACK);
}
void app_frame(void)
{
    uint32_t now = plat_ms();
    int scan;
    if (now < LOGO_MS) {                 /* (the logo stays; the lights run along the buttons) */
        plat_leds(1u << (now * NB / LOGO_MS), 0);
    } else
        input();
    net_poll();
    if (ui.bt)
        bt_poll();
    else if (!ui.quiet && plat_wifi_state() >= WIFI_ON && plat_wifi_state() != WIFI_FAILED) {
        plat_ble_enable(0);              /* the radio is up: Bluetooth stops advertising, the radio is the scan's */
        ui.quiet = 1;
    }
    if (ui.page == P_HOME && !ui.joined) {   /* the main page counts both: a round or two of Wi-Fi, three seconds of Bluetooth */
        if (plat_wifi_state() < WIFI_ON)
            ui.turn_t = now;             /* (the radio is starting) */
        if (!ui.bt && now - ui.turn_t >= 4500u && plat_wifi_state() >= WIFI_ON && plat_wifi_state() != WIFI_FAILED) {
            radio_bt(1);
            ui.turn_t = now;
        } else if (ui.bt && !ui.bt_on && now - ui.turn_t < 6000u) {
            ;                            /* (Bluetooth is starting) */
        } else if (ui.bt && now - ui.turn_t >= 6000u) {
            radio_bt(0);
            ui.turn_t = now;
        }
    }
    scan = !ui.joined && (ui.page == P_HOME || ui.page == P_WIFI || ui.page == P_CHAN || ui.page == P_NETW || ui.page == P_POINTS) && !ui.bt;
    hearing = (uint8_t)scan;
    plat_wifi_scan_hold(ui.page == P_WIFI && ui.track ? ui.track_ch : 0);
    plat_wifi_scanning(scan);
    if (scan || ui.bt) {
        if (scan)
            wc_scan_clear();             /* (app_wifi_beacon keeps the list; a join fills its own) */
        if (ui.held && now - ui.hold_t < HOLD_MS && (ui.page == P_WIFI || ui.page == P_BT))
            ui.sorted = now;             /* (no row moves under the knob) */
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
    bd_poll(now);
    if (set_t && now - set_t >= 1500u && ui.page != P_SYS)   /* (the system page saves as it is left, or after a while) */
        set_save();
    else if (set_t && now - set_t >= 3000u)
        set_save();
    if (now >= LOGO_MS && (!ui.drawn || now - ui.drawn >= 200u) && !lan_busy()) {
        static void (*const PAGE[])(void) = {page_home, page_list, page_list, page_entry, page_net, page_devices, page_quality, page_compare, page_system, page_about,
                                              page_channels, page_dev, page_tests, page_long, page_dns, page_route, page_ports, page_report,
                                              page_netw, page_points, page_radio, page_check, page_btdev};
        ui.drawn = now ? now : 1u;
        page_draw(PAGE[ui.page]);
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
    else if (!strcmp(what, "wifi_count"))
        *got = (int)count[0];
    else if (!strcmp(what, "bt_count"))
        *got = (int)count[1];
    else if (!strcmp(what, "interruptions"))
        *got = (int)lt.n;
    else if (!strcmp(what, "longest"))
        *got = (int)lt.longest;
    else if (!strcmp(what, "longest_kind"))
        *got = lt.longest_kind;
    else if (!strcmp(what, "open_ports")) {
        uint32_t i;
        for (i = 0, *got = 0; i < PORTS; i++)
            *got += tl.port[i] == RAW_OPEN;
    } else if (!strcmp(what, "hops"))
        *got = tl.reached ? (int)tl.hops : -(int)tl.hops;
    else if (!strcmp(what, "dns_ok"))
        *got = (int)(tl.dns[0].n * 100u + tl.dns[1].n * 10u + tl.dns[2].n);
    else if (!strcmp(what, "pings"))
        *got = (int)tl.pings;
    else if (!strcmp(what, "best_channel")) {
        uint32_t cost[14];
        *got = (int)chan_best(cost);
    } else if (!strcmp(what, "report"))
        *got = (int)report_n;
    else if (!strncmp(what, "live", 4)) {   /* liveN: host N answers again */
        host_ms[(uint32_t)(what[4] - '0') % HOSTS] = 9;
        *got = 1;
    } else if (!strcmp(what, "about_end"))
        *got = about_top == ABOUT_N - ABOUT_VIS;
    else if (!strcmp(what, "about_wide")) {   /* lines too long for the screen */
        int32_t i;
        for (i = 0, *got = 0; i < ABOUT_N; i++)
            *got += text_w(&FONT_B, ABOUT[i]) > 222;
    } else if (!strcmp(what, "ping_length"))
        *got = set.ping;
    else if (!strcmp(what, "theme"))
        *got = set.theme;
    else if (!strcmp(what, "following"))
        *got = ui.track != 0;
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
    } else if (!strcmp(what, "shown"))
        *got = (int)shown();
    else if (!strcmp(what, "view"))
        *got = ui.view;
    else if (!strcmp(what, "places"))
        *got = (int)nw_points();
    else if (!strcmp(what, "servers"))
        *got = ck.n;
    else if (!strcmp(what, "portal"))
        *got = ck.portal;
    else if (!strcmp(what, "nat"))
        *got = ck.nat;
    else if (!strncmp(what, "trouble", 7)) {   /* troubleN: check.c's host_ck; the radio's retries with it */
        host_ck = (uint32_t)(what[7] - '0');
        host_retry = host_ck ? 40 : 0;
        *got = 1;
    } else if (!strcmp(what, "sounding")) {   /* any sound since the last time */
        *got = host_peak > 1000;
        host_peak = 0;
    } else if (!strcmp(what, "few")) {      /* (the film's: a handful of networks, not 48) */
        crowd(6u, 0);
        *got = (int)n_nets;
    } else if (!strcmp(what, "dozen")) {    /* (the hub card's picture: tests/card.txt) */
        crowd(12u, 0);
        *got = (int)n_nets;
    } else if (!strcmp(what, "crowd")) {
        host_queued = 0;
        crowd(60u, 0);
        *got = (int)n_nets;
    } else
        return 0;
    return 1;
}
#endif
