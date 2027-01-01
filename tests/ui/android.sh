#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Install the app and its test on the connected device, and run the test.
#
# Parameters:
#   1  The directory for the screenshots.
set -euo pipefail

results=$1
export PATH="$PATH:${ANDROID_HOME:-}/platform-tools"
here=$(cd "$(dirname "$0")" && pwd)
# Show why Android or the app stopped, if the test cannot continue.
trap 'adb logcat -d -b crash | tail -n 60' ERR
packages=$here/../../android/app/build/outputs/apk
adb install -r -t "$packages/debug/app-debug.apk"
adb install -r -t "$packages/androidTest/debug/app-debug-androidTest.apk"
adb shell pm clear org.solidvnc.app
adb logcat -c

adb shell am instrument -w org.solidvnc.app.test/androidx.test.runner.AndroidJUnitRunner | tee "$results/test.txt"
adb logcat -d >"$results/logcat.txt"
adb exec-out run-as org.solidvnc.app tar -c -C files/screenshots . | tar -x -C "$results" ||
  echo "There are no screenshots."
# The command am has no exit code for a test that fails.
grep -q '^OK (' "$results/test.txt" 
