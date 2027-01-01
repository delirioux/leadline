#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Leadline's few lines in fm1-base (MPL-2.0, as the files they change): ICMP and TCP answers handed to the app, and a scan that
# stays on one channel; how wide a network is, its whole beacon; every DHCP
# offer; Bluetooth's beacons, requests and classic devices; an identity without the version (id_fixed). tools/patch_base.sh [CHECKOUT]; does nothing when it is done already.
set -e
D="$(cd "${1:-$(dirname "$0")/..}" && pwd)"
[ -f "$D/patches/fm1-base.patch" ] || exit 0
grep -q app_bt_classic "$D/base/include/plat.h" && exit 0
if grep -q raw_rx "$D/base/wifi/wifi_ip.h"; then
    echo "base/ has an older patch: git -C base checkout . and run this again" >&2
    exit 1
fi
git -C "$D/base" apply "$D/patches/fm1-base.patch"
