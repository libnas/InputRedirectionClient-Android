# Third-party notices

## Project attribution

This project is based on [OrangeGLC/InputRedirectionClient-Android](https://github.com/OrangeGLC/InputRedirectionClient-Android). Its original copyright notice and MIT terms are preserved in [LICENSE](LICENSE). Renaming the application does not remove that attribution.

The replacement launcher icon is original vector artwork distributed under the project's MIT license. It contains no Nintendo logo or copied console artwork.

## cJSON

The vendored JSON parser is included in `app/src/main/cpp/cJSON.c` and `cJSON.h`. Both files retain their original notice. [Upstream license](https://github.com/DaveGamble/cJSON/blob/master/LICENSE):

```text
Copyright (c) 2009-2017 Dave Gamble and cJSON contributors

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
  THE SOFTWARE.
```

## Fonts

The interface requests Android's system sans-serif and monospace families, including system fallback for Chinese text. No font binaries are bundled with this project.

[Noto Sans CJK](https://github.com/notofonts/noto-cjk) is an open-source Chinese-capable font family distributed under the [SIL Open Font License 1.1](https://github.com/notofonts/noto-cjk/blob/main/Sans/LICENSE), which permits commercial use subject to its terms. The font selected by a particular Android device depends on its system configuration; this project does not assign a specific license to every OEM's system fonts.

## Build dependencies

Gradle resolves AndroidX/Jetpack, Material Components, GameActivity, Kotlin and kotlinx.coroutines under their respective upstream licenses. Their terms are not replaced by this project's MIT license. License references include [AndroidX](https://github.com/androidx/androidx/blob/androidx-main/LICENSE.txt), [Material Components](https://github.com/material-components/material-components-android/blob/master/LICENSE), [GameActivity](https://android.googlesource.com/platform/frameworks/opt/gamesdk/+/refs/heads/main/LICENSE), [Kotlin](https://github.com/JetBrains/kotlin/blob/master/license/LICENSE.txt), and [kotlinx.coroutines](https://github.com/Kotlin/kotlinx.coroutines/blob/master/LICENSE.txt).

Test dependencies, including JUnit, AndroidX Test and CppUTest, are used for verification and retain their own licenses. Dependency versions are declared in `gradle/libs.versions.toml` and `app/build.gradle`.

## Trademarks

Nintendo 3DS and other mentioned trademarks belong to their respective owners. This independent application is not affiliated with, endorsed by, or sponsored by Nintendo. Trademark names identify compatibility.
