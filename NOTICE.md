# Third-party notices · 第三方声明

VitaLink v0.5.0 © 2026 LittlePeachCN. Licensed under [GNU GPL version 3](LICENSE). SPDX identifier `GPL-3.0-only`. Third-party works retain their original notices and licenses.

VitaLink 基于 **[VitaStream](https://github.com/devnoname120/vitastream)** 开发。感谢 devnoname120 和所有贡献者提供 PS Vita USB 音视频串流和串口支持。VitaLink 是独立的社区项目，包内不含 VitaStream。

VitaLink is an independent client built on **VitaStream**. Thank you to devnoname120 and the VitaStream contributors for USB video, audio and serial support.

- [VitaStream v2.5](https://github.com/devnoname120/vitastream/tree/v2.5) by devnoname120 and contributors, GPLv3. The panel code in `plugin/dock.h` adapts the OLED/LCD restore approach in [settings.c](https://github.com/devnoname120/vitastream/blob/v2.5/src/settings.c) for VitaLink's serial commands, timeouts and power policy. Download VitaStream separately.
- [vita-udcd-uvc](https://github.com/xerpi/vita-udcd-uvc) by xerpi, the foundation of VitaStream.
- [VitaCompanion](https://github.com/devnoname120/vitacompanion) by devnoname120, a reference for touchscreen input. See [MIT notice](VitaCompanion-LICENSE.txt).
- [Anime4K](https://github.com/bloc97/Anime4K/tree/7684e9586f8dcc738af08a1cdceb024cc184f426) by bloc97. Three GLSL shaders were converted to HLSL and compiled into VitaLink. See [MIT notice](Anime4K-LICENSE.txt) and the original license in third_party/Anime4K.
- [VitaSDK](https://github.com/vitasdk) and [taiHEN](https://github.com/henkaku/taiHEN) provide the Vita development tools and plugin environment.
- [Chromium's video presenter](https://github.com/chromium/chromium/blob/main/ui/gl/swap_chain_presenter.cc) was a reference for the NVIDIA D3D11 video processor extension.
