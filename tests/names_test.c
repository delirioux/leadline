/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* app/names.c: real shapes of answers, then every one cut short and damaged (build with -fsanitize=address,undefined) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "oui.h"
#include "names.c"
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s (\"%s\")\n", __LINE__, #x, o); exit(1); } } while (0)
static char o[NAME_MAX + 1];
#define S(x) (const uint8_t *)(x), sizeof(x) - 1
static const char PTR[] = "\0\1\x85\x80\0\1\0\1\0\0\0\0" "\00220\00250\003168\003192\7in-addr\4arpa\0\0\14\0\1"
                          "\300\14\0\14\0\1\0\0\0\12\0\14" "\6laptop\3lan\0";
static const char CAST[] = "\0\2\x84\0\0\0\0\1\0\0\0\1" "\13_googlecast\4_tcp\5local\0\0\14\0\1\0\0\0\12\0\22" "\17Chromecast-ab12\300\14"
                           "\300\57\0\20\0\1\0\0\0\12\0\26" "\4id=1\20fn=Living Room!!";
static const char IPP[] = "\0\3\x84\0\0\1\0\1\0\0\0\0" "\4_ipp\4_tcp\5local\0\0\14\0\1" "\300\14\0\14\0\1\0\0\0\12\0\14" "\11Printer 1\300\14";
static const char LOOP[] = "\0\3\x84\0\0\0\0\1\0\0\0\0" "\300\14\0\14\0\1\0\0\0\12\0\2" "\300\14";
static const char NBS[] = "\0\4\x84\0\0\0\0\1\0\0\0\0" "\40CKAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\0\0\41\0\1\0\0\0\0\0\57" "\2"
                          "WORKGROUP      \0\x84\0" "DESK-PC        \0\4\0";
static const char UPNP[] = "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=1800\r\nServer: Linux UPnP/1.0 Sonos/70.3 (ZPS1)\r\nST: x\r\n\r\n";
static void damage(const char *src, uint32_t n, uint32_t (*fn)(const uint8_t *, uint32_t, char *))
{
    uint32_t i, k;
    for (i = 0; i < 20000u; i++) {
        uint32_t m = (uint32_t)rand() % (n + 1u);
        uint8_t *b = malloc(m ? m : 1u);   /* (its exact size: one byte past it is caught) */
        memcpy(b, src, m);
        for (k = (uint32_t)rand() % 4u; k && m; k--)
            b[(uint32_t)rand() % m] = (uint8_t)rand();
        (void)fn(b, m, o);
        if (strlen(o) > NAME_MAX) { puts("FAIL: too long"); exit(1); }
        free(b);
    }
}
int main(void)
{
    uint8_t b[96];
    uint32_t n, i;
    OK(name_dns(S(PTR), o) == N_HOST && !strcmp(o, "laptop"));
    OK(name_dns(S(IPP), o) == N_SERVICE && !strcmp(o, "Printer 1"));
    OK(name_dns(S(CAST), o) == N_FRIENDLY && !strcmp(o, "Living Room!!"));
    (void)name_dns(S(LOOP), o);          /* (a name that points at itself: it ends) */
    OK(name_netbios(S(NBS), o) == N_NETBIOS && !strcmp(o, "DESK-PC"));
    OK(name_ssdp(S(UPNP), o) == N_SSDP && !strcmp(o, "Sonos"));
    n = ask_address(b, 5, 0xC0A83214u, 1);
    OK(n == sizeof "\0\5\1\0\0\1\0\0\0\0\0\0" "\00220\00250\003168\003192\7in-addr\4arpa\0\0\14\0\1" - 1);
    OK(!memcmp(b, "\0\5\1\0\0\1\0\0\0\0\0\0" "\00220\00250\003168\003192\7in-addr\4arpa\0\0\14\0\1", n));
    OK(ask_address(b, 5, 0xFFFFFFFFu, 0) < sizeof b && ask_netbios(b, 1) == 50u);
    n = ask_service(b, 7, "_ipp._tcp.local");
    OK(n == 33u && !memcmp(b + 12, "\4_ipp\4_tcp\5local\0\0\14\0\1", 21));
    OK(!strcmp(oui_name((const uint8_t *)"\xB8\x27\xEB\1\2\3"), "Raspberry Pi") && !strcmp(oui_name((const uint8_t *)"\x02\0\0\0\0\0"), "private MAC"));
    for (i = 1; i < sizeof OUI / sizeof OUI[0]; i++)
        OK(OUI[i] > OUI[i - 1]);
    damage(PTR, sizeof PTR - 1, name_dns);
    damage(CAST, sizeof CAST - 1, name_dns);
    damage(IPP, sizeof IPP - 1, name_dns);
    damage(NBS, sizeof NBS - 1, name_netbios);
    damage(UPNP, sizeof UPNP - 1, name_ssdp);
    puts("  ok names");
    return 0;
}
