#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Test the C interface with a TigerVNC server: the encryption, the password,
# the picture and the keyboard.
#
# Parameters:
#   1  The path of c_viewer.
set -euo pipefail

viewer=$(realpath "$1")
work=$(mktemp -d)
display=:87
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$work"' EXIT

echo secret | tigervncpasswd -f >"$work/password"
Xtigervnc "$display" -rfbport 5987 -localhost -geometry 1000x700 -desktop "Tiger test" \
  -SecurityTypes TLSVnc -PasswordFile "$work/password" >"$work/server.log" 2>&1 &
for _ in $(seq 50); do grep -q 'Listening' "$work/server.log" && break; sleep 0.1; done

# The shell in the terminal writes the text that the viewer types.
DISPLAY=$display xterm -geometry 160x50+0+0 -e sh -c "read line; echo \"\$line\" >'$work/typed'" &
sleep 1

"$viewer" "$work/data" localhost::5987 secret 'Hello, Wörld+1' | tee "$work/output"
grep -qx 'size 1000 700' "$work/output"
grep -q '^name Tiger test' "$work/output"
for _ in $(seq 30); do [ -s "$work/typed" ] && break; sleep 0.1; done
cat "$work/typed"
grep -q '^Hello, W.*rld+1$' "$work/typed"
echo "The test with TigerVNC is successful."
