# Dependencies

| Part | Use | License |
| --- | --- | --- |
| [SolidVNC client](https://github.com/SolidVNC/client) | The viewer library | The same as the app |
| [SolidVNC core](https://github.com/SolidVNC/core) | The protocols, TLS and the decoders | The same as the app |
| Mbed TLS, zlib, zstd, Opus | Parts of the core | Refer to the core |
| doctest | Tests only | MIT |
| AndroidX, Jetpack Compose, Kotlin | The Android app | Apache-2.0 |
| UI Automator, JUnit | Tests only | Apache-2.0, EPL-1.0 |

The iPhone and iPad app uses only the frameworks of Apple.

`native/cmake/dependencies.cmake` has the commit of the client.
`android/gradle/libs.versions.toml` has the versions for Android. The app shows
the license notices of the C++ parts in **About SolidVNC**.
