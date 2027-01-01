/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* The pages around a joined network: the password, the addresses, the quality of one host, the three compared.
 * Each draws the whole screen; page_draw runs it once a band, the canvas holding half of it. */
/* ---- the password */
#define CH_COLS 7
static const char *const CHARS[] = {     /* OCT- and OCT+ change the set (KNOB 4 too); seven a row, so they are big */
    "abcdefghijklmnopqrstuvwxyz", "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "0123456789", " !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~",
};
static const char *const SET_NAME[] = {"abc", "ABC", "123", "#+="};
#define CH_SETS 4
static struct {
    struct plat_wifi_ap ap;
    char text[64];
    int32_t n, cur, set, at, want;       /* the set, the character in it; the column K1 chose, kept past a short row */
    uint32_t fails, addr_t;              /* addr_t: since when it waits for an address */
    uint8_t hide, joining, kept;
    const char *msg;
} ent;

static void entry_open(const struct plat_wifi_ap *a)
{
    char s[33];
    memset(&ent, 0, sizeof ent);
    ent.ap = *a;
    memcpy(s, a->ssid, a->ssid_len);
    s[a->ssid_len] = 0;
    ent.kept = plat_wifi_kept(s) != 0;
    ent.msg = a->sec != PLAT_WIFI_SEC_PSK ? a->sec == PLAT_WIFI_SEC_OPEN ? "open networks can't be joined" : "only WPA2 can be joined"
              : ent.kept ? "known: PLAY joins" : "";
}
static int entry_ready(void) { return ent.ap.sec == PLAT_WIFI_SEC_PSK && !ent.joining && (ent.n >= 8 || (ent.kept && !ent.n)); }
static void entry_wipe(void)             /* (volatile: the compiler must not leave it out) */
{
    volatile char *p = ent.text;
    uint32_t i;
    for (i = 0; i < sizeof ent.text; i++)
        p[i] = 0;
    ent.n = ent.cur = 0;
}
static void entry_join(void)
{
    ent.fails = plat_wifi_fails();
    ent.msg = "";
    if (plat_wifi_join_ssid(ent.ap.ssid, ent.ap.ssid_len, ent.n ? ent.text : 0) == 0)
        ent.joining = 1;
    else
        ent.msg = "not now, try again";
}
static void entry_poll(void)
{
    if (ent.joining && plat_wifi_fails() != ent.fails) {   /* what was typed stays, to put right */
        ent.joining = 0;
        switch (plat_wifi_fail()) {
        case WIFI_FAIL_NOT_FOUND: ent.msg = "not heard: too far away now?"; break;
        case WIFI_FAIL_AUTH: ent.msg = "it does not answer: too far away?"; break;
        case WIFI_FAIL_ASSOC: ent.msg = "refused: full, or only known devices"; break;
        case WIFI_FAIL_HANDSHAKE: ent.msg = "not let in: wrong password?"; break;
        case WIFI_FAIL_KEY: ent.msg = "wrong password"; break;
        case WIFI_FAIL_LOST: ent.msg = "let in, then sent away"; break;
        default: ent.msg = plat_wifi_why();
        }
    }
    if (!ent.joining || plat_wifi_state() != WIFI_ADDRESS)
        ent.addr_t = plat_ms();
}
static void entry_input(uint32_t down, const int32_t *e)
{
    int32_t i, len;
    if (down >> B_FX & 1u)
        ent.hide = (uint8_t)!ent.hide;
    if (ent.joining)
        return;
    if (down & (1u << B_OCTDN | 1u << B_OCTUP)) {   /* a set to the left, to the right */
        int32_t to = clamp(ent.set + (down >> B_OCTUP & 1u ? 1 : -1), 0, CH_SETS - 1);
        if (ent.set + to != 1)           /* (between small letters and capitals the same letter stays picked) */
            ent.at = to == ent.set ? ent.at : 0, ent.want = ent.at % CH_COLS;
        ent.set = to;
    }
    if (e[EN_K4]) {
        ent.set = clamp(ent.set + e[EN_K4], 0, CH_SETS - 1);
        ent.at = ent.want = 0;
    }
    len = text_len(CHARS[ent.set]);
    if (e[EN_K1]) {                      /* along, and round */
        ent.at = ((ent.at + e[EN_K1]) % len + len) % len;
        ent.want = ent.at % CH_COLS;
    }
    if (e[EN_K2]) {
        ent.at = clamp(ent.at / CH_COLS + e[EN_K2], 0, (len - 1) / CH_COLS) * CH_COLS + ent.want;
        ent.at = ent.at < len ? ent.at : len - 1;
    }
    ent.cur = clamp(ent.cur + e[EN_K3], 0, ent.n);
    if ((down >> B_SEQ & 1u) && ent.n < 63) {
        for (i = ent.n; i > ent.cur; i--)
            ent.text[i] = ent.text[i - 1];
        ent.text[ent.cur++] = CHARS[ent.set][ent.at];
        ent.text[++ent.n] = 0;
        ent.msg = "";
    }
    if ((down >> B_REC & 1u) && ent.cur > 0) {
        for (i = --ent.cur; i < ent.n; i++)
            ent.text[i] = ent.text[i + 1];
        ent.n--;
    }
    if ((down >> B_PLAY & 1u) && entry_ready())
        entry_join();
}
static void page_entry(void)
{
    static const char *const STEP[] = {"", "", "", "looking for it", "making the key", "knocking", "knocking", "shaking hands",
                                       "asking for an address", "", "asking for an address", ""};
    const char *chars = CHARS[ent.set];
    char t[68], *p;
    int32_t i, x, y, w;
    ssid_text(t, ent.ap.ssid, ent.ap.ssid_len);
    cv_text(6, 3, &FONT_B, t, T_LAB);
    p = put_int(t, ent.n);
    put(p, ent.n < 8 ? " of 8" : "");
    if (entry_ready())
        put(t, "PLAY: connect");
    cv_rect(230 - text_w(&FONT_B, t), 0, 240, 21, T_BACK);
    text_right(234, 3, t, entry_ready() ? T_GOOD : T_LAB);
    cv_rect(0, 22, 240, 32, T_SEL);
    for (i = 0; i < ent.n; i++)
        t[i] = ent.hide ? '*' : ent.text[i] == ' ' ? '_' : ent.text[i];
    t[ent.n] = 0;
    {   /* the cursor stays in sight */
        char c = t[ent.cur];
        t[ent.cur] = 0;
        w = text_w(&FONT_M, t);
        t[ent.cur] = c;
    }
    x = w > 210 ? 216 - w : 6;
    cv_text(x, 26, &FONT_M, t, T_TEXT);
    if (!ent.n)
        cv_text(14, 30, &FONT_B, "KNOB 1 and 2, SEQ adds", T_DIM);
    cv_rect(x + w, 25, 2, 26, T_GOOD);
    for (i = 0; chars[i]; i++) {
        int on = i == ent.at;
        char c[2] = {chars[i], 0};
        x = 1 + i % CH_COLS * 34;
        y = 57 + i / CH_COLS * 32;
        if (on)
            cv_rect(x, y, 34, 31, T_GOOD);
        if (c[0] == ' ')                 /* the space: a tray */
            cv_rect(x + 8, y + 20, 18, 3, on ? TH.on : T_TEXT);
        else
            cv_text(x + 17 - text_w(&FONT_M, c) / 2, y + 3, &FONT_M, c, on ? TH.on : T_TEXT);
    }
    cv_rect(0, 218, 240, 1, T_LINE);
    if (ent.joining && plat_ms() - ent.addr_t > 8000u)
        cv_text(6, 221, &FONT_B, "! password right, but no address (DHCP)", T_WARN);
    else if (ent.joining)
        cv_text(6, 221, &FONT_B, plat_wifi_why()[0] ? plat_wifi_why() : STEP[plat_wifi_step() % 12], T_GOOD);
    else if (ent.msg && ent.msg[0])
        cv_text(6, 221, &FONT_B, ent.msg, T_WARN);
    else {
        cv_text(6, 221, &FONT_B, "OCT-", ent.set ? T_TEXT : T_DIM);
        text_right(234, 221, "OCT+", ent.set < CH_SETS - 1 ? T_TEXT : T_DIM);
        for (i = 0, w = 0; i < CH_SETS; i++)
            w += text_w(&FONT_B, SET_NAME[i]) + (i ? 12 : 0);
        for (i = 0, x = 120 - w / 2; i < CH_SETS; i++)
            x = cv_text(x, 221, &FONT_B, SET_NAME[i], i == ent.set ? T_GOOD : T_LAB) + 12;
    }
}

/* ---- the addresses */
static char *put_ip(char *d, uint32_t ip)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        d = put_int(d, (int32_t)(ip >> (24u - 8u * i) & 255u));
        if (i < 3u)
            d = put(d, ".");
    }
    return d;
}
static void page_net(void)
{
    const char *const L[] = {"you", "router", "dns", "outside"};
    const uint32_t A[] = {my_addr(), host[H_GW].ip, lan.dns, lan.ext};
    char t[40], *p;
    uint32_t i, m;
    put(put_int(t, plat_wifi_rssi()), " dBm");
    head("Addresses", t, T_GOOD);
    ssid_text(t, ent.ap.ssid, ent.ap.ssid_len);
    cv_text(6, 30, &FONT_M, t, T_TEXT);
    for (i = 0; i < 4u; i++) {
        const int32_t y = 66 + (int32_t)i * 37;
        cv_text(6, y + 5, &FONT_B, L[i], T_LAB);
        p = A[i] ? put_ip(t, A[i]) : put(t, i == 3u ? "not known" : "none");
        if (!i) {
            for (m = 0; m < 32u && lan.mask << m & 0x80000000u; m++)
                ;
            p = put(p, "/");
            put_int(p, (int32_t)m);
        }
        big_right(234, y, t, A[i] ? i == 3u ? T_GOOD : T_TEXT : T_DIM);
    }
    foot(0, "HOME: back");
}

/* ---- the quality */
static uint32_t q_scale(uint32_t worst)  /* the graph's top, ms */
{
    static const uint16_t S[] = {20, 50, 100, 200, 500, 1000};
    uint32_t i = 0;
    while (i < 5u && worst > S[i])
        i++;
    return S[i];
}
static void q_line(uint32_t h, int32_t y, int32_t hh, uint32_t top, uint16_t c)
{
    int32_t px = 0, py = -1;
    uint32_t i;
    for (i = 0; i < Q_N; i++) {
        uint32_t v = q_at(h, i);
        int32_t x = 6 + (int32_t)i * 228 / (int32_t)(Q_N - 1u), yy;
        if (v >= Q_LOST) {
            py = -1;
            continue;
        }
        yy = y + hh - (int32_t)((v > top * 10u ? top * 10u : v) * (uint32_t)hh / (top * 10u));
        cv_line(py < 0 ? x : px, py < 0 ? yy : py, x, yy, c);
        cv_line(py < 0 ? x : px, (py < 0 ? yy : py) + 1, x, yy + 1, c);
        px = x;
        py = yy;
    }
}
static void q_grid(int32_t y, int32_t hh, uint32_t top)
{
    char t[12];
    cv_rect(6, y, 228, 1, T_LINE);
    cv_rect(6, y + hh / 2, 228, 1, T_LINE);
    cv_rect(6, y + hh, 228, 1, T_LINE);
    put_int(t, (int32_t)top);
    text_right(234, y + 1, t, T_DIM);
}
static uint16_t grade_c(int g) { return g == Q_OK ? T_GOOD : g == Q_WAIT ? T_DIM : T_WARN; }
static void page_quality(void)
{
    static const char *const L[] = {"best", "mean", "worst", "lost"};
    const int32_t y = 80, hh = 64;
    struct qs s;
    uint32_t i, top, tabs, h = lan.sel, v[4];
    char t[24], *p;
    int32_t x;
    q_stats(h, &s);
    top = q_scale(s.worst);
    if (h == H_DEV) {                    /* the device's address: its tab has the end of it */
        put_ip(t, host[h].ip);
        head("Quality", t, T_GOOD);
    } else
        head("Quality", "last 60 s", T_GOOD);
    if (s.last < Q_LOST)
        put_int(t, (int32_t)s.last);
    else
        put(t, "--");
    cv_text(6, 34, &FONT_L, t, s.last == Q_LOST ? T_WARN : T_TEXT);
    cv_text(12 + text_w(&FONT_L, t), 46, &FONT_B, "ms", T_LAB);
    p = put(t, "jitter ");
    put(put_int(p, (int32_t)s.jitter), " ms");
    big_right(234, 25, t, s.jitter > 20u ? T_WARN : T_LAB);
    p = put(t, "loss ");
    put(put_int(p, (int32_t)q_loss(&s)), " %");
    big_right(234, 51, t, s.lost >= 2u ? T_WARN : T_LAB);
    for (i = 0; i < Q_N; i++) {          /* a bar an answer, a full one where none came */
        uint32_t a = q_at(h, i);
        x = 5 + (int32_t)i * 228 / (int32_t)(Q_N - 1u);
        if (a == Q_LOST)
            cv_rect(x, y, 3, hh, T_WARN);
        else if (a != Q_NONE) {
            int32_t b = (int32_t)((a > top * 10u ? top * 10u : a) * (uint32_t)hh / (top * 10u));
            cv_rect(x, y + hh - b, 2, b, a > s.mean * 20u + 100u ? TH.barw : TH.barg);
        }
    }
    q_grid(y, hh, top);
    q_line(h, y, hh, top, T_GOOD);
    v[0] = s.best;
    v[1] = s.mean;
    v[2] = s.worst;
    v[3] = s.lost;
    for (i = 0; i < 4u; i++) {
        cv_text(6 + (int32_t)i * 60, 149, &FONT_B, L[i], T_LAB);
        if (s.n || i == 3u)
            put_int(t, (int32_t)v[i]);
        else
            put(t, "-");
        cv_text(6 + (int32_t)i * 60, 168, &FONT_M, t, T_TEXT);
    }
    cv_rect(0, 203, 240, 1, T_LINE);
    tabs = host[H_DEV].ip ? HOSTS : H_CMP;
    for (i = 0; i < tabs; i++) {
        int32_t w = 240 / (int32_t)tabs;
        const char *n = HOST_NAME[i];
        if (i == H_DEV) {
            t[0] = '.';
            put_int(t + 1, (int32_t)(host[i].ip & 255u));
            n = t;
        } else if (i == H_GW && tabs == HOSTS)
            n = "gw";
        x = (int32_t)i * w;
        if (i == h)
            cv_rect(x, 204, w, 36, T_SEL);
        if (q_grade(i) >= Q_POOR)
            cv_text(x + 5, 214, &FONT_B, "!", T_WARN);
        else
            cv_rect(x + 4, 218, 7, 8, grade_c(q_grade(i)));
        cv_text(x + 14, 214, &FONT_B, n, i == h ? T_TEXT : T_LAB);
    }
}
static void page_compare(void)
{
    const uint16_t C[H_CMP] = {T_GOOD, TH.two, TH.three};
    const int32_t y = 27, hh = 60;
    struct qs s[H_CMP];
    uint32_t h, worst = 0;
    const char *a, *b;
    char t[40];
    int warn;
    for (h = 0; h < H_CMP; h++) {
        q_stats(h, &s[h]);
        worst = s[h].worst > worst ? s[h].worst : worst;
    }
    head("Quality", "last 60 s", T_GOOD);
    worst = q_scale(worst);
    q_grid(y, hh, worst);
    for (h = H_CMP; h-- > 0u;)
        q_line(h, y, hh, worst, C[h]);
    text_right(136, 90, "ms", T_LAB);
    text_right(190, 90, "jitter", T_LAB);
    text_right(234, 90, "loss", T_LAB);
    for (h = 0; h < H_CMP; h++) {
        int32_t yy = 106 + (int32_t)h * 26;
        cv_rect(4, yy + 8, 9, 9, C[h]);
        cv_text(18, yy, &FONT_M, HOST_NAME[h], T_TEXT);
        if (s[h].n) {
            put_int(t, (int32_t)s[h].mean);
            big_right(138, yy, t, T_TEXT);
            put_int(t, (int32_t)s[h].jitter);
            big_right(188, yy, t, s[h].jitter > 20u ? T_WARN : T_LAB);
        }
        put(put_int(t, (int32_t)q_loss(&s[h])), "%");
        big_right(236, yy, t, s[h].lost >= 2u ? T_WARN : T_LAB);
    }
    cv_rect(0, 187, 240, 1, T_LINE);
    warn = q_verdict(&a, &b);
    put(put(t, warn ? "! " : ""), a);
    cv_text(6, 190, &FONT_M, t, warn ? T_WARN : q_grade(H_GW) == Q_WAIT ? T_LAB : T_GOOD);
    cv_text(6, 219, &FONT_B, b, T_LAB);
}
static void page_draw(void (*fn)(void))
{
    int32_t y;
    for (y = 0; y < 240; y += 120) {
        cv_begin(240, 120, T_BACK);
        cv_oy = -y;
        fn();
        cv_oy = 0;
        cv_blit(0, (uint32_t)y);
    }
}
