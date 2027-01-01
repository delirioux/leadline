/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* The gateway (or a device) asked who it is (ARP), to time its answer: every network lets that through. fm1-base's IP layer has no
 * hook for an answer, so the gateway's entry is taken out of its ARP table and the answer is the entry coming back.
 * The entry is put back when no answer comes: the packets to the outside go by it. (tests/arp_test.c) */
static struct { uint8_t mac[6], had, lost; } arpq[2];   /* the gateway; the device being measured */

static void arp_drop(uint32_t ip)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        if (wl.ip.arp_tbl[i].valid && wl.ip.arp_tbl[i].ip == ip)
            wl.ip.arp_tbl[i].valid = 0;
}
static void arp_send(uint32_t ip, const uint8_t *to)   /* who has ip? to one, or to all (0) */
{
    static const uint8_t ALL[6] = {255, 255, 255, 255, 255, 255};
    uint8_t *f = own_frame(), *a;
    uint32_t n = build_80211_data_hdr(&wl.ip, to ? to : ALL, 0x0806u, f);
    a = f + n;
    memset(a, 0, 28);
    a[1] = 1;                            /* Ethernet, IPv4, 6 and 4 long, a request */
    a[2] = 8;
    a[4] = 6;
    a[5] = 4;
    a[7] = 1;
    memcpy(a + 8, wl.ip.mac, 6);
    wip_write_u32_be(a + 14, wl.ip.ip);
    wip_write_u32_be(a + 24, ip);
    wl_send(n + 28u);
}
static int arp_ask(uint32_t k, uint32_t ip)   /* 1: asked */
{
    uint8_t mac[6];
    if (!ip || !wl.ip.ip)
        return 0;
    if (arp_lookup(&wl.ip, ip, mac)) {
        memcpy(arpq[k].mac, mac, 6);
        arpq[k].had = 1;
    }
    arp_drop(ip);
    /* straight to it when it is known (no broadcast, which an access point holds back), to all after a lost one */
    arp_send(ip, arpq[k].had && !arpq[k].lost ? arpq[k].mac : 0);
    return 1;
}
static int arp_answered(uint32_t k, uint32_t ip)
{
    uint8_t mac[6];
    if (!arp_lookup(&wl.ip, ip, mac))
        return 0;
    arpq[k].lost = 0;
    return 1;
}
static void arp_give_up(uint32_t k, uint32_t ip)
{
    arpq[k].lost = 1;
    if (arpq[k].had)
        wifi_ip_arp_learn(&wl.ip, ip, arpq[k].mac);
}
/* the answers of a sweep: the table holds four, so it is emptied every pass; the gateway's entry and keep's stay */
static void arp_harvest(uint32_t gw, uint32_t keep, void (*heard)(uint32_t ip, const uint8_t *mac))
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        struct wifi_arp_entry *e = &wl.ip.arp_tbl[i];
        if (!e->valid)
            continue;
        heard(e->ip, e->mac);
        if (e->ip != gw && e->ip != keep)
            e->valid = 0;
    }
}
/* the next packet to ip goes to its own address (its entry may be gone: arp_harvest) */
static void arp_way(uint32_t ip, const uint8_t *mac) { arp_drop(ip); wifi_ip_arp_learn(&wl.ip, ip, mac); }
