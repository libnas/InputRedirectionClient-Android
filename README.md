# InputRedirectionClient-Android

[简体中文](README.zh_CN.md)

Use a physical controller connected to your Android device to play on Nintendo 3DS over your local network.

**[Download v1.0.1](https://github.com/libnas/InputRedirectionClient-Android/releases/tag/v1.0.1)** · Android **11 or newer**

The app appears on your home screen as **3DS controller remapping**, or **3DS手柄映射** in Chinese. All Chinese locales use Simplified Chinese; other locales use English.

## What's new in v1.0.1

- Controller packets use only a verified local Wi-Fi, Ethernet or phone hotspot connection to the 3DS, with no mobile-data fallback. Sending stops if that connection is no longer available or cannot be verified.
- HOME mapping has been removed. Existing settings are migrated automatically; the remaining button mappings are preserved.
- Startup resources are included in the APK. The app prefers system fonts and uses a bundled open-source font when characters are missing. It does not automatically download an Emoji font.

## Requirements

- An Android device running Android 11 or newer.
- A Nintendo 3DS running Luma3DS 8.0 or newer with InputRedirection support.
- A physical controller connected to Android over Bluetooth or USB.
- Android and the 3DS connected to the same local network.

## Download and install

1. Open the [v1.0.1 release page](https://github.com/libnas/InputRedirectionClient-Android/releases/tag/v1.0.1).
2. Download a **Release APK** from the table below. If you are unsure about your device's architecture, choose the universal APK.
3. Open the downloaded APK on Android. If prompted, allow the browser or file manager to install apps, then complete installation.

| APK | Choose this for |
|---|---|
| [Universal — recommended](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release.apk) | Any supported device; no architecture selection needed |
| [arm64-v8a](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-arm64-v8a.apk) | 64-bit ARM devices |
| [armeabi-v7a](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-armeabi-v7a.apk) | 32-bit ARM devices |
| [x86_64](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-x86_64.apk) / [x86](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-x86.apk) | Devices or emulators using Intel-compatible architectures |

The Debug APK and symbols archive are for development. For everyday use, install a Release APK.

To update, install the new Release APK over the existing app signed by the same publisher. Your saved settings are retained.

## Usage

### Basic setup

1. Connect your controller to Android.
2. Connect Android and the 3DS to the same local network and subnet. You can also connect the 3DS directly to your Android device's Wi-Fi hotspot; mobile data alone cannot connect to the 3DS.
3. On the 3DS, open the Rosalina menu with **L + Select + D-Pad Down**.
4. Choose **Miscellaneous options... → Start InputRedirection**. Wait for **Starting InputRedirection... OK**, then press **B** to return. Note the 3DS IP address shown on the bottom screen.
5. Open the app's **3DS Status** page, enter that IPv4 address and tap **Save**.
6. Press buttons or move the sticks. Check the input monitor, then try controlling your 3DS.

Keep the app in the foreground. The screen stays on during use; locking the screen or switching away can interrupt controller input.

### 3DS Status

Save the 3DS IP address here. The **Input Monitor** shows the last button or axis event, held inputs, outgoing 3DS controls and both stick positions. Use it to check that Android is receiving your controller's input.

The monitor shows **local output**, not confirmation from the 3DS. The app uses UDP port **4950** with a **4 ms** send threshold; actual timing depends on the device and network.

### Key Mapping

Default controls:

| Controller input | 3DS control |
|---|---|
| A / B / X / Y | A / B / X / Y |
| L / R / ZL / ZR | L / R / ZL / ZR |
| Select / Start | SELECT / START |
| D-Pad | D-Pad |
| Left stick | Circle Pad |
| Right stick | C-Stick |

Use **Swap A / B** or **Swap X / Y** for a different button layout. Turning a swap off restores that pair's default mapping. These switches reflect the actual mappings, so editing either button can change the switch state.

To change a mapping, tap a 3DS button tile and select a controller input. You can also choose **Capture a controller button…** and press the physical button, or select **None** to leave the 3DS button unmapped. Review any conflict prompt before continuing. **Reset Default** restores the default button mappings.

### Stick Settings

- **Swap left / right sticks:** exchange which physical stick controls Circle Pad and C-Stick. The range percentages follow the physical sticks, and the labels show their current assignments.
- **Right-stick conversion:** choose normal C-Stick input, D-Pad, ABXY (**left Y · right A · up X · down B**), or Smash (**A + directional Circle Pad**).
- **Output options:** disable C-Stick output or reverse either stick's up/down direction. Conversion modes force C-Stick output off; normal C-Stick mode restores your manual setting.
- **Analog range:** adjust each output from **50.0% to 100.0%**, in **0.1%** steps. Changes apply immediately and are saved when you release the slider.

Use the appearance button at the top to choose light, dark or system appearance. The app remembers your choice.

## Q&A

**The input monitor does not respond.**

Check that Android has connected to the controller. Reconnect it over Bluetooth or USB, return to the app and try a button capture on the Key Mapping page.

**The monitor responds, but the 3DS does not.**

Confirm that InputRedirection started successfully, both devices are on the same network, and the saved IP matches the 3DS's current address. If using a guest network or hotspot, check that devices can communicate with each other. Local monitor activity alone does not prove that packets reached the 3DS.

**The 3DS reports “Starting InputRedirection... failed”.**

Check the 3DS Wi-Fi connection and try starting InputRedirection again.

**A/B or X/Y feels reversed.**

Use the swap switches, or assign the buttons individually on the Key Mapping page.

**The right stick no longer controls C-Stick.**

Choose normal **C-Stick** mode and check that **Disable C-Stick output** is off. D-Pad, ABXY and Smash conversion modes intentionally use different outputs.

**Can I lock the screen or use another app?**

Keep this app visible and the device unlocked so Android continues to deliver controller input.

## Credits and license

Based on [OrangeGLC/InputRedirectionClient-Android](https://github.com/OrangeGLC/InputRedirectionClient-Android). Thanks also to [InputRedirection](https://github.com/Stary2001/InputRedirection), [Luma3DS](https://github.com/LumaTeam/Luma3DS), [InputRedirectionClient-Qt](https://github.com/TuxSH/InputRedirectionClient-Qt), and [InputRedirectionClient-Raylib](https://github.com/StupidRepo/InputRedirectionClient-Raylib).

Distributed under the [MIT License](LICENSE); see [third-party notices](THIRD_PARTY_NOTICES.md). This independent application is not affiliated with Nintendo. Nintendo 3DS and other mentioned trademarks belong to their respective owners.

Developer documentation: [building, testing and signing](BUILDING.md).
