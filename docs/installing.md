# Install the latest build

The app stores do not have SolidVNC yet. CI makes the
[latest build](https://github.com/SolidVNC/app/releases/tag/latest) after each
change. These links always get the newest files:

| System | File |
| --- | --- |
| Android 8 and later | [SolidVNC-Android.apk](https://github.com/SolidVNC/app/releases/download/latest/SolidVNC-Android.apk) |
| iPhone and iPad | [SolidVNC-iOS-unsigned.ipa](https://github.com/SolidVNC/app/releases/download/latest/SolidVNC-iOS-unsigned.ipa) |

## Android

1. Open the link on the telephone, and then open the file.
2. If Android asks, permit the browser to install apps.

If Android refuses a newer build because of a conflict, the two builds have
different keys. Remove the old app first. This also removes its saved
computers.

## iPhone and iPad

The file has no signature, and iOS refuses such an app. Use it only if you can
sign it with your own Apple account. You can also
[build the app](building.md) with Xcode.

## The key for Android

CI signs the app with the key in the secrets of this repository:

| Secret | Value |
| --- | --- |
| `ANDROID_KEYSTORE` | A PKCS #12 file as base64, with one key |
| `ANDROID_KEY_PASSWORD` | The password of that file |

Without them, each build gets a new key, and cannot update an installed app.
