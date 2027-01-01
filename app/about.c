/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* System, About: who made it. KNOB 1 scrolls. "#" a heading, "" a gap; a line fits 226 pixels of FONT_B. */
static const char *const ABOUT[] = {
    "#Leadline " APP_VERSION, "by delirioux, with Claude", "GPL-3.0", "github.com/delirioux/leadline", "",
    "#fm1-base", "Charles Vestal", "the platform under it", "",
    "#felucca-bsp and Felucca", "Leo Kuroshita, @kurogedelic", "Huegelton Instruments", "the FM-1's board support", "",
    "#Open Wi-Fi and Bluetooth", "Henri David", "Optimist, with w0ts", "",
    "#The screen while it installs", "Charles Vestal", "Henri David", "KarolGralewski, its keys", "Drew Robinson, the panel", "",
    "#Colours on newer FM-1s", "found by Jake Handy", "",
    "#Also in the base", "Kerem Kilic, Ellic Studio", "Adrien Tibi, Recursive Field", "Chris Farrell, the installer", "Julius Vitkauskas",
    "Drew Robinson", "curist, imijes, luchak, k8ie", "Denis Sablic, David Hilowitz", "Adro Morelos, Patrick", "agCepeda, Gabriel Gavilan",
    "Thomas Jansson, Kyle McCann", "Joel McNierney, mwedmark", "ignis, arnardo spippoli", "Kenneth MacKay, micro-ecc", "",
    "#Radio start-up data", "Zhuhai Jieli Technology", "Apache-2.0", "",
    "#The FM-1, and its update protocol", "M-VAVE", "not affiliated with Leadline", "",
    "#Letters", "The Barlow Project Authors", "SIL Open Font License", "",
    "#Makers of MAC addresses", "IEEE public registry", "by way of netaddr", "",
    "#Colours for colour blindness", "after Okabe and Ito", "",
    "Thank you, all of you.",
};
#define ABOUT_N ((int32_t)(sizeof ABOUT / sizeof ABOUT[0]))
#define ABOUT_H 20
#define ABOUT_VIS ((FOOT_Y - TOP_H) / ABOUT_H)
static int32_t about_top;
static void page_about(void)
{
    int32_t i;
    head("About", "KNOB 1: more", T_GOOD);
    for (i = 0; i < ABOUT_VIS && about_top + i < ABOUT_N; i++) {
        const char *s = ABOUT[about_top + i];
        int h = s[0] == '#';
        cv_text(h ? 6 : 14, TOP_H + 3 + i * ABOUT_H, &FONT_B, s + h, h ? T_GOOD : T_TEXT);
    }
    more(about_top, ABOUT_N, ABOUT_VIS, TOP_H);
    foot(0, "HOME: back");
}
