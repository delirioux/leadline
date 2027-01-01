#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# One branch's checkout, built and made into a site: tools/build_site.sh CHECKOUT main|dev OUT_DIR
# main's site is the root and links to dev/; dev's goes in dev/ and links back.
set -e
D="$(cd "$1" && pwd)"; BRANCH="$2"; OUT="$3"
"$(dirname "$0")/patch_base.sh" "$D"
V="$(sed -n 's/^# version: *//p' "$D/app/fm1.toml")"
[ -n "$V" ] || { echo "no '# version:' line in $D/app/fm1.toml"; exit 1; }
if [ -z "$BUILT" ]; then                  # BUILT=1: this checkout is built already, only its site is made
N=1                                       # (a download can fail for a moment: three tries)
until "$D/base/tools/setup_toolchain.sh" --only jieli,ac79-sdk,zig; do
    [ $N -lt 3 ] || exit 1
    N=$((N + 1)); echo "the toolchain's download failed, try $N"; sleep 20
done
python3 "$D/base/tools/build.py" "$D/app" --host
for T in "$D"/tests/*.txt; do "$D/app/build/host/leadline_host" "$T" "$D/app/build/host"; done
for T in arp names raw qr width beacon; do
    [ -f "$D/tests/${T}_test.c" ] || continue
    cc -w -g -fsanitize=address,undefined -fno-sanitize-recover -I"$D/base/wifi" -I"$D/app" "$D/tests/${T}_test.c" -o "$D/app/build/${T}_test"
    "$D/app/build/${T}_test"
done
python3 "$D/base/tools/build.py" "$D/app" --release "$V"
python3 "$D/base/tools/build.py" "$D/app" --web --release "$V"
fi
L="$D/app/site/landing.md"; cp "$L" "$L.keep"
if [ "$BRANCH" = dev ]; then
    sed -i '1s/$/ dev/; 2a **The newest build, from the dev branch.** [To the main build](../)\n' "$L"
else
    printf '\n[The newest build, from the dev branch](dev/)\n' >> "$L"
fi
python3 "$D/base/tools/make_site.py" "$D/app" "$D/app/build/leadline-$V.fwsc" "$V" "$OUT"
mv "$L.keep" "$L"
# no m-bootloader offer (the installer changes the firmware only) no crash report section, and a plain backup warning
python3 - "$OUT/install/index.html" <<'P'
import re, sys
p = sys.argv[1]
s, n = re.subn(r'"boot": \{[^{}]*\}', '"boot": null', open(p, encoding="utf-8").read())
if n != 1:
    sys.exit(f"{p}: the m-bootloader entry not found ({n})")
for a, b in (('confirmbak: "Installing can lose what {N} has saved."', 'confirmbak: "Everything on the FM-1 will be gone: presets, patterns, songs, samples and settings, of any firmware. Save what you want to keep with that firmware\'s own backup, before you install."'),
             ('confirmbak: "書き込みで {N} に保存したものが消えることがあります。"', 'confirmbak: "FM-1 に保存したもの（プリセット、パターン、曲、サンプル、設定）は、どのファームウェアのものもすべて消えます。残したいものは、書き込む前にそのファームウェアでバックアップしてください。"')):
    a = a.replace("{N}", "LEADLINE")
    if s.count(a) != 1:
        sys.exit(f"{p}: the backup warning not found ({a})")
    s = s.replace(a, b)
for a, b in (('  <h2 data-t="reporth">', '  <p><a href="../" data-t="manual">'), ("/* the crash report:", "</script>\n</body>")):
    i = s.find(a)
    j = s.find(b, i)
    if i < 0 or j < 0:
        sys.exit(f"{p}: the crash report section not found ({a})")
    s = s[:i] + s[j:]
for a, b in (('    <p class="opt"><input type="checkbox" id="bakok"><label for="bakok" data-t="bakok"></label></p>\n', ""),   # the warning, no tick to set
             ('id="confirmgo" value="go" disabled', 'id="confirmgo" value="go"'),
             ('$("bakok").addEventListener("change", () => { $("confirmgo").disabled = !$("bakok").checked; });\n', "")):
    if s.count(a) != 1:
        sys.exit(f"{p}: the backup tick not found ({a})")
    s = s.replace(a, b)
s, n = re.subn(r'  \$\("bakok"\)\.checked = false;[^\n]*\n  \$\("confirmgo"\)\.disabled = true;\n', "", s)
if n != 1:
    sys.exit(f"{p}: the backup tick's reset not found")
open(p, "w", encoding="utf-8").write(s)
P
rm -f "$OUT"/firmware/m-bootloader-*
# the cheat sheet, shown on the page itself (the landing text knows links only)
cp "$D/docs/leadline-cheatsheet.png" "$D/docs/leadline-cheatsheet.pdf" "$OUT/"
python3 - "$OUT/index.html" <<'P'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
a = '<a href="leadline-cheatsheet.png">Cheat sheet</a>'
if s.count(a) != 1:
    sys.exit(f"{p}: the link to the cheat sheet not found")
s = s.replace(a, a.replace(">Cheat sheet<", '><img src="leadline-cheatsheet.png" alt="Cheat sheet: the buttons, the menu and the password entry" style="width:100%;height:auto;border-radius:10px"><'))
open(p, "w", encoding="utf-8").write(s)
P
python3 "$(dirname "$0")/dark_site.py" "$OUT"
