# Building InputRedirectionClient-Android

[User guide](README.md) · [中文使用说明](README.zh_CN.md)

Engineering instructions for building and testing version **1.0.1**, application ID and namespace **`com.libnas.irca`**. For installation and everyday use, follow the user guide.

## Toolchain and verification

Open this directory in Android Studio. Command-line builds require JDK 21, Android SDK 36, NDK `27.0.12077973`, CMake `3.22.1`, and SDK platform tools. Configure `ANDROID_HOME` or a local, untracked `local.properties` with `sdk.dir`.

Host C++ tests require CppUTest headers and libraries, available as `libcpputest-dev` on Debian/Ubuntu or `cpputest` with Homebrew. System locations are searched by default; use `-PcpputestPrefix=/path/to/cpputest` for a separate installation prefix.

```bash
./gradlew :app:runCppUTest
./gradlew :app:testDebugUnitTest :app:lintDebug :app:assembleDebug
./gradlew :app:connectedDebugAndroidTest
```

The last command requires an Android 11+ emulator or device. Install and launch Debug with:

```bash
adb install -r app/build/outputs/apk/debug/InputRedirectionClient-Android-v1.0.1-debug.apk
adb shell am start -n com.libnas.irca/.MainActivity
```

Debug and Release use different signing certificates. Use separate test devices, or back up configuration and remove the other variant before switching.

Release enables R8, resource shrinking, native `-O3` and ThinLTO. Native regression tests run during Release assembly. Configure signing first, then build and test the optimized application:

```bash
./gradlew -PircaTestBuildType=release -PircaTestRunner=com.libnas.irca.ReleaseSmokeInstrumentation :app:assembleRelease :app:assembleReleaseAndroidTest :app:testReleaseUnitTest :app:lintRelease
adb install -r app/build/outputs/apk/release/InputRedirectionClient-Android-v1.0.1-release.apk
adb install -r app/build/outputs/apk/androidTest/release/app-release-androidTest.apk
adb shell am instrument -w com.libnas.irca.test/com.libnas.irca.ReleaseSmokeInstrumentation
```

APKs follow `InputRedirectionClient-Android-v1.0.1-{debug|release}[-ABI].apk`. Each variant produces a universal APK and `arm64-v8a`, `armeabi-v7a`, `x86`, and `x86_64` APKs. Install a matching ABI or the universal APK. Download published packages from [GitHub Releases](https://github.com/libnas/InputRedirectionClient-Android/releases).

For signed Release builds, create a private `keystore.properties` in the project root with these fields:

```properties
KEYSTORE_PATH=
KEYSTORE_STORE_PASSWORD=
KEYSTORE_KEY_ALIAS=
KEYSTORE_KEY_PASSWORD=
```

Fill in the values locally. Keep the key and configuration out of Git, back them up securely, and retain the same signing identity for future updates. Build outputs, caches, logs and release binaries are excluded from the source repository.

The bundled fallback font is licensed under the SIL Open Font License 1.1; its notice is packaged in `app/src/main/assets/licenses/OFL-NotoSansSC.txt`. Configuration schema 3 removes HOME mappings and migrates earlier button indices while preserving the remaining settings.

## Source layout

- `app/src/main/java/com/libnas/irca/`: Kotlin activity, Compose UI and application state.
- `app/src/main/cpp/`: native controller input, configuration and UDP transmission.
- `app/src/test/`: JVM unit tests.
- `app/src/androidTest/`: Android UI, JNI integration and optimized Release smoke tests.
- `app/src/main/cpp/tests/`: host native regression tests and Android/JNI mocks.

Generated files belong in ignored build directories. Do not commit APKs, caches, logs, signing keys or private configuration. Preserve [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md) when distributing the project.
