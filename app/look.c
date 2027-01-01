/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* How it looks: the settings kept, the themes, the text in three sizes, the rows of every list (the picked one big).
 * No meaning by colour alone: a warning has its sign, a line in a graph its name. */
#define SET_MAGIC 0x4C45u
static struct { uint16_t magic; uint8_t ver, theme, silent, bright, ping, spare; } set = {SET_MAGIC, 2, 0, 0, 3, 1, 0};
static uint32_t set_t;                   /* ms of the last change not yet saved, 0 none */

struct theme {
    const char *name, *what;
    uint16_t back, text, lab, dim, line, sel, good, warn, bt, two, three, barg, barw, on;   /* on: text on good */
};
static const struct theme THEME[] = {
    {"Leadline", "teal on black", 0, 0xFFFF, RGB(190, 190, 198), RGB(125, 125, 135), RGB(50, 50, 58), RGB(34, 40, 48),
     RGB(79, 209, 197), RGB(255, 138, 61), RGB(96, 165, 250), RGB(242, 209, 107), RGB(181, 140, 255), RGB(28, 74, 70), RGB(110, 60, 30), 0},
    /* a kind of colour blindness each: good, warning and the graph's lines far apart as that eye sees them (computed with
     * Machado's model; the blue and orange are Okabe and Ito's) */
    {"Deuteranopia", "green-blind: blue, orange", 0, 0xFFFF, RGB(200, 200, 205), RGB(130, 130, 138), RGB(55, 55, 62), RGB(32, 38, 52),
     RGB(86, 180, 233), RGB(230, 159, 0), RGB(225, 225, 235), RGB(240, 228, 66), RGB(200, 90, 0), RGB(24, 62, 88), RGB(105, 72, 0), 0},
    {"Protanopia", "red-blind: blue, yellow", 0, 0xFFFF, RGB(200, 200, 205), RGB(130, 130, 138), RGB(55, 55, 62), RGB(32, 38, 52),
     RGB(70, 165, 240), RGB(255, 210, 50), RGB(205, 205, 255), RGB(255, 240, 170), RGB(170, 140, 30), RGB(20, 58, 92), RGB(112, 92, 16), 0},
    {"Tritanopia", "blue-blind: teal, red", 0, 0xFFFF, RGB(200, 200, 205), RGB(130, 130, 138), RGB(55, 55, 62), RGB(36, 42, 46),
     RGB(0, 205, 190), RGB(255, 90, 90), RGB(255, 190, 205), RGB(245, 245, 245), RGB(205, 50, 90), RGB(0, 72, 66), RGB(112, 34, 40), 0},
    {"Black and white", "no colour, most contrast", 0, 0xFFFF, 0xFFFF, RGB(170, 170, 170), RGB(110, 110, 110), RGB(45, 45, 45),
     0xFFFF, 0xFFFF, 0xFFFF, RGB(175, 175, 175), RGB(115, 115, 115), RGB(70, 70, 70), RGB(150, 150, 150), 0},
    {"Daylight", "dark on white", 0xFFFF, 0, RGB(60, 60, 66), RGB(125, 125, 130), RGB(190, 190, 195), RGB(222, 232, 236),
     RGB(0, 110, 104), RGB(190, 70, 0), RGB(20, 80, 190), RGB(150, 110, 0), RGB(115, 60, 190), RGB(170, 215, 210), RGB(245, 195, 160), 0xFFFF},
    {"Night", "red, easy on dark eyes", 0, RGB(255, 120, 100), RGB(200, 84, 70), RGB(140, 56, 46), RGB(66, 24, 20), RGB(44, 14, 12),
     RGB(255, 96, 76), RGB(255, 190, 90), RGB(230, 90, 120), RGB(255, 160, 120), RGB(180, 70, 60), RGB(84, 28, 22), RGB(110, 72, 24), 0},
};
#define THEMES (sizeof THEME / sizeof THEME[0])
#define TH THEME[set.theme]
#define T_BACK TH.back
#define T_TEXT TH.text
#define T_LAB TH.lab
#define T_DIM TH.dim
#define T_LINE TH.line
#define T_SEL TH.sel
#define T_GOOD TH.good
#define T_WARN TH.warn
#define T_BT TH.bt

static void set_changed(void) { set_t = plat_ms() | 1u; }
static void set_save(void)
{
    set_t = 0;
    (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
}
static void set_load(void)
{
    uint8_t b[sizeof set];
    int n = plat_store_load(OBJ_SETTINGS, b, sizeof b);
    if (n >= 6 && b[0] == (SET_MAGIC & 255u) && b[1] == SET_MAGIC >> 8 && (b[2] == 1u || b[2] == 2u)) {
        memcpy(&set, b, (uint32_t)n);    /* (1.0 had no ping length yet: it stays medium) */
        if (set.ver == 1u && set.theme > 1u)
            set.theme += 2u;             /* (0.7 had one theme for colour blindness, three now) */
        set.ver = 2;
    }
    if (set.theme >= THEMES)
        set.theme = 0;
    if (set.ping > 2u)
        set.ping = 1;
    if (set.bright > 3u)
        set.bright = 3;
}

/* ---- text: FONT_L (32) for the picked row, FONT_M (24) for what matters, FONT_B (16, bold) for the rest */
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
static void text_right(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x - text_w(&FONT_B, s), y, &FONT_B, s, c); }
static void big_right(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x - text_w(&FONT_M, s), y, &FONT_M, s, c); }
static void ssid_text(char t[33], const uint8_t *s, int32_t n)   /* as the screen's font has it */
{
    int32_t v, k = 0;
    for (v = 0; v < n && v < 32; v++) {
        if (s[v] >= 0x80u && s[v] < 0xC0u) {   /* the rest of a UTF-8 character: one sign for it all, a quote as itself */
            if (s[v] == 0x99u && k > 0 && v > 0 && s[v - 1] == 0x80u)
                t[k - 1] = '\'';
        } else
            t[k++] = s[v] >= 32u && s[v] < 127u ? (char)s[v] : '?';
    }
    t[k] = 0;
}

/* ---- a page: its head, its rows, its foot (what the buttons do) */
#define TOP_H 24
#define FOOT_Y 217
#define R_OFF 34
#define R_ON 54
static void head(const char *a, const char *b, uint16_t c)
{
    cv_text(6, 3, &FONT_B, a, c);
    text_right(234, 3, b, T_LAB);
    {   /* the battery, where there is room for it: three bars, a plug's line when a computer feeds it */
        int32_t v = plat_battery(), x = text_w(&FONT_B, a) + 16, i;
        if (v >= 0 && x + 30 < 234 - text_w(&FONT_B, b)) {
            uint16_t f = v ? T_LAB : T_WARN;
            cv_rect(x, 6, 20, 11, f);
            cv_rect(x + 20, 9, 2, 5, f);
            cv_rect(x + 1, 7, 18, 9, T_BACK);
            for (i = 0; i < (v > 3 ? 3 : v); i++)
                cv_rect(x + 2 + i * 6, 8, 5, 7, v > 3 ? T_GOOD : f);
            if (!v)
                cv_text(x + 7, 3, &FONT_B, "!", T_WARN);
        }
    }
    cv_rect(0, TOP_H - 2, 240, 1, T_LINE);
}
static void foot(const char *ok, const char *right)
{
    cv_rect(0, FOOT_Y, 240, 1, T_LINE);
    if (ok) {
        cv_rect(6, FOOT_Y + 4, text_w(&FONT_B, "SEQ") + 8, 17, T_GOOD);   /* the button as a button */
        cv_text(10, FOOT_Y + 4, &FONT_B, "SEQ", TH.on);
        cv_text(20 + text_w(&FONT_B, "SEQ"), FOOT_Y + 4, &FONT_B, ok, T_TEXT);
    }
    if (right)
        text_right(234, FOOT_Y + 4, right, T_LAB);
}
struct row {
    const char *name, *right, *sub, *sub2;   /* sub, sub2: under the picked one, left and right */
    uint16_t c, rc;                      /* the name's colour, the right one's and the bar's */
    int32_t bar;                         /* 0..228, -1 none */
};
static void fit(char *t, const felucca_font_t *f, int32_t w)   /* too long: cut, two dots */
{
    int32_t k = text_len(t);
    while (k > 2 && text_w(f, t) > w)
        put(t + --k - 2, "..");
}
static int32_t row_draw(int32_t y, int on, const struct row *r)   /* -> where the next one goes */
{
    char t[40];
    int32_t w = 226 - (r->right && r->right[0] ? text_w(&FONT_M, r->right) + 8 : 0);
    put(t, r->name);
    if (!on) {
        fit(t, &FONT_M, w);
        cv_text(6, y + 2, &FONT_M, t, r->c);
        if (r->right)
            big_right(234, y + 2, r->right, r->rc);
        if (r->bar >= 0)
            cv_rect(6, y + 28, r->bar, 2, r->rc);
        return y + R_OFF;
    }
    cv_rect(0, y - 1, 240, R_ON - 1, T_SEL);
    cv_rect(0, y - 1, 3, R_ON - 1, T_GOOD);
    if (text_w(&FONT_L, t) <= w)
        cv_text(8, y - 1, &FONT_L, t, r->c);
    else {
        fit(t, &FONT_M, w);
        cv_text(8, y + 4, &FONT_M, t, r->c);
    }
    if (r->right)
        big_right(234, y + 4, r->right, r->rc);
    if (r->sub)
        cv_text(8, y + 31, &FONT_B, r->sub, T_LAB);
    if (r->sub2 && text_w(&FONT_B, r->sub ? r->sub : "") + text_w(&FONT_B, r->sub2) < 222)
        text_right(234, y + 31, r->sub2, T_LAB);
    if (r->bar >= 0)
        cv_rect(8, y + 48, r->bar * 224 / 228, 3, r->rc);
    return y + R_ON;
}
static int32_t window_top(int32_t top, int32_t sel, int32_t n, int32_t vis)   /* the first row shown, the picked one in sight */
{
    top = top > sel ? sel : top;
    top = sel >= top + vis ? sel - vis + 1 : top;
    return top > n - vis ? (n > vis ? n - vis : 0) : top;
}
static void more(int32_t top, int32_t n, int32_t vis, int32_t y0)   /* a bar at the edge: where in the list */
{
    int32_t h = FOOT_Y - y0;
    if (n > vis)
        cv_rect(238, y0 + h * top / n, 2, h * vis / n, T_DIM);
}
