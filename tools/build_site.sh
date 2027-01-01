#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# One branch's checkout, built and made into a site: tools/build_site.sh CHECKOUT main|dev OUT_DIR
# main's site is the root and links to dev/; dev's goes in dev/ and links back.
set -e
D="$(cd "$1" && pwd)"; BRANCH="$2"; OUT="$3"
V="$(sed -n 's/^# version: *//p' "$D/app/fm1.toml")"
[ -n "$V" ] || { echo "no '# version:' line in $D/app/fm1.toml"; exit 1; }
"$D/base/tools/setup_toolchain.sh" --only jieli,ac79-sdk,zig
python3 "$D/base/tools/build.py" "$D/app" --host
"$D/app/build/host/leadline_host" "$D/tests/scan.txt" "$D/app/build/host"
python3 "$D/base/tools/build.py" "$D/app" --release "$V"
python3 "$D/base/tools/build.py" "$D/app" --web --release "$V"
L="$D/app/site/landing.md"; cp "$L" "$L.keep"
if [ "$BRANCH" = dev ]; then
    sed -i '1s/$/ dev/; 2a **The newest build, from the dev branch.** [To the main build](../)\n' "$L"
else
    printf '\n[The newest build, from the dev branch](dev/)\n' >> "$L"
fi
python3 "$D/base/tools/make_site.py" "$D/app" "$D/app/build/leadline-$V.fwsc" "$V" "$OUT"
mv "$L.keep" "$L"
