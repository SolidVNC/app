# Tests

| Test | What it examines |
| --- | --- |
| `native/tests/test_*.cpp` | Touches, keys, view position, files, and the full C interface against a server of the core |
| `native/tests/interop.sh` | The encryption, the password, the picture and the keyboard with the servers TigerVNC (VNC) and xrdp (Windows Remote Desktop) |
| `ConnectionTest` in `android/` and `ios/` | Operates the app on an emulator or a simulator, as a person does |
| `native/bench/bench_touch.cpp` | The time for each touch. Refer to [benchmarks.md](benchmarks.md) |

The test of the video needs the H.264 functions of the computer. Without them,
it does nothing. To make this a failure, set `SOLIDVNC_NEEDS_VIDEO=1`. On Ubuntu,
install `gstreamer1.0-plugins-base` and `gstreamer1.0-plugins-bad`.

## Test the apps

`tests/ui/run.sh` starts `test_server`, which shows a picture of a desktop and
writes its input to a log. The script then runs the test of the app, and
examines the log: the click, Ctrl+Esc and the text must come to the server. The
key "é" starts a video of three seconds. If the app cannot decode it, the server
sends no more H.264 frames, and the test fails.

```sh
cmake -S native -B build -G Ninja && cmake --build build --target test_server

# Android, with a connected emulator
(cd android && ./gradlew assembleDebug assembleDebugAndroidTest)
tests/ui/run.sh build/tests/test_server screenshots tests/ui/android.sh screenshots

# iPhone, on a Mac
xcodebuild build-for-testing -project ios/SolidVNC.xcodeproj -scheme SolidVNC \
  -destination 'generic/platform=iOS Simulator' -derivedDataPath build/ios
tests/ui/run.sh build/tests/test_server screenshots tests/ui/ios.sh build/ios screenshots
```

The directory `screenshots` gets a picture of each screen.

## CI

A pull request builds and tests only the parts that changed:

| Change | Jobs |
| --- | --- |
| `native/` without its tests | All |
| `native/tests/` | Shared code. Changes to the test server also start the apps |
| `android/` | Android |
| `ios/` | iPhone and iPad |

A merge to `main` starts all jobs, and builds the Android release for all
processors. The jobs keep the dependencies, the packages and the object files
for the next run. The pictures of the screens are in the artifacts of a run.
