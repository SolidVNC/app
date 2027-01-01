# How the apps work

Each app has its own screens. The other code is C++, and the two apps share it.

```
 iPhone, iPad: Swift, SwiftUI, Metal     Android: Kotlin, Compose, OpenGL ES
                  |                                     | JNI
                  +-----------------+-------------------+
                                    |
                 native/include/solidvnc_mobile.h (C interface)
                                    |
             native/src: touches, keys, view position, files of the app
                                    |
          solidvnc_viewer: the library of the desktop client (address,
          trust, sign-in, clipboard, sound, small pictures)
                                    |
                solidvnc core: VNC, Citrix, TLS, picture decoders
```

## Directories

| Directory | Contents |
| --- | --- |
| `native/` | The shared C++ code, its tests and its benchmarks |
| `android/` | The Android app. `app/src/main/cpp` has the JNI functions and the drawing |
| `ios/` | The app for iPhone and iPad. `project.yml` describes the Xcode project |
| `tests/ui/` | The scripts that operate the apps against a test server |

## The shared C++ code

| Class | Function |
| --- | --- |
| `Viewport` | The zoom and the position of the remote picture in the view |
| `TouchControl` | Changes touches to mouse input. `DirectMode` and `TrackpadMode` have the differences |
| `KeyInput` | Changes text to keys, and keeps the condition of the modifier buttons |
| `AppData` | The saved computers, the last addresses, the small pictures and the known certificates |
| `Viewer` | One connection. It joins the classes above with the client library |

`solidvnc_mobile.h` is a C interface. Swift can use it directly, and the JNI
functions stay small: each one calls one C function.

## Threads

- The network has its own thread for each connection. When there are new events
  or pixels, it calls `wake`. There is only one call until the app reads the
  events.
- The app calls all other functions from its interface thread.
- `sv_viewer_draw()` is the exception. Android draws in the thread of its
  `GLSurfaceView`. The network waits while the app copies the pixels.

## Drawing

The remote picture is one texture. After a change, the app copies only the
areas that changed, and then makes the smaller copies (mipmaps) again. Without
these copies, small text is not legible when a large desktop is on a small
screen. The app draws only after a change, to use less energy.

The remote mouse pointer is a second texture with transparency. It has a
minimum size, because the remote pixels are very small on a telephone.

## Video

A SolidVNC server sends moving pictures as H.264. The core decodes them with
MediaCodec on Android, and with VideoToolbox on iPhone and iPad. The apps
contain no H.264 functions of their own. The setting **Show moving pictures as
video** stops this for one computer. Refer to the
[document of the core](https://github.com/SolidVNC/core/blob/main/docs/video.md).

## Text input

- **On-screen keyboard, Android:** `RemoteView` has an `InputConnection`. The
  keyboard can change a word until it is complete. `KeyInput::compose()`
  compares the old and the new word, and sends only the difference.
- **On-screen keyboard, iPhone and iPad:** An invisible text view receives the
  text. It sends the text when no input method changes it.
- **Real keyboard:** Each key goes down and up as on the real keyboard.

## Security

- The apps use the TLS, the certificate test and the catchphrase of the core.
- The apps do not save passwords in this version.
- A link (`vnc:`, `rdp:` or `ica:`) connects only after the user permits it, because
  any web page can have a link.
- Questions from a server have the name of the computer in the title, because
  the server selects the text.
- Android does not copy the files of the app to a backup.
- The telephone reads its clipboard only when the user selects an action.

## Limits of this version

- Windows Remote Desktop uses the RDP client of the core (`rdp::NativeSession`).
  It gets the screen as bitmaps, thus it uses more data than newer clients.
- The apps do not connect with a code through a gateway.
- There is no chat, file transfer, printing, recording or single sign-on.
- The connection ends when the system stops the app in the background.
