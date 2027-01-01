#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Install and start an Android emulator without a window, and wait for it.
# It uses the Android SDK in ANDROID_HOME.
#
# Parameters:
#   1  The system image, for example "android-36;google_apis;x86_64".
set -euo pipefail

image="system-images;$1"
tools=$ANDROID_HOME/cmdline-tools/latest/bin
export PATH="$PATH:$ANDROID_HOME/platform-tools"
# The two tools have different usual directories for the device.
export ANDROID_AVD_HOME=$HOME/.android/avd
mkdir -p "$ANDROID_AVD_HOME"
trap 'cat emulator.log || true' ERR
{ yes 2>/dev/null || true; } | "$tools/sdkmanager" --install "$image" emulator platform-tools >/dev/null ||
  { "$tools/sdkmanager" --list 2>/dev/null | grep 'system-images.*x86_64'; exit 1; }
echo no | "$tools/avdmanager" create avd --force --name test --package "$image" --device pixel_7
# The usual size is too small for the system and the app.
echo 'disk.dataPartition.size=6G' >>"$ANDROID_AVD_HOME/test.avd/config.ini"

"$ANDROID_HOME/emulator/emulator" -avd test -no-window -no-audio -no-boot-anim -no-snapshot \
  -gpu swiftshader_indirect -memory 4096 -cores 4 >emulator.log 2>&1 &
sleep 5
kill -0 $! || { cat emulator.log; exit 1; }
timeout 300 adb wait-for-device shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done'
# The animations make a test slow.
for name in window_animation_scale transition_animation_scale animator_duration_scale; do
  adb shell settings put global $name 0
done
# Android explains the full screen one time, above the app.
adb shell settings put secure immersive_mode_confirmations confirmed
adb shell input keyevent 82
# Android continues to start its services after this time. The test needs a quiet system.
for _ in $(seq 24); do
  [ "$(adb shell cat /proc/loadavg | cut -d. -f1)" -lt 4 ] && break
  sleep 5
done
