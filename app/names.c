/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* What a device on the network calls itself: DNS and mDNS answers, NetBIOS, SSDP. Plain data in, a name out, every
 * length checked: the packets come from anyone. (tests/names_test.c) */
#define NAME_MAX 32u
enum { N_NONE, N_MAKER, N_SSDP, N_NETBIOS, N_ROUTER, N_HOST, N_SERVICE, N_FRIENDLY };   /* the later, the better */

static uint32_t nm_u16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t nm_skip(const uint8_t *p, uint32_t n, uint32_t o)   /* past a name; n: it ran out */
{
    while (o < n && p[o]) {
        if ((p[o] & 0xC0u) == 0xC0u)
            return o + 2u <= n ? o + 2u : n;
        o += 1u + p[o];
    }
    return o < n ? o + 1u : n;
}
/* the first label of the name at o, pointers followed -> its length (0: none) and its place */
static uint32_t nm_label(const uint8_t *p, uint32_t n, uint32_t o, const uint8_t **at)
{
    uint32_t hops = 0;
    while (o + 1u < n && (p[o] & 0xC0u) == 0xC0u && hops++ < 8u)
        o = (nm_u16(p + o) & 0x3FFFu);
    if (o >= n || !p[o] || p[o] > 63u || o + 1u + p[o] > n)
        return 0;
    *at = p + o + 1u;
    return p[o];
}
static uint32_t nm_put(char *out, const uint8_t *s, uint32_t l)
{
    uint32_t i;
    l = l > NAME_MAX ? NAME_MAX : l;
    for (i = 0; i < l; i++)
        out[i] = (char)s[i];
    out[l] = 0;
    return l;
}
/* out: NAME_MAX + 1 bytes. -> N_HOST (an address asked back: its host name), N_SERVICE (a service's own name),
 * N_FRIENDLY (the "fn=" a Chromecast has), or N_NONE */
static uint32_t name_dns(const uint8_t *p, uint32_t n, char *out)
{
    uint32_t o = 12, k, rr, best = N_NONE;
    if (n < 12u || !(p[2] & 0x80u) || (p[3] & 15u))
        return N_NONE;
    for (k = nm_u16(p + 4); k && o < n; k--)
        o = nm_skip(p, n, o) + 4u;
    for (rr = nm_u16(p + 6) + nm_u16(p + 8) + nm_u16(p + 10); rr && o < n; rr--) {
        uint32_t type, l, ll, q = N_NONE, own = o, i;
        const uint8_t *lab = 0, *ow = 0;
        o = nm_skip(p, n, o);
        if (o + 10u > n)
            break;
        type = nm_u16(p + o);
        l = nm_u16(p + o + 8u);
        o += 10u;
        if (o + l > n)
            break;
        if (type == 12u && (ll = nm_label(p, n, o, &lab)) != 0u && lab[0] != '_') {
            uint32_t ol = nm_label(p, n, own, &ow);
            q = ol && ow[0] >= '0' && ow[0] <= '9' ? N_HOST : ol && ow[0] == '_' ? N_SERVICE : N_NONE;
            if (q > best) {
                best = q;
                nm_put(out, lab, ll);
            }
        } else if (type == 16u) {
            for (i = 0; i < l && i + 1u + p[o + i] <= l; i += 1u + p[o + i]) {
                const uint8_t *s = p + o + i;
                if (s[0] > 3u && s[1] == 'f' && s[2] == 'n' && s[3] == '=' && best < N_FRIENDLY) {
                    best = N_FRIENDLY;
                    nm_put(out, s + 4, s[0] - 3u);
                }
            }
        }
        o += l;
    }
    return best;
}
static uint32_t name_netbios(const uint8_t *p, uint32_t n, char *out)   /* a node status answer: the machine's own name */
{
    uint32_t o, c;
    if (n < 12u || !(p[2] & 0x80u) || !nm_u16(p + 6))
        return N_NONE;
    o = nm_skip(p, n, 12u);
    if (o + 11u > n || nm_u16(p + o) != 0x21u)
        return N_NONE;
    c = p[o + 10u];
    for (o += 11u; c && o + 18u <= n; c--, o += 18u)
        if (!p[o + 15u] && !(p[o + 16u] & 0x80u)) {
            uint32_t l = 15u;
            while (l && (p[o + l - 1u] == ' ' || !p[o + l - 1u]))
                l--;
            return l && nm_put(out, p + o, l) ? N_NETBIOS : N_NONE;
        }
    return N_NONE;
}
static uint32_t name_ssdp(const uint8_t *p, uint32_t n, char *out)   /* SERVER: os UPnP/1.x product/version -> the product */
{
    static const char K[] = "server:";
    uint32_t i, k, a = 0, e;
    if (n < 12u || p[0] != 'H' || p[1] != 'T' || p[2] != 'T' || p[3] != 'P')
        return N_NONE;
    for (i = 0; i + 8u < n; i++) {
        if (p[i] != '\n')
            continue;
        for (k = 0; k < 7u && (p[i + 1u + k] | 0x20u) == (uint8_t)(K[k] | 0x20); k++)
            ;
        if (k == 7u) {
            a = i + 8u;
            break;
        }
    }
    if (!a)
        return N_NONE;
    for (e = a; e < n && p[e] != '\r' && p[e] != '\n'; e++)
        ;
    for (i = a; i + 5u < e; i++)
        if (p[i] == 'U' && p[i + 1u] == 'P' && p[i + 2u] == 'n' && p[i + 3u] == 'P' && p[i + 4u] == '/') {
            for (i += 5u; i < e && p[i] != ' ' && p[i] != ','; i++)
                ;
            for (; i < e && (p[i] == ' ' || p[i] == ','); i++)
                ;
            for (k = i; k < e && p[k] != '/' && p[k] != '(' && p[k] != ';'; k++)
                ;
            while (k > i && p[k - 1u] == ' ')
                k--;
            return k > i && nm_put(out, p + i, k - i) ? N_SSDP : N_NONE;
        }
    return N_NONE;
}
/* ---- the questions; each returns its length */
static uint32_t ask_head(uint8_t *b, uint32_t id, uint32_t flags)
{
    uint32_t i;
    for (i = 0; i < 12u; i++)
        b[i] = 0;
    b[0] = (uint8_t)(id >> 8);
    b[1] = (uint8_t)id;
    b[2] = (uint8_t)(flags >> 8);
    b[3] = (uint8_t)flags;
    b[5] = 1;
    return 12;
}
static uint32_t ask_text(uint8_t *b, uint32_t o, const char *dotted)   /* "_ipp._tcp.local": as labels */
{
    uint32_t l = o++;
    for (;; dotted++) {
        if (*dotted && *dotted != '.') {
            b[o++] = (uint8_t)*dotted;
            continue;
        }
        b[l] = (uint8_t)(o - l - 1u);
        l = o++;
        if (!*dotted)
            break;
    }
    b[l] = 0;
    return o;
}
static uint32_t ask_end(uint8_t *b, uint32_t o, uint32_t type)
{
    b[o++] = (uint8_t)(type >> 8);
    b[o++] = (uint8_t)type;
    b[o++] = 0;
    b[o++] = 1;
    return o;
}
static uint32_t ask_address(uint8_t *b, uint32_t id, uint32_t ip, int router)   /* d.c.b.a.in-addr.arpa PTR; 46 at most */
{
    char t[32], *d = t;
    uint32_t i, o = ask_head(b, id, router ? 0x0100u : 0u);
    for (i = 0; i < 4u; i++) {
        uint32_t v = ip >> (8u * i) & 255u;
        if (v > 99u)
            *d++ = (char)('0' + v / 100u);
        if (v > 9u)
            *d++ = (char)('0' + v / 10u % 10u);
        *d++ = (char)('0' + v % 10u);
        *d++ = '.';
    }
    for (i = 0; i < 13u; i++)
        *d++ = "in-addr.arpa"[i];
    return ask_end(b, ask_text(b, o, t), 12u);
}
static uint32_t ask_service(uint8_t *b, uint32_t id, const char *service) { return ask_end(b, ask_text(b, ask_head(b, id, 0u), service), 12u); }
static uint32_t ask_netbios(uint8_t *b, uint32_t id)   /* node status of "*" */
{
    uint32_t i, o = ask_head(b, id, 0u);
    b[o++] = 32;
    b[o++] = 'C';
    b[o++] = 'K';
    for (i = 0; i < 30u; i++)
        b[o++] = 'A';
    b[o++] = 0;
    return ask_end(b, o, 0x21u);
}
static const char *oui_name(const uint8_t *mac)   /* 0: not known */
{
    uint32_t k = (uint32_t)mac[0] << 16 | (uint32_t)mac[1] << 8 | mac[2], lo = 0, hi = sizeof OUI / sizeof OUI[0];
    if (mac[0] & 2u)
        return "private MAC";            /* (made up by the device, as phones do) */
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2u;
        if (OUI[m] >> 8 < k)
            lo = m + 1u;
        else
            hi = m;
    }
    return lo < sizeof OUI / sizeof OUI[0] && OUI[lo] >> 8 == k ? OUI_NAME[OUI[lo] & 255u] : 0;
}
