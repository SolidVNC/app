#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Align and sign an APK file. Android does not install a file without a
# signature, and updates an app only if the new file has the same key.
#
# Usage: sign.sh INPUT.apk OUTPUT.apk
#
# Environment:
#   ANDROID_HOME       The directory of the Android SDK.
#   SIGN_KEYSTORE      The PKCS #12 file with the key, as base64. Without it, the
#                      script makes a key that only this file uses.
#   SIGN_KEY_PASSWORD  The password of that file.
set -euo pipefail
input=$1 output=$2
tools=$(find "$ANDROID_HOME/build-tools" -mindepth 1 -maxdepth 1 | sort -V | tail -n 1)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

if [ -n "${SIGN_KEYSTORE:-}" ]; then
  base64 -d <<<"$SIGN_KEYSTORE" >"$work/key.p12"
else
  echo 'There is no key. This file gets its own one, thus it cannot update an installed app.'
  SIGN_KEY_PASSWORD=$(openssl rand -hex 16)
  export SIGN_KEY_PASSWORD
  keytool -genkeypair -keystore "$work/key.p12" -storetype PKCS12 -storepass:env SIGN_KEY_PASSWORD \
    -alias solidvnc -keyalg RSA -keysize 3072 -validity 10000 -dname 'CN=SolidVNC test build'
fi
mkdir -p "$(dirname "$output")"
"$tools/zipalign" -f -P 16 4 "$input" "$work/aligned.apk"
"$tools/apksigner" sign --ks "$work/key.p12" --ks-pass env:SIGN_KEY_PASSWORD --out "$output" "$work/aligned.apk"
rm -f "$output.idsig"
"$tools/apksigner" verify --print-certs "$output"
ls -l "$output"
