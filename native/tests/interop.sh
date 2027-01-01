#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Test the C interface with the servers of other projects: TigerVNC for VNC,
# and xrdp for Windows Remote Desktop. Each test examines the encryption, the
# password, the picture and the keyboard.
#
# Parameters:
#   1  The path of c_viewer.
set -euo pipefail

viewer=$(realpath "$1")
work=$(mktemp -d)
display=:87
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$work"' EXIT

# Wait until a server is ready.
#   $1  the text in its log
#   $2  the log
wait_for() {
  for _ in $(seq 50); do grep -q "$1" "$2" 2>/dev/null && return; sleep 0.1; done
  echo "error: the server did not start" >&2
  cat "$2" >&2
  exit 1
}

# Connect to a server, and type a text in the terminal.
#   $1  the name of the server
#   $2  its address
#   $3  the size that the screen must have
examine() {
  # The shell in the terminal writes the text that the viewer types.
  rm -f "$work/typed"
  DISPLAY=$display xterm -geometry 160x50+0+0 -e sh -c "read line; echo \"\$line\" >'$work/typed'" &
  sleep 1
  "$viewer" "$work/data" "$2" secret 'Hello, Wörld+1' | tee "$work/output"
  grep -qx "size $3" "$work/output"
  for _ in $(seq 30); do [ -s "$work/typed" ] && break; sleep 0.1; done
  cat "$work/typed"
  grep -q '^Hello, W.*rld+1$' "$work/typed"
  echo "The test with $1 is successful."
}

# The screen has the smallest size that the app asks for, thus xrdp does not
# change it. xrdp connects to TigerVNC without TLS.
echo secret | tigervncpasswd -f >"$work/password"
Xtigervnc "$display" -rfbport 5987 -localhost -geometry 1024x768 -desktop "Tiger test" \
  -SecurityTypes TLSVnc,VncAuth -PasswordFile "$work/password" >"$work/server.log" 2>&1 &
wait_for Listening "$work/server.log"
examine TigerVNC localhost::5987 '1024 768'
grep -q '^name Tiger test' "$work/output"

# xrdp shows the same screen to a Remote Desktop client.
openssl req -x509 -newkey rsa:2048 -nodes -days 30 -subj /CN=interop \
  -keyout "$work/key.pem" -out "$work/certificate.pem" 2>/dev/null
cat >"$work/xrdp.ini" <<EOF
[Globals]
ini_version=1
port=tcp://127.0.0.1:5983
security_layer=tls
certificate=$work/certificate.pem
key_file=$work/key.pem
autorun=Tiger
use_fastpath=both
max_bpp=32
[Logging]
LogFile=$work/xrdp.log
LogLevel=INFO
EnableSyslog=false
[Tiger]
name=Tiger
lib=libvnc.so
username=na
password=secret
ip=127.0.0.1
port=5987
EOF
xrdp -n -c "$work/xrdp.ini" >"$work/xrdp.out" 2>&1 &
wait_for 'starting xrdp\|listening' "$work/xrdp.log"
sleep 1
examine xrdp rdp://localhost:5983 '1024 768'
