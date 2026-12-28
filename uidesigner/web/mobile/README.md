# {{APP_NAME}}: Android and iOS app

Made with the VSCP Works UI designer on {{DATE}}.

The interface, in the `www` folder, is the same web site the designer exports. Each app shows it full screen in the phone's own web view. The site's files are in the app, so it starts without a web server, and the app connects straight to your VSCP server.

| | |
|---|---|
| App name | {{APP_NAME}} |
| App id | `{{APP_ID}}` |
| Version | {{VERSION_NAME}} (build {{VERSION_CODE}}) |

```
www/        the interface: index.html, app.js (your project) and the runtime
android/    an Android Studio project (Kotlin)
ios/        an Xcode project (Swift)
.github/    a GitHub Actions workflow that builds both
```

## The VSCP server

{{SERVER_TEXT}}

Change the server in the app:

* Open **Settings** at the end of the page menu, or tap the connection dot in the top bar.
* On Android you can also press and hold the app icon and choose **Settings**.
* On iOS the server is also in the iOS **Settings** app, under the app's name.

Give a name or an address, such as `192.168.1.10` or `vscp.local`, without `ws://` and without a port. Connections that name a server of their own other than `localhost` keep it. The app reloads the interface when the server changes.

On a local network, `ws://` (without TLS) is allowed in both apps. `wss://` needs a certificate the phone trusts.

## Android

You need Android Studio, or a JDK (17 or later) and the Android SDK.

**In Android Studio:** open the `android` folder (File, Open). Then Run puts the app on a connected phone or an emulator, and Build, Build App Bundle(s) / APK(s) makes an APK.

**On the command line**, with Gradle 8.11 or later installed:

```
cd android
gradle wrapper          # once: makes ./gradlew
./gradlew assembleDebug
```

The APK is `android/app/build/outputs/apk/debug/app-debug.apk`. Install it with `adb install -r app/build/outputs/apk/debug/app-debug.apk`, or copy it to the phone and open it there (allow installs from that app when Android asks).

Gradle finds the Android SDK from `ANDROID_HOME`, or from `sdk.dir` in `android/local.properties`.

### A signed release

A debug APK is fine for your own phones. For a release build (`./gradlew assembleRelease`, or `bundleRelease` for Google Play), make a key once and keep it safe: updates of the app must be signed with the same key.

```
keytool -genkeypair -v -keystore release.jks -alias vscp -keyalg RSA -keysize 2048 -validity 10000
```

Then put `android/keystore.properties` next to `settings.gradle.kts` (it is left out of git):

```
storeFile=../release.jks
storePassword=...
keyAlias=vscp
keyPassword=...
```

## iOS

You need a Mac with Xcode 15 or later.

1. Open `ios/VscpApp.xcodeproj`.
2. Select the VscpApp target, Signing & Capabilities, and choose your team. A free Apple account works for your own devices; the app then runs for 7 days at a time.
3. Connect the iPhone or iPad, choose it at the top of the window, and press Run.

The first time, iOS asks to allow the app on the local network: allow it, or the app cannot reach the VSCP server. On the device you may also need to trust the developer under Settings, General, VPN & Device Management.

For TestFlight or the App Store: Product, Archive, then Distribute App (needs a paid Apple developer account).

To build on the command line:

```
xcodebuild -project ios/VscpApp.xcodeproj -scheme VscpApp -configuration Release -destination "generic/platform=iOS" build
```

## GitHub Actions

Put this folder in a GitHub repository and the workflow in `.github/workflows/build.yml` builds both apps on every push:

* the Android APK, under the run's artifacts;
* the iOS app, not signed, to check that it builds, and a build for the iOS simulator.

## Changing the interface

Change the project in the VSCP Works UI designer and make the app again into this folder. The files the designer makes are replaced, so keep your own changes to the Android or iOS project somewhere else, or in git. Raise the build number each time you give a new version to others: Android and iOS only install a higher one over an older one.

## Your own code

What the interface can ask the app, in a script of the project:

| | |
|---|---|
| `VscpUI.inApp()` | true in the Android or iOS app |
| `VscpUI.appHost()` | the server set in the app |
| `VscpUI.appSettings()` | opens the app's settings |

A button can also open the settings: set its On click to "open the app settings".
