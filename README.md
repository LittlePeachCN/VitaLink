# VitaLink

**PS Vita USB 投屏与控制客户端 · USB streaming and remote control for PS Vita on Windows x64**

[下载最新版本 / Download v0.9.3](https://github.com/LittlePeachCN/VitaLink/releases/download/v0.9.3/VitaLink-v0.9.3-win-x64-PSV.zip) · [中文使用指南](GUIDE.zh-CN.md) · [Release notes](RELEASE.md) · [GPL-3.0](LICENSE)

VitaLink 基于 [VitaStream](https://github.com/devnoname120/vitastream) 开发。游戏在掌机上运行，一根 USB 数据线将画面与立体声传至电脑。可用 Xbox 手柄、键盘或鼠标操作掌机，串流期间可以关闭本机屏幕并防止自动休眠。

VitaLink is built on [VitaStream](https://github.com/devnoname120/vitastream). Play games running on your Vita through your PC monitor and speakers. Use an Xbox controller, keyboard or mouse, and switch the Vita display off during play. The Windows interface is in Simplified Chinese.

## v0.9.3 · 摇杆兼容性 / Analog stick compatibility

使用本版 VitaLinkInput.skprx 可在「控制」查看 PSV 采样并手动开启实验性「摇杆直写」。备份旧插件，原路径替换并重启掌机。旧插件仍支持原有功能。详见中文使用指南。

Back up and replace VitaLinkInput.skprx and reboot the Vita for system axis readback and optional direct stick input. Direct input is experimental and off by default. The old plugin retains the original controls.

顶部控制与掌机面板提供手柄状态、键盘改键、触屏和屏幕管理。齿轮内可调界面、自定义快捷键及查看诊断。全屏时移动鼠标至底边即可呼出控制栏。

Use 控制 for the live Xbox diagram, keyboard bindings and touch input. 掌机 handles the Vita display and PS key. The gear opens preferences, diagnostics and shortcuts. Move the pointer to the bottom edge in fullscreen to show the controls.

使用首页「采集规格」或「设备」设置分辨率和帧率。点「画质」调节增强效果。Esc 收起侧栏或退出全屏，顶栏可直接断开连接。「控制」可切换摇杆斜向满幅，开启键盘控制时自定义单键优先。升级时保留原有掌机配置，使用回读及直写需升级输入插件。

Choose the capture format under 设备 and scaling options under 画质. Esc closes panels or exits fullscreen. Disconnect from the top bar. Under 控制, toggle full-range diagonals and edit key bindings. Mapped keys take priority while keyboard control is enabled. Existing preferences are retained. Update the input plugin for readback and direct stick input.

## v0.8.1 · 采集规格 / Capture format

连接前选择采集规格，客户端会记住分辨率和帧率。Select the capture format before connecting. VitaLink saves both resolution and frame rate for the next launch.

## v0.8.0 · 清晰缩放 / Clarity

在画质菜单选「清晰缩放 · 文字与线稿」，按 C 对比标准画面，强度可选 25% 到 100%。Anime4K 会复用完全相同的连续帧。兼容 v0.5.0 掌机插件。

Select **清晰缩放** for contrast-limited Catmull-Rom luma scaling. Press C to compare with the standard view. Strength ranges from 25% to 100%. Anime4K now reuses its output for identical consecutive frames. These features also work with the v0.5.0 plugin.

## v0.7.0 · 截图与录像 / Capture

在「设置 → 快捷键」点击改绑，按 Del 清空，悬停按钮查看实际绑定。默认使用 Ctrl+S 截图，Ctrl+R 开始或停止录像。文件保存在系统「视频」下的 VitaLink 文件夹。兼容 v0.5.0 插件。

Edit shortcuts under 设置 → 快捷键. Hover over controls to see their current bindings. By default, press Ctrl+S for a PNG or Ctrl+R to start or stop MP4 recording. Use the folder button to browse the VitaLink folder in Windows Videos. Files use the original resolution without UI or upscaling. Select VitaStream audio before recording. Playback mute and volume do not affect recordings. Demo and video-only modes omit audio. These features also work with the v0.5.0 plugin.

## Installation

**准备 / Requirements** — Windows x64 with Direct3D 11, a USB data cable, a taiHEN-enabled PS Vita and [VitaStream v2.5 Webcam](https://github.com/devnoname120/vitastream/releases/tag/v2.5). Use the standard Webcam build. The OBS-specific build is incompatible. VitaStream is distributed separately.

1. 下载并解压客户端 ZIP，另行下载标准版 `vitastream.skprx`。先备份生效中的 taiHEN 配置文件。<br>
   Extract the release ZIP and download the standard VitaStream plugin separately. Back up the active taiHEN configuration before editing.
2. 用 VitaShell 将两个插件复制到 `ur0:tai/`。在生效的 `config.txt` 中找到已有的 `*KERNEL`，按下方顺序放置两行。不要重复添加，不要覆盖其他配置。<br>
   Copy both plugins to `ur0:tai/` using VitaShell. Under the existing `*KERNEL` section, add the following entries once, in this order. Keep all unrelated entries. Input and dock mode require VitaLinkInput.

```text
ur0:tai/vitastream.skprx
ur0:tai/VitaLinkInput.skprx
```

3. 保持 `ur0:tai/vitastream.cfg` 中 `serial=on`、`screen=on`、`nosleep=on`。完全重启掌机，等待约 30 秒，退出 USB 存储模式。<br>
   Keep these three settings enabled. Reboot the Vita, wait about 30 seconds and leave USB storage mode. Do not run another plugin on the same serial port. Connect only to trusted computers.
4. 运行 `VitaLink.exe`，按 F5，选中 VitaStream 视频和音频设备，再点「连接设备」。<br>
   Launch the client, press F5, select the VitaStream video and audio inputs and click **连接设备**. Try 960×544 at 30 FPS first, then 896×504 at 60 FPS if available.

**升级 / Upgrade** — 推荐替换 VitaLink.exe 并备份、替换 VitaLinkInput.skprx 后完全重启，以使用本版全部功能。保留原 VitaStream 插件和配置。旧版输入插件仍可使用原有控制功能。Update VitaLink.exe and back up, replace and reboot with VitaLinkInput.skprx for all v0.9.3 features. Keep VitaStream and the existing configuration. The previous input plugin supports legacy controls. To roll back, restore the previous plugin and configuration and reboot.

## Controls

| 操作 / Action | 默认快捷键 / Default shortcut |
| --- | --- |
| Xbox 360 / Xbox One (XInput) | Ctrl+G |
| 键盘开关 / Keyboard on or off | F8 |
| 改键 / Keyboard bindings | F9 |
| 键盘交换 ○ 与 × / Swap keyboard confirm and cancel | F3 |
| 单点前触屏 / Single-point front touch (experimental) | Ctrl+T, left click or drag |
| PS 键 / PS button | Home, or click both sticks together |
| 熄屏与亮屏 / Toggle Vita display | Ctrl+D |
| 防休眠 / Keep awake | Ctrl+P |
| 全屏 / Fullscreen | F11 |
| 静音 / Mute | M |
| 切换画质 / Cycle filters | Q |

键盘模式下，方向键控制十字键，Enter、空格或 Z 为 ○，退格或 X 为 ×，A/S 为 □/△，Page Up/Down 为 L/R，Tab/F1 为 SELECT/START。<br>
In keyboard mode, arrows control the D-pad. Enter, Space or Z sends ○, Backspace or X sends ×, A/S sends □/△, Page Up/Down sends L/R, and Tab/F1 sends SELECT/START. Use Ctrl+Up/Down for volume and Ctrl+Left/Right for A/V offset while keyboard control is on.

默认在远程控制时熄屏，可在「掌机」修改。视频中断后会尝试自动重连，恢复后请手动重新开启控制。<br>
By default, the panel turns off during remote control. Change this under **掌机**. After a video disconnect, the client attempts to reconnect. Re-enable controls manually once video resumes. Touch support varies by game. RTX Video Super Resolution requires compatible NVIDIA hardware, drivers and an enabled RTX video setting. Anime4K and integer scaling are also available.

## Build and test

- Windows client — Visual Studio 2022 Desktop development with C++ and Windows SDK. Run `build.cmd` from the repository root. The HLSL conversion output is checked in. To regenerate it, run `node tools/convert.cjs`.
- Vita plugin — set `VITASDK` to a Windows VitaSDK root with taiHEN headers and stub libraries. Run `plugin\build.cmd` from the root.
- Output — `build\v0.9.3\`. Run `VitaLink.exe --self-test` in an empty writable directory to generate logs, PNGs and MP4 test clips. Simulated USB tests do not replace console testing.

## 致谢 / Acknowledgements

特别感谢 **devnoname120 和所有 [VitaStream](https://github.com/devnoname120/vitastream) 贡献者**提供 USB 音视频串流和串口支持。感谢 xerpi 的 vita-udcd-uvc、bloc97 的 Anime4K，以及 VitaSDK 和 taiHEN 社区。

Thank you to **devnoname120 and all VitaStream contributors** for the USB streaming and serial support that makes VitaLink possible. Thanks also to xerpi, bloc97 and the VitaSDK and taiHEN communities.

VitaLink is an independent community project released under [GPL-3.0-only](LICENSE). See [third-party notices](NOTICE.md).
