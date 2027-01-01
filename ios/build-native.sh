#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Build the C++ code for the app. Xcode starts this script, and gives the
# parameters as environment variables.
set -euo pipefail

# The programs of Homebrew are not in the path of Xcode.
export PATH="$PATH:/opt/homebrew/bin:/usr/local/bin"
build=$OBJROOT/native/$CONFIGURATION-$PLATFORM_NAME

# The simulator and the device need different builds of the dependencies.
if [ -n "${FETCHCONTENT_BASE_DIR:-}" ]; then
  export FETCHCONTENT_BASE_DIR=$FETCHCONTENT_BASE_DIR/$PLATFORM_NAME
fi
# CMake selects its own compiler and options for iOS. The variables of Xcode
# have an effect on the small programs that CMake uses for its tests.
unset SDKROOT LD LDFLAGS CFLAGS MACOSX_DEPLOYMENT_TARGET

# Debug also uses optimization, because the picture decoders are too slow without it.
if [ ! -f "$build/build.ninja" ]; then
  cmake -S "$SRCROOT/../native" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DSOLIDVNC_APP_TESTS=OFF \
    -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$PLATFORM_NAME" \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET="$IPHONEOS_DEPLOYMENT_TARGET"
fi
cmake --build "$build" --target solidvnc_mobile_all
