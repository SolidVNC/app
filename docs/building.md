# Build the apps

CMake downloads the source of the client and the core. Each dependency has a
fixed commit.

## Shared code

You need CMake 3.24, Ninja and a C++20 compiler.

```sh
cmake -S native -B build -G Ninja
cmake --build build
ctest --test-dir build
```

| Option | Function |
| --- | --- |
| `SOLIDVNC_APP_TESTS` | Build the tests and the test server |
| `SOLIDVNC_APP_BENCH` | Build the benchmarks |
| `SOLIDVNC_WERROR` | Stop on a compiler warning |
| `SOLIDVNC_SANITIZE` | Sanitizers, for example `address,undefined` |

Set the environment variable `FETCHCONTENT_BASE_DIR` to keep the dependencies
for more than one build directory. Use a different directory for each
processor and system.

## Android

You need Java 17 or later, and the Android SDK with platform 37, NDK
29.0.14206865 and CMake 3.31.5. Android Studio installs them.

```sh
cd android
./gradlew assembleDebug
```

| Gradle property | Function |
| --- | --- |
| `solidvnc.abis` | The processors, for example `arm64-v8a`. One processor makes the build faster |
| `solidvnc.ndk` | A different version of the NDK |

The release build has no signature, and `android/sign.sh` adds one. Android 8 and later can use the app.

## iPhone and iPad

You need a Mac with Xcode 16 or later, CMake, Ninja and XcodeGen.

```sh
brew install cmake ninja xcodegen
xcodegen --spec ios/project.yml
open ios/SolidVNC.xcodeproj
```

Xcode starts `ios/build-native.sh`, which builds the C++ code. Do not change
the Xcode project: change `project.yml`, and make the project again. To use a
real device, select your team in the settings for signing.

iOS 16 and later can use the app. The simulator needs a Mac with an Apple
processor.
