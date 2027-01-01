#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Leadline's few lines in fm1-base (MPL-2.0, as the files they change): ICMP and TCP answers handed to the app, and a scan that
# stays on one channel; an identity without the version (id_fixed). tools/patch_base.sh [CHECKOUT]; does nothing when it is done already.
set -e
D="$(cd "${1:-$(dirname "$0")/..}" && pwd)"
[ -f "$D/patches/fm1-base.patch" ] || exit 0
grep -q raw_rx "$D/base/wifi/wifi_ip.h" || git -C "$D/base" apply "$D/patches/fm1-base.patch"
