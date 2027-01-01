#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Run the test of the app on a simulator of an iPhone.
#
# Parameters:
#   1  The derived data directory of xcodebuild build-for-testing.
#   2  The directory for the screenshots.
set -euo pipefail

build=$1
results=$2
phone=$(xcrun simctl list devices available --json |
  python3 -c 'import json, sys
devices = [d for group in json.load(sys.stdin)["devices"].values() for d in group]
print(next(d["udid"] for d in devices if d["name"].startswith("iPhone")))')
xcrun simctl bootstatus "$phone" -b >/dev/null

bundle=$PWD/build/test.xcresult
rm -rf "$bundle"
code=0
xcodebuild test-without-building -xctestrun "$(echo "$build"/Build/Products/*.xctestrun)" \
  -destination "id=$phone" -resultBundlePath "$bundle" | tee "$results/test.txt" | grep -E 'Test |error:' || code=$?

# The names of the files are in a list beside them.
xcrun xcresulttool export attachments --path "$bundle" --output-path "$results/attachments"
python3 - "$results" <<'P'
import json, pathlib, sys
results = pathlib.Path(sys.argv[1])
folder = results / "attachments"
for test in json.loads((folder / "manifest.json").read_text()):
    for item in test["attachments"]:
        name = item["suggestedHumanReadableName"].split("_")[0]
        (folder / item["exportedFileName"]).rename(results / (name + pathlib.Path(item["exportedFileName"]).suffix))
P
rm -r "$results/attachments"
exit $code
