# VitaLink v0.9.3 · 摇杆回读与直写 / Analog diagnostics and direct input

满推正方向时过滤轻微偏轴。新版输入插件支持查看掌机系统摇杆采样，并可在「控制」开启实验性「摇杆直写」。先备份旧插件，替换同名文件后完全重启。保留原配置。电脑端自检与模拟采样测试通过。用户反馈本版摇杆测试无误，未记录具体游戏或直写开关状态。

Full cardinal pushes filter slight cross-axis drift. The new plugin adds system stick readback and optional direct input for application reads. Back up the old plugin, replace it in place and reboot. Keep your configuration. Host tests passed. The user reported that the v0.9.3 stick test passed; the game and direct-input setting were not recorded.

# VitaLink v0.9.2 · 斜向奔跑与自定义快捷键 / Stick diagonals and custom shortcuts

「摇杆斜向满幅」扩大外圈容差，修正旧版右下满推输出 255,224 的情况。齿轮 → 快捷键支持 24 项操作、组合键、冲突检查、清空及自动保存。悬停按钮查看当前绑定。仅替换 VitaLink.exe，保留掌机插件。已验证模拟输入和界面，实机奔跑效果待确认。

Full-range mode now handles off-angle pushes near the outer rim. Customize 24 shortcuts under 设置 → 快捷键. Hover over controls to check bindings. Changes persist automatically. Replace only VitaLink.exe. Simulated inputs and UI tests passed. In-game sprinting still needs hardware verification.

# VitaLink v0.9.1 · 输入与连接 / Input and connection

- 左右摇杆默认开启斜向满幅，保留中心死区。「控制」面板显示换算后的两组轴值，可切回圆形输出。
- 扩展 GAL 改键范围，已绑定单键优先。Esc 只返回或退出全屏，顶栏可直接断开连接或取消重连。
- 仅更新 VitaLink.exe。已通过本地模拟输入及界面自检，PSV 与 Xbox 实机仍待验证。

Both sticks now reach full diagonal range by default. The control panel displays mapped axes and offers the previous circular range. More keys can be bound. Esc backs out without disconnecting. Use the top bar to disconnect or cancel reconnection. Replace only VitaLink.exe. Local simulated input and UI tests passed. Physical controller and Vita verification is pending.

# VitaLink v0.9.0 · 更新记录 / Release notes

- 全部侧栏采用黑白界面。控制面板提供手柄按键预览、GAL 键盘改键、触屏开关。掌机面板集中管理 PS 键、亮屏、熄屏和防休眠。
- 设置中心提供快捷键、诊断、录制指示和动画控制。记录手动选择的音视频设备与采集规格。
- 全屏移到下边缘呼出控制栏，关闭侧栏并移开光标约 2.5 秒后隐藏。保留原 v0.5.0 掌机插件，仅替换 Windows 客户端。

The monochrome side panels now cover Xbox input feedback, GAL key bindings, touch, display power and audio timing. The settings panel includes shortcuts, diagnostics, recording status and transition options. Capture format and explicit input selections persist. Move to the bottom edge in fullscreen to reveal controls. Keep the v0.5.0 Vita plugin and replace the Windows client.

基于 [VitaStream](https://github.com/devnoname120/vitastream) 开发，感谢 devnoname120 和所有贡献者。 / Built on VitaStream with thanks to devnoname120 and all contributors.

# VitaLink v0.9.0-alpha.1 · 本地测试版 / Local test build

采用 Vita Screen 单色标志和 Direct2D / DirectWrite 界面，新增设备与画质侧栏、底部快捷操作。保存六档采集规格。控制、掌机与延迟设置仍使用系统菜单。保留原插件，替换 VitaLink.exe。

New Vita Screen icon, monochrome interface, collapsible device and quality panels, and a playback toolbar. Capture format persists. Controls, console management and latency options still use system menus. Replace VitaLink.exe and keep your plugins.

基于 [VitaStream](https://github.com/devnoname120/vitastream) 开发，感谢 devnoname120 和所有贡献者。 / Built on VitaStream with thanks to devnoname120 and all contributors.

# VitaLink v0.8.1 · 本地测试版 / Local test build

采集规格在选择时自动保存，下次启动恢复。沿用原有界面与插件。The selected capture resolution and frame rate now persist across launches. The UI and Vita plugin are unchanged.

# VitaLink v0.8.0 · 本地测试版 / Local test build

新增清晰缩放、四档强度及 C 键左右对比。减少 Anime4K 静帧重复计算和连续视频缓冲区复制开销。只需替换 VitaLink.exe，保留掌机插件。

Clarity scaling adds four strengths and split comparison with C. Identical Anime4K frames reuse the previous result. Contiguous video buffers use a single copy. Replace VitaLink.exe and keep the Vita plugins.

基于 [VitaStream](https://github.com/devnoname120/vitastream) 开发，感谢 devnoname120 和所有贡献者。 / Built on VitaStream with thanks to devnoname120 and all contributors.

# VitaLink v0.7.0 · 本地测试版 / Local test build

新增 PNG 截图和 MP4 游戏录制。Ctrl+S 截图，Ctrl+R 开始或结束录像。沿用 v0.5.0 插件，只需替换 VitaLink.exe。首次使用请阅读 README。

Press Ctrl+S for a PNG or Ctrl+R to start or stop H.264 recording with stereo AAC from the selected audio input. Keep the v0.5.0 plugin and replace VitaLink.exe. See README for first-time setup.

基于 [VitaStream](https://github.com/devnoname120/vitastream) 开发，感谢 devnoname120 和所有贡献者。 / Built on VitaStream with thanks to devnoname120 and all contributors.

## 从 v0.5.0 到 v0.9.0 / Changes since v0.5.0

- **v0.7.0** — PNG 原始帧截图、H.264 MP4 游戏录制和 48 kHz 双声道 AAC。独立于播放音量与画质，支持仅画面录制、断流保存及保存目录入口。
- **v0.8.0** — 清晰缩放、四档强度和左右对比。Anime4K 复用完全相同的帧，优化 NV12 连续缓冲区复制。
- **v0.8.1** — 自动保存六档采集规格，重启恢复分辨率与帧率。
- **v0.9.0-alpha.1** — Vita Screen 标志与黑白界面、可折叠设备和画质面板、底部快捷操作。
- **v0.9.0** — 完整控制、掌机、音频、设置、诊断及快捷键面板，Xbox 实时示意、GAL 改键、触屏、全屏自动隐藏控制栏、自选音视频输入及仅画面偏好持久化。

### English

- **v0.7.0** — Original-frame PNG screenshots and H.264 MP4 recording with 48 kHz stereo AAC, independent of playback volume and display enhancement. Video-only recording, finalization on disconnect, and an output-folder shortcut.
- **v0.8.0** — Clarity scaling, four strength levels and split comparison. Reuse identical Anime4K frames and optimize contiguous NV12 buffer copies.
- **v0.8.1** — Persist all six capture formats, including resolution and frame rate.
- **v0.9.0-alpha.1** — Vita Screen icon, monochrome UI, collapsible device and quality panels and a playback toolbar.
- **v0.9.0** — Complete control, Vita, audio, settings, diagnostics and shortcut panels. Live Xbox input diagram, GAL keyboard bindings, touch controls, auto-hiding fullscreen toolbar, and persistent manual video/audio and video-only preferences.

**升级 / Upgrade** — v0.5.0 用户只需替换 Windows 客户端。原 VitaLinkInput.skprx 与 VitaStream 配置继续使用。Users on v0.5.0 only need to replace the Windows client. See [README](README.md) and [中文指南](GUIDE.zh-CN.md) for installation.

**验证 / Verification** — 本地自检覆盖六档采集规格、12 种面板状态 × 3 种窗口 × 5 档 DPI、录像、输入模拟、重连和 VSR。v0.9.0 尚无 PSV 或 Xbox 真机测试记录。Local self-tests cover all six capture formats, layout across 12 panel states × 3 window sizes × 5 DPI scales, recording, simulated inputs, reconnection and VSR. Physical Vita and Xbox testing of v0.9.0 remains pending.

## v0.5.0 中文

**VitaLink v0.5.0 正式版**让你用一根 USB 数据线把 PS Vita 的画面和立体声传到 Windows 电脑，并用手柄、键盘或鼠标操作掌机。游戏仍在 PS Vita 上运行。

**下载**下方的 `VitaLink-v0.5.0-win-x64-PSV.zip`，解压后运行 `VitaLink.exe`。GitHub 的 Source code 压缩包用于自行编译。

- **画面和声音**　全屏、独立音量、音画同步、断线重连，以及可选的 Anime4K、整数缩放和 NVIDIA RTX 视频超分辨率。
- **操作**　Ctrl+G 开关 Xbox 360 / One 手柄，F8 开关键盘，F9 改键，Ctrl+T 开关鼠标前屏单点触控。Home 或同时按下双摇杆模拟 PS 键。
- **底座模式**　Ctrl+D 切换掌机屏幕，Ctrl+P 切换防休眠。默认在远程控制时熄屏，停止投屏后尝试恢复原亮度。

**首次安装**需要支持 taiHEN 的 PS Vita 和 [VitaStream v2.5 标准 Webcam 版](https://github.com/devnoname120/vitastream/releases/tag/v2.5)。请先备份配置，再按[安装指南](https://github.com/LittlePeachCN/VitaLink/tree/v0.5.0#installation)操作。VitaStream 需单独下载。已使用 beta.2 的用户可以保留原输入插件，只更新电脑客户端。

**致谢**　VitaLink 基于 [VitaStream](https://github.com/devnoname120/vitastream) 开发。感谢 **devnoname120 和所有 VitaStream 贡献者**提供 USB 音视频串流和串口支持。也感谢 xerpi 的 vita-udcd-uvc 和 bloc97 的 Anime4K。

---

## English

**VitaLink v0.5.0** streams video and stereo audio from your PS Vita to a Windows x64 PC over one USB cable. Games run on the Vita. The desktop interface is in Simplified Chinese.

**Download** `VitaLink-v0.5.0-win-x64-PSV.zip` under Assets, extract it and run `VitaLink.exe`. The Source code archives are for building from source.

- **Video and audio** — Fullscreen, independent volume, A/V sync, automatic reconnection, Anime4K, integer scaling and optional NVIDIA RTX Video Super Resolution.
- **Controls** — Ctrl+G toggles Xbox 360 / One input. F8 toggles the keyboard, F9 edits bindings and Ctrl+T enables single-point front touch. Press Home or click both sticks together for the PS button.
- **Dock mode** — Ctrl+D toggles the Vita display and Ctrl+P toggles keep-awake. By default, the panel turns off during remote control. VitaLink attempts to restore the previous brightness when streaming ends.

**First install** requires a taiHEN-enabled Vita and the [standard VitaStream v2.5 Webcam plugin](https://github.com/devnoname120/vitastream/releases/tag/v2.5), distributed separately. Back up your configuration and follow the [installation guide](https://github.com/LittlePeachCN/VitaLink/tree/v0.5.0#installation). Users upgrading from beta.2 can keep their existing input plugin.

**Acknowledgements** — VitaLink is built on [VitaStream](https://github.com/devnoname120/vitastream). Thank you to **devnoname120 and all VitaStream contributors** for the USB audio, video and serial interfaces that make this project possible. Thanks also to xerpi for vita-udcd-uvc and bloc97 for Anime4K.

[GPL-3.0](https://github.com/LittlePeachCN/VitaLink/blob/v0.5.0/LICENSE) · [Third-party notices](https://github.com/LittlePeachCN/VitaLink/blob/v0.5.0/NOTICE.md)
