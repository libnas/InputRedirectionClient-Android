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

The interface prefers the device's Android system sans-serif and monospace families when they can display the current interface's required characters. The APK also contains an offline fallback font, **IRCA Fallback**, derived from [Noto Sans SC](https://github.com/google/fonts/tree/a85815a42757630ce188fdad368c2dfc444d4773/ofl/notosanssc). It is a packaged resource, not a downloadable font; using it never requires a font-provider service or runtime download. OEM-provided system fonts remain subject to their respective system licenses.

Original font notice:

```text
Copyright 2014-2021 Adobe (http://www.adobe.com/), with Reserved Font Name 'Source'
```

The original font and the modified subset are distributed under the **SIL Open Font License 1.1**, independently of this project's MIT license. The complete copyright notice and license are preserved in [app/src/main/assets/licenses/OFL-NotoSansSC.txt](app/src/main/assets/licenses/OFL-NotoSansSC.txt) and in the packaged TTF's copyright/license name records.

Modifications: the upstream variable TTF was subset to the application's current English and Simplified Chinese UI characters, printable ASCII, and hard-coded interface symbols; its weight axis was restricted to 400–800. The modified font's internal family and PostScript names were changed to **IRCA Fallback / IRCAFallback**. The derivative does not use the reserved primary font name. Android's 400, 500, 600, 700 and 800 family entries share the same local TTF resource.

Source revision: `a85815a42757630ce188fdad368c2dfc444d4773` in `google/fonts`, path `ofl/notosanssc/NotoSansSC[wght].ttf`. Upstream SHA256: `a3041811a78c361b1de50f953c805e0244951c21c5bd412f7232ef0d899af0da`.

## Build dependencies

Gradle resolves AndroidX/Jetpack, Material Components, GameActivity, Kotlin and kotlinx.coroutines under their respective upstream licenses. Their terms are not replaced by this project's MIT license. License references include [AndroidX](https://github.com/androidx/androidx/blob/androidx-main/LICENSE.txt), [Material Components](https://github.com/material-components/material-components-android/blob/master/LICENSE), [GameActivity](https://android.googlesource.com/platform/frameworks/opt/gamesdk/+/refs/heads/main/LICENSE), [Kotlin](https://github.com/JetBrains/kotlin/blob/master/license/LICENSE.txt), and [kotlinx.coroutines](https://github.com/Kotlin/kotlinx.coroutines/blob/master/LICENSE.txt).

Test dependencies, including JUnit, AndroidX Test and CppUTest, are used for verification and retain their own licenses. Dependency versions are declared in `gradle/libs.versions.toml` and `app/build.gradle`.

## Trademarks

Nintendo 3DS and other mentioned trademarks belong to their respective owners. This independent application is not affiliated with, endorsed by, or sponsored by Nintendo. Trademark names identify compatibility.
