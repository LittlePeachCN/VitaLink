// Side-panel drawing helpers of shellui::Canvas.
void toggleRow(int i, const Str &label, bool on)
{
    auto r = button(i);
    fill(r, hover == i ? 47 : 27, 7);
    r.left += px(11);
    text(r, label, white, 0, false);
    LONG x = r.right - px(50), y = (r.bottom + r.top) / 2;
    fill({x, y - px(10), x + px(39), y + px(10)}, on ? 240 : 80, 10);
    x += px(on ? 22 : 3);
    fill({x, y - px(7), x + px(14), y + px(7)}, on ? 15 : 230, 7);
}
void padDiagram(int x)
{
    auto &p = xbox::previewPad;
    bool live = xbox::slot >= 0 && inputlink::link.gamepad() && GetForegroundWindow() == win;
    auto padKey = [&](int dx, int y, int w, const wchar_t *key, WORD mask, bool extra = false) {
        bool lit = live && ((p.wButtons & mask) || extra);
        auto r = box(x + dx, y, w, 21);
        fill(r, lit ? 240 : 48, 8);
        text(r, key, lit ? black : white);
    };
    fill(box(x + 17, 173, 242, 83), 29, 34);
    padKey(29, 150, 51, L"L", XINPUT_GAMEPAD_LEFT_SHOULDER, p.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD);
    padKey(196, 150, 51, L"R", XINPUT_GAMEPAD_RIGHT_SHOULDER, p.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD);
    padKey(101, 178, 31, L"−", XINPUT_GAMEPAD_BACK);
    padKey(144, 178, 31, L"+", XINPUT_GAMEPAD_START);
    padKey(76, 192, 21, L"↑", XINPUT_GAMEPAD_DPAD_UP);
    padKey(76, 234, 21, L"↓", XINPUT_GAMEPAD_DPAD_DOWN);
    padKey(54, 213, 21, L"←", XINPUT_GAMEPAD_DPAD_LEFT);
    padKey(98, 213, 21, L"→", XINPUT_GAMEPAD_DPAD_RIGHT);
    padKey(211, 175, 22, L"△", XINPUT_GAMEPAD_Y);
    padKey(211, 219, 22, xbox::swapAB ? L"○" : L"×", XINPUT_GAMEPAD_A);
    padKey(234, 197, 22, xbox::swapAB ? L"×" : L"○", XINPUT_GAMEPAD_B);
    padKey(188, 197, 22, L"□", XINPUT_GAMEPAD_X);
    auto stick = [&](int a, int y, int dx, int dy, WORD mask) {
        fill(box(x + a - 14, y - 14, 28, 28), 6, 14);
        int u = x + a - 8 + (live ? dx / 5400 : 0), v = y - 8 - (live ? dy / 5400 : 0);
        fill(box(u, v, 16, 16), live && (p.wButtons & mask) ? 255 : 127, 8);
    };
    stick(44, 195, p.sThumbLX, p.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB);
    stick(156, 226, p.sThumbRX, p.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB);
}
void details(int x)
{
    auto &link = inputlink::link;
    auto info = link.read();
    auto row = [&](int y, Str label, int c = soft) { text(box(x, y, 276, 27), label, c, 0, false); };
    auto state = [&]() { return !link.enabled() ? Str(L"连接输入通道") : info.brief + L"   ·   诊断  ›"; };
    auto both = [](uint32_t axes) {
        return L"左 " + to_wstring(axes & 255) + L"," + to_wstring((axes >> 8) & 255) + L"    右 " +
               to_wstring((axes >> 16) & 255) + L"," + to_wstring(axes >> 24);
    };
    bool fresh = info.online && info.canSample && info.sampleAt && GetTickCount64() - info.sampleAt < 450;
    Str readback = !info.canSample     ? L"掌机回读需新版输入插件"
                   : !fresh            ? L"等待掌机采样…"
                   : !info.sampleValid ? L"掌机暂无采样"
                                       : L"PSV   " + both(info.sampled);
    switch (pane)
    {
    case Pane::controls: {
        auto axes = xbox::map(xbox::previewPad, xbox::swapAB).axes;
        auto pairLabel = [](unsigned value) { return to_wstring(value & 255) + L"," + to_wstring((value >> 8) & 255); };
        toggleRow(43,
                  xbox::slot >= 0 && link.gamepad() && GetForegroundWindow() == win
                      ? L"Xbox   左 " + pairLabel(axes) + L"   右 " + pairLabel(axes >> 16)
                  : link.gamepad() ? Str(L"Xbox · 等待手柄")
                                   : Str(L"Xbox 360 / One"),
                  link.gamepad());
        padDiagram(x);
        row(264, info.online ? readback : Str(L"双摇杆同时按下模拟 PS 键"));
        toggleRow(44, L"手柄互换 A / B", xbox::swapAB);
        toggleRow(45, L"GAL 键盘", link.keyboard());
        key(46, L"键盘映射");
        key(47, L"互换 ○ / ×", gal::keyboard.layout.swapOX);
        toggleRow(48, L"鼠标前触屏", link.pointer());
        toggleRow(107, L"斜向满幅", xbox::squareRange);
        toggleRow(120, L"摇杆直写", xbox::direct);
        key(49, state());
        break;
    }
    case Pane::keyboard:
        row(109, gal::capture < 0 ? L"点击键位修改，重复键自动互换" : L"按下新键，Esc 取消本次修改");
        for (int i = 0; i < 15; i++)
        {
            Str label = gal::defaults[i].label;
            if (gal::draft.swapOX && (label[0] == L'○' || label[0] == L'×'))
                label[0] = label[0] == L'○' ? L'×' : L'○';
            key(50 + i,
                gal::capture == i ? L"等待按键…"
                                  : label + L"  " +
                                        (gal::draft.codes[i] == VK_NEXT    ? Str(L"PgDn")
                                         : gal::draft.codes[i] == VK_PRIOR ? Str(L"PgUp")
                                                                           : gal::name(gal::draft.codes[i])),
                gal::capture == i);
        }
        key(67, L"恢复默认");
        row(448, gal::capture < 0 ? L"开启控制后映射优先，保存后生效" : L"保留 Esc、F8、Ctrl、Alt 和 Win");
        key(65, L"取消");
        key(66, L"保存", true);
        break;
    case Pane::dock: {
        bool dark = info.panel & (VL_DARK | VL_EXTERNAL_DARK);
        bool enabled = dockui::live() && info.online && info.dock;
        fill(box(x + 60, 111, 156, 68), 112, 34);
        fill(box(x + 62, 113, 152, 64), 9, 32);
        fill(box(x + 93, 119, 90, 52), enabled && !dark ? 219 : 31, 4);
        text(box(x + 65, 126, 26, 36), L"＋");
        text(box(x + 184, 126, 26, 36), L"○");
        text(box(x + 93, 119, 90, 52), !enabled ? L"—" : dark ? L"熄屏" : L"亮屏", enabled && !dark ? 10 : 170);
        text(box(x, 187, 276, 32), dockui::status(info), soft);
        key(68, L"短按 PS", false, enabled);
        key(69, L"长按 PS · 1.8 秒", false, enabled);
        key(70, dockui::wantDark() ? L"恢复亮屏" : L"立即熄屏", false, enabled);
        toggleRow(71, L"投屏时防休眠", dockui::awake);
        row(350, L"自动熄屏");
        key(72, L"仅手动", dockui::automatic == 0);
        key(73, L"远程控制时", dockui::automatic == 1);
        key(74, L"投屏连接后", dockui::automatic == 2);
        key(75, state());
        break;
    }
    case Pane::audio: {
        row(110, L"播放策略");
        key(76, L"低延迟", !stream.synced);
        key(77, L"音画同步", stream.synced);
        row(183, stream.synced ? L"按音频缓冲延后画面" : L"优先显示最新画面");
        row(211, L"音频缓冲估算   " + to_wstring(stream.audioMs.load()) + L" ms");
        int offset = stream.offset;
        row(250,
            !offset ? Str(L"未手动补偿")
                    : (offset > 0 ? L"声音延后  " : L"画面延后  ") + to_wstring(abs(offset)) + L" ms",
            white);
        key(78, L"画面延后 10 ms");
        key(79, L"声音延后 10 ms");
        key(80, L"清除手动补偿");
        row(382, aud < 0 ? Str(L"当前仅画面") : L"输入   " + audioList[aud].name);
        row(412, errAudio.empty() ? L"底栏音量只影响电脑播放" : errAudio);
        row(440, L"录制使用采集原声，不受静音影响");
        key(81, L"设备与音频输入  ›");
        break;
    }
    case Pane::settings:
        toggleRow(82, L"全屏录制指示", showRecord);
        toggleRow(83, L"面板过渡动画", animatePanels);
        toggleRow(84, L"显示帧率及 GPU 耗时", showStats);
        key(85, L"设备与采集规格  ›");
        key(86, L"音频与延迟  ›");
        key(87, L"打开截图和录像文件夹");
        key(88, L"连接诊断  ›");
        key(89, L"快捷键  ›");
        key(90, L"关于 VitaLink  ›");
        break;
    case Pane::diagnostics:
        row(110, info.brief, white);
        row(140, info.detail);
        row(170, info.left + L"   " + info.right);
        row(200, info.touch);
        row(230, info.test);
        if (fresh && xbox::direct)
            row(260, info.axisFlags & VL_AXIS_FAILED    ? L"直写不可用或写入失败"
                     : info.axisFlags & VL_AXIS_WRITTEN ? L"已写入应用摇杆采样"
                                                        : L"等待应用读取摇杆");
        else
            row(260, info.psResult);
        if (!fresh)
            row(290, dockui::status(info));
        if (fresh)
            row(290, L"收包   " + both(info.commanded));
        row(320, info.online ? readback : renderer ? renderer->adapterName : L"未启动视频");
        key(91, link.enabled() ? L"断开输入通道" : L"连接输入通道");
        key(92, L"发送一次 ↓ 到掌机", false,
            info.online && !link.keyboard() && !link.pointer() && !link.gamepad() && !reconnect::session.waiting());
        key(93, L"控制设置  ›");
        key(94, L"返回设置");
        break;
    case Pane::shortcuts: {
        row(106, hot::capture < 0 ? L"点击改键 · 自动保存     " + to_wstring(hot::page + 1) + L" / 3"
                                  : Str(L"按新组合键 · Esc 取消 · Del 清空"));
        for (int i = 0; i < 8; i++)
        {
            int idx = hot::page * 8 + i;
            auto r = button(109 + i);
            bool capture = hot::capture == idx;
            fill(r, capture ? 238 : hover == 109 + i ? 48 : 27, 7);
            r.left += px(9);
            text(r, hot::items[idx].label, capture ? black : white, 0, false);
            r.left += px(104);
            text(r, capture ? L"等待按键…" : hot::label(hot::codes[idx]), capture ? black : soft);
        }
        key(117, L"上一页");
        key(118, L"下一页");
        key(119, L"全部默认");
        key(94, L"返回设置");
        break;
    }
    case Pane::about:
        mark(float(x + 103), 154, 1.1f);
        text(box(x, 220, 276, 42), L"VitaLink  0.9.3", white, 2);
        row(286, L"基于 VitaStream 开发");
        row(319, L"感谢 devnoname120 及所有贡献者");
        row(352, L"Anime4K · bloc97     UVC · xerpi");
        row(385, L"GPL-3.0-only   ·   详见 NOTICE.md");
        key(94, L"返回设置");
        break;
    case Pane::sources:
        for (int i = 0; i < 10; ++i)
        {
            int j = sourcePage * 10 + i - 1;
            if (j >= int(sources().size()))
                break;
            key(95 + i, j < 0 ? (choosingAudio ? L"仅画面" : L"未选择") : sources()[j].name,
                j == (choosingAudio ? aud : vid));
        }
        key(105, L"上一页", false, sourcePage > 0);
        key(106, L"下一页", false, (sourcePage + 1) * 10 <= int(sources().size()));
        key(94, L"返回设备");
        break;
    default:
        break;
    }
}