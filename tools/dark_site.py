#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 delirioux
"""The whole site dark, in the logo's colours, whatever the computer is set to: tools/dark_site.py SITE_DIR
fm1-base's pages take their colours from CSS variables; this gives them others."""
import sys
from pathlib import Path
BG, CARD, RULE, INK, DIM, TEAL, ORANGE, BAD = "#0b1d2a", "#122a3a", "#25455a", "#f2f5f7", "#a9bac6", "#4fd1c5", "#ff8a3d", "#ff8a73"
PAGE = {
    "index.html": f"--paper:{BG};--sheet:{CARD};--rule:{RULE};--ink:{INK};--muted:{DIM};--hot:{ORANGE};--hot-ink:{ORANGE};--hot-t:{CARD};--cool:{TEAL};--cool-t:{CARD}",
    "install/index.html": f"--bg:{BG};--fg:{INK};--dim:{DIM};--accent:{TEAL};--on-accent:{BG};--bad:{BAD};--focus:{ORANGE}",
    "emu/index.html": f"--ground:{BG};--ink:{INK};--muted:{DIM};--rule:{RULE};--accent:{TEAL};--teal:{TEAL};--card:{CARD};--bad:{BAD};--focus:{ORANGE}",
}
for name, v in PAGE.items():
    p = Path(sys.argv[1]) / name
    s = p.read_text(encoding="utf-8")
    if s.count("</head>") != 1:
        sys.exit(f"{p}: no single </head>")
    # :root:root: over the page's own light and dark sets; html: no white flash before the page is drawn
    extra = f".backup{{border-color:{ORANGE}}}.backup strong{{color:{ORANGE}}}" if "install" in name else ""
    s = s.replace("</head>", f'<meta name="color-scheme" content="dark">\n<style>:root:root:root{{{v};color-scheme:dark}}html{{background:{BG}}}{extra}</style>\n</head>')
    p.write_text(s, encoding="utf-8")
