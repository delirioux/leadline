/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* The gateway asked who it is (ARP), to time its answer: every network lets that through. fm1-base's IP layer has no
 * hook for an answer, so the gateway's entry is taken out of its ARP table and the answer is the entry coming back.
 * The entry is put back when no answer comes: the packets to the outside go by it. (tests/arp_test.c) */
static struct { uint8_t mac[6], had, lost; } arpq;

static void arp_drop(uint32_t ip)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        if (wl.ip.arp_tbl[i].valid && wl.ip.arp_tbl[i].ip == ip)
            wl.ip.arp_tbl[i].valid = 0;
}
static int arp_ask(uint32_t ip)          /* 1: asked */
{
    static const uint8_t ALL[6] = {255, 255, 255, 255, 255, 255};
    uint8_t *f = own_frame(), *a, mac[6];
    uint32_t n;
    if (!ip || !wl.ip.ip)
        return 0;
    if (arp_lookup(&wl.ip, ip, mac)) {
        memcpy(arpq.mac, mac, 6);
        arpq.had = 1;
    }
    /* straight to it when it is known (no broadcast, which an access point holds back), to all after a lost one */
    n = build_80211_data_hdr(&wl.ip, arpq.had && !arpq.lost ? arpq.mac : ALL, 0x0806u, f);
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
    arp_drop(ip);
    wl_send(n + 28u);
    return 1;
}
static int arp_answered(uint32_t ip)
{
    uint8_t mac[6];
    if (!arp_lookup(&wl.ip, ip, mac))
        return 0;
    arpq.lost = 0;
    return 1;
}
static void arp_give_up(uint32_t ip)
{
    arpq.lost = 1;
    if (arpq.had)
        wifi_ip_arp_learn(&wl.ip, ip, arpq.mac);
}
