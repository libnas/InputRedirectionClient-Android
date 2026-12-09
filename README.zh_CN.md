# InputRedirectionClient-Android

[English](README.md)

将实体手柄连接到 Android，通过局域网无线操控 Nintendo 3DS。

**[下载 v1.0.1](https://github.com/libnas/InputRedirectionClient-Android/releases/tag/v1.0.1)** · 需要 Android **11 或更新版本**

中文系统的桌面名称为 **3DS手柄映射**，其他语言显示 **3DS controller remapping**。所有中文区域统一使用简体中文，其他区域使用英文。

## v1.0.1 更新

- 手柄数据只通过已确认的本地 Wi-Fi、以太网或手机热点连接发往 3DS，不会回退到移动数据；连接失效或无法确认时停止发送。
- 移除 HOME 键映射。已有设置会自动迁移，其余按键映射予以保留。
- 启动所需资源随 APK 打包。优先使用系统字体，缺字时使用内置开源字体，不会自动下载 Emoji 字体。

## 运行要求

- Android 11 或更新版本的 Android 设备。
- 安装 Luma3DS 8.0 或更新版本、支持 InputRedirection 的 Nintendo 3DS。
- 通过蓝牙或 USB 连接 Android 的实体手柄。
- Android 与 3DS 处于同一局域网。

## 下载与安装

1. 打开 [v1.0.1 发布页](https://github.com/libnas/InputRedirectionClient-Android/releases/tag/v1.0.1)。
2. 在下表中选择 **Release APK**。不清楚设备架构时，直接下载通用包。
3. 在 Android 上打开下载的 APK；如系统提示，允许当前浏览器或文件管理器安装应用，再完成安装。

| 安装包 | 适用设备 |
|---|---|
| [通用包，推荐](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release.apk) | 所有受支持设备，无需判断架构 |
| [arm64-v8a](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-arm64-v8a.apk) | 64 位 ARM 设备 |
| [armeabi-v7a](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-armeabi-v7a.apk) | 32 位 ARM 设备 |
| [x86_64](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-x86_64.apk) / [x86](https://github.com/libnas/InputRedirectionClient-Android/releases/download/v1.0.1/InputRedirectionClient-Android-v1.0.1-release-x86.apk) | 使用 Intel 兼容架构的设备或模拟器 |

Debug APK 和符号压缩包用于开发调试，日常使用请选择 Release APK。

更新时，直接安装与现有应用签名一致的新版 Release APK，即可保留已保存的设置。

## 使用方法

### 基础设置

1. 将手柄连接到 Android。
2. 让 Android 与 3DS 连接同一局域网、处于同一子网，也可以让 3DS 直接连接 Android 的 Wi-Fi 热点；仅开启移动数据无法连接 3DS。
3. 在 3DS 上按 **L + Select + 十字键下**，打开 Rosalina 菜单。
4. 选择 **Miscellaneous options... → Start InputRedirection**。出现 **Starting InputRedirection... OK** 后按 **B** 返回，记下下屏显示的 3DS IP 地址。
5. 打开应用的**状态**页，填写该 IPv4 地址并点击**保存**。
6. 按下手柄按键或移动摇杆，观察输入监视器，再尝试操控 3DS。

使用时保持应用在前台。应用会保持屏幕常亮；锁屏或切换到其他应用可能中断手柄输入。

### 状态

在此填写并保存 3DS IP 地址。**输入监视器**显示最近按键、最近轴事件、当前按住的输入、发往 3DS 的控制状态和两根摇杆的位置，可用于检查 Android 是否收到了手柄输入。

监视器显示的是**本机输出**，没有 3DS 接收回执。应用使用 **UDP 4950** 端口和 **4ms** 发送阈值，实际间隔由设备与网络状况决定。

### 按键映射

默认对应关系：

| 手柄输入 | 3DS 控制 |
|---|---|
| A / B / X / Y | A / B / X / Y |
| L / R / ZL / ZR | L / R / ZL / ZR |
| Select / Start | SELECT / START |
| 十字键 | 十字键 |
| 左摇杆 | 圆形滑垫（Circle Pad） |
| 右摇杆 | C 摇杆（C-Stick） |

按键布局不合适时，可使用**交换 A / B**或**交换 X / Y**；关闭后恢复该组按键的默认映射。开关状态来自实际映射，手动修改其中一个按键也会更新开关。

点击一个 3DS 按键卡片，即可选择对应的手柄输入。也可以选择**按手柄按键捕获…**，再按下实体按键；选择**无映射**可让该 3DS 按键不绑定输入。出现冲突提示时，确认后再继续。点击**恢复默认**可重置全部按键映射。

### 摇杆设置

- **交换左右摇杆：**交换实体摇杆与圆形滑垫、C 摇杆的对应关系；幅度百分比跟随实体摇杆，标签同步显示当前对应关系。
- **右摇杆转换：**可选择普通 C 摇杆、十字键、ABXY（**左 Y、右 A、上 X、下 B**）或猛击（**A 加对应方向的圆形滑垫输入**）。
- **输出选项：**可禁用 C 摇杆输出，或反转任意摇杆的上下方向。开启转换时强制禁用 C 摇杆输出；返回普通 C 摇杆模式后恢复手动设置。
- **摇杆幅度：**分别调整两路输出的幅度，范围 **50.0%～100.0%**、步进 **0.1%**。拖动即时生效，松手后保存。

顶部的外观按钮可切换浅色、深色或跟随系统，应用会记住选择。

## 常见问题

**输入监视器没有反应。**

确认 Android 已连接手柄，尝试重新配对蓝牙或重新插入 USB，然后返回应用，在按键映射页尝试实体按键捕获。

**监视器有反应，但 3DS 无法控制。**

确认 InputRedirection 已成功启动、两台设备处于同一网络，且保存的 IP 与 3DS 当前地址一致。如果使用访客网络或热点，请检查设备之间是否允许互相通信。仅看到本机监视器变化，不能证明 3DS 已收到数据。

**3DS 提示“Starting InputRedirection... failed”。**

检查 3DS 的 Wi-Fi 连接，再尝试启动 InputRedirection。

**A/B 或 X/Y 的位置不符合习惯。**

使用对应的交换开关，或在按键映射页逐个指定输入。

**右摇杆不再控制 C 摇杆。**

将右摇杆转换改为普通 **C 摇杆**，并检查**禁用 C 摇杆输出**是否关闭；十字键、ABXY 和猛击模式使用的是其他输出。

**能否锁屏或切换到其他应用？**

请保持本应用可见且设备未锁屏，让 Android 持续向应用发送手柄输入。

## 致谢与许可证

基于 [OrangeGLC/InputRedirectionClient-Android](https://github.com/OrangeGLC/InputRedirectionClient-Android)。同时致谢 [InputRedirection](https://github.com/Stary2001/InputRedirection)、[Luma3DS](https://github.com/LumaTeam/Luma3DS)、[InputRedirectionClient-Qt](https://github.com/TuxSH/InputRedirectionClient-Qt) 和 [InputRedirectionClient-Raylib](https://github.com/StupidRepo/InputRedirectionClient-Raylib)。

项目采用 [MIT 许可证](LICENSE)，另见[第三方声明](THIRD_PARTY_NOTICES.md)。本应用为独立第三方软件，与 Nintendo 无关联；Nintendo 3DS 等商标归各自权利人所有。

开发者文档：[构建、测试与签名](BUILDING.md)。
