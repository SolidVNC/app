#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Start the test server, operate an app, and examine the input that the
# server receives. The test of each app does the same steps.
#
# Parameters:
#   1    The path of test_server.
#   2    The directory for the log of the server.
#   3..  The command that operates the app.
set -euo pipefail

server=$1
results=$2
shift 2
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$results"
log=$results/server.log
gunzip -c "$here/desktop.ppm.gz" >"$results/desktop.ppm"

# The server operates until its standard input ends.
mkfifo "$results/input"
"$server" "$results/desktop.ppm" 5999 <"$results/input" >"$log" 2>&1 &
pid=$!
exec 3>"$results/input"
trap 'exec 3>&-; wait $pid || true; rm -f "$results/input" "$results/desktop.ppm"' EXIT
for _ in $(seq 50); do grep -q '^catchphrase' "$log" && break; sleep 0.1; done

"$@"

cat "$log"
# Ctrl+Esc, and then the text. 48 is "H", and e9 is "é".
for line in '^user ' '^connected' '^key ffe3 down' '^key ff1b down' '^key ff1b up' '^key ffe3 up' \
  '^key 48 down' '^key e9 down' '^disconnected'; do
  grep -q "$line" "$log" || { echo "The server did not receive: $line"; exit 1; }
done
# The click must be near the center of the 1280x800 screen.
awk '/^pointer [0-9]+ [0-9]+ 1$/ && $2 > 600 && $2 < 680 && $3 > 360 && $3 < 440 { found = 1 }
     END { if (!found) { print "There is no click in the center."; exit 1 } }' "$log"
# The app must decode the video. If it cannot, the server stops it after one to three frames.
awk '/^video / && $2 >= 5 { found = 1 } END { if (!found) { print "The app did not show the video."; exit 1 } }' "$log"
echo "The server received all of the input."
