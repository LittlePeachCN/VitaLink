#include "gamepad.h"
#include "recovery.h"
constexpr COLORREF bg = RGB(16, 19, 26), panel = RGB(25, 30, 40), field = RGB(37, 44, 57), bright = RGB(240, 244, 250),
                   dim = RGB(159, 174, 195), accent = RGB(95, 229, 195);
HWND win, screen;
HFONT normal, bold, title;
float dpiScale;
int px(int x)
{
    return (int)round(x * dpiScale);
}
int width, height;
RECT box(int x, int y, int w, int h)
{
    return {px(x), px(y), px(x + w), px(y + h)};
}
void rect(HDC dc, RECT r, COLORREF c, int radius = 0)
{
    auto brush = CreateSolidBrush(c);
    auto old = SelectObject(dc, brush);
    auto pen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, px(radius), px(radius));
    SelectObject(dc, old);
    SelectObject(dc, pen);
    DeleteObject(brush);
}
void label(HDC dc, RECT r, Str s, COLORREF c, HFONT font, UINT alignment = DT_LEFT)
{
    auto old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, c);
    DrawTextW(dc, s.c_str(), -1, &r, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | alignment);
    SelectObject(dc, old);
}
vector<Device> videoList, audioList;
int vid = -1, aud = -1, mode = 0, hover = -1, fps = 0, shown = 0;
Str message, errAudio;
bool active = false, demo = false, visible = false, redraw = false, testing = false;
jthread videoThread, audioThread;
unique_ptr<Renderer> renderer;
ULONGLONG startTime, measured;
int previous;
bool fullscreen = false, precisionTimer = false;
WINDOWPLACEMENT previousPlacement{sizeof(WINDOWPLACEMENT)};
LONG_PTR originalStyle;
void releaseDevices()
{
    xbox::release();
}
void toggleFullscreen()
{
    if (!visible && !fullscreen)
        return;
    if (!fullscreen)
    {
        MONITORINFO mi{sizeof(mi)};
        if (!GetMonitorInfo(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi) ||
            !GetWindowPlacement(win, &previousPlacement))
            return;
        originalStyle = GetWindowLongPtr(win, GWL_STYLE);
        fullscreen = true;
        SetWindowLongPtr(win, GWL_STYLE, (originalStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        auto m = mi.rcMonitor;
        SetWindowPos(win, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top,
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    }
    else
    {
        fullscreen = false;
        SetWindowLongPtr(win, GWL_STYLE, originalStyle);
        SetWindowPlacement(win, &previousPlacement);
        SetWindowPos(win, nullptr, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    RECT rc;
    GetClientRect(win, &rc);
    SendMessage(win, WM_SIZE, SIZE_RESTORED, MAKELPARAM(rc.right, rc.bottom));
    SetFocus(win);
}
LRESULT CALLBACK videoProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    auto &link = inputlink::link;
    if ((msg == WM_CAPTURECHANGED || msg == WM_CANCELMODE) && xbox::drag)
    {
        xbox::drag = false;
        link.contact(0);
        if (GetCapture() == hwnd)
            ReleaseCapture();
    }
    if (link.pointer() && active && visible && !demo && renderer)
    {
        bool down = msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK;
        if (down || ((msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP) && xbox::drag))
        {
            if (down)
                SetFocus(win);
            uint32_t xy = xbox::project(renderer->displayed, short(LOWORD(lp)), short(HIWORD(lp)), !down);
            if (down && xy && GetForegroundWindow() == win)
            {
                SetCapture(hwnd);
                xbox::drag = GetCapture() == hwnd;
            }
            if (xbox::drag)
            {
                if (msg == WM_LBUTTONUP || (!down && !(wp & MK_LBUTTON)))
                {
                    xbox::drag = false;
                    link.contact(0);
                    ReleaseCapture();
                }
                else
                    link.contact(xy);
            }
            return 0;
        }
        if (msg == WM_SETCURSOR)
        {
            SetCursor(LoadCursor(nullptr, IDC_CROSS));
            return TRUE;
        }
    }
    if (msg == WM_LBUTTONDBLCLK)
    {
        toggleFullscreen();
        return 0;
    }
    if (msg == WM_LBUTTONDOWN)
    {
        SetFocus(win);
        return 0;
    }
    if (msg == WM_SETCURSOR && fullscreen)
    {
        SetCursor(nullptr);
        return TRUE;
    }
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg == WM_PAINT)
    {
        ValidateRect(hwnd, nullptr);
        redraw = true;
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
RECT preview()
{
    if (fullscreen)
    {
        RECT r;
        GetClientRect(win, &r);
        return r;
    }
    return box(20, 72, width - 340, height - 128);
}
RECT button(int i)
{
    int x = width - 280;
    switch (i)
    {
    case 13:
        return box(width - 152, height - 47, 132, 36);
    case 12:
        return box(x, 80, 110, 32);
    case 11:
        return box(x + 118, 80, 122, 32);
    case 10:
        return box(x + 125, height - 116, 115, 40);
    case 9:
        return box(width - 310, 17, 135, 36);
    case 7:
        return box(width - 571, 17, 116, 36);
    case 8:
        return box(width - 445, 17, 125, 36);
    case 0:
        return box(x, 142, 240, 38);
    case 1:
        return box(x, 218, 240, 38);
    case 2:
        return box(x, 294, 240, 38);
    case 3:
        return box(x, 353, 240, 42);
    case 4:
        return box(x, 406, 115, 36);
    case 5:
        return box(x + 125, 406, 115, 36);
    default:
        return box(x, height - 116, 115, 40);
    }
}
void invalidate()
{
    InvalidateRect(win, nullptr, FALSE);
}
Str prefs;
#include "dockui.h"
ULONGLONG galWait = 0;
int waitingDevice = 0;
bool modalInput = false;
bool dragging = false;
// Keep the actual format stable even if the menu order changes.
Str captureKey(Mode m)
{
    return to_wstring(m.w) + L"x" + to_wstring(m.h) + L"@" + to_wstring(m.fps);
}
int loadCaptureMode()
{
    wchar_t value[64]{};
    GetPrivateProfileString(L"Video", L"CaptureMode", L"", value, DWORD(size(value)), prefs.c_str());
    for (int i = 0; i < int(size(modes)); ++i)
        if (captureKey(modes[i]) == value)
            return i;
    return 0;
}
bool selectCaptureMode(int index)
{
    if (active || index < 0 || index >= int(size(modes)))
        return false;
    mode = index;
    return !prefs.empty() &&
           WritePrivateProfileString(L"Video", L"CaptureMode", captureKey(modes[mode]).c_str(), prefs.c_str());
}
void readVolume();
void loadVolume()
{
    wchar_t dir[MAX_PATH];
    auto len = GetEnvironmentVariable(L"LOCALAPPDATA", dir, MAX_PATH);
    if (!len || len >= MAX_PATH || testing)
        return;
    Str folder = Str(dir) + L"\\VitaLink";
    if (!CreateDirectory(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return;
    prefs = folder + L"\\settings.ini";
    readVolume();
}
void readVolume()
{
    mode = loadCaptureMode();
    enhancement = clamp(int(GetPrivateProfileInt(L"Video", L"Enhancement", 0, prefs.c_str())), 0, qualityCount - 1);
    clarityStrength = clamp(int(GetPrivateProfileInt(L"Video", L"ClarityStrength", 75, prefs.c_str())), 25, 100);
    animeStrength = clamp(int(GetPrivateProfileInt(L"Video", L"AnimeStrength", 75, prefs.c_str())), 0, 100);
    stream.volume = clamp(int(GetPrivateProfileInt(L"Playback", L"Volume", 35, prefs.c_str())), 0, 100);
    stream.synced = GetPrivateProfileInt(L"Playback", L"Sync", 0, prefs.c_str()) != 0;
    stream.offset = clamp(int(GetPrivateProfileInt(L"Playback", L"Offset150", 150, prefs.c_str())), 0, 300) - 150;
    stream.mute = GetPrivateProfileInt(L"Playback", L"Mute", 0, prefs.c_str()) != 0;
}
void saveVolume()
{
    if (prefs.empty())
        return;
    WritePrivateProfileString(L"Video", L"ClarityStrength", to_wstring(clarityStrength).c_str(), prefs.c_str());
    WritePrivateProfileString(L"Video", L"AnimeStrength", to_wstring(animeStrength).c_str(), prefs.c_str());
    WritePrivateProfileString(L"Video", L"Enhancement", to_wstring(enhancement).c_str(), prefs.c_str());
    WritePrivateProfileString(L"Playback", L"Sync", stream.synced ? L"1" : L"0", prefs.c_str());
    WritePrivateProfileString(L"Playback", L"Offset150", to_wstring(stream.offset + 150).c_str(), prefs.c_str());
    WritePrivateProfileString(L"Playback", L"Volume", to_wstring(stream.volume.load()).c_str(), prefs.c_str());
    WritePrivateProfileString(L"Playback", L"Mute", stream.mute ? L"1" : L"0", prefs.c_str());
}
RECT slider()
{
    return box(width - 280, min(468, (height + 294) / 2), 240, 32);
}
bool onSlider(LPARAM lp)
{
    auto r = slider();
    return PtInRect(&r, {short(LOWORD(lp)), short(HIWORD(lp))});
}
void setVolume(int v)
{
    stream.volume = clamp(v, 0, 100);
    invalidate();
}
void dragVolume(LPARAM lp)
{
    auto r = slider();
    setVolume(MulDiv(short(LOWORD(lp)) - r.left - px(52), 100, px(132)));
}
void paintVolume(HDC dc)
{
    auto r = slider();
    int v = stream.volume.load();
    label(dc, r, L"音量", dim, normal);
    label(dc, r, to_wstring(v) + L"%", stream.mute ? dim : bright, normal, DT_RIGHT);
    LONG x = r.left + px(52), y = (r.top + r.bottom) / 2, tip = x + MulDiv(v, px(132), 100);
    rect(dc, {x, y - px(2), x + px(132), y + px(2)}, RGB(67, 80, 99), 4);
    auto color = stream.mute ? dim : accent;
    if (v)
        rect(dc, {x, y - px(2), tip, y + px(2)}, color, 4);
    int t = px(dragging ? 8 : 6);
    rect(dc, {tip - t, y - t, tip + t, y + t}, color, 18);
}
void refresh()
{
    auto update = [](auto &list, int &idx, auto scan) {
        Str old = idx >= 0 ? list[idx].id : L"";
        idx = -1;
        list = scan();
        for (int i = 0; i < (int)list.size(); i++)
        {
            if (!old.empty() && list[i].id == old)
            {
                idx = i;
                break;
            }
            if (idx < 0 && isVita(list[i].name + list[i].id))
                idx = i;
        }
    };
    try
    {
        update(videoList, vid, cameras);
        update(audioList, aud, inputs);
        message = vid < 0 ? L"未识别到 VitaStream" : L"设备就绪，点击连接";
    }
    catch (HRESULT h)
    {
        message = L"设备枚举失败  " + errorCode(h);
    }
    errAudio.clear();
    invalidate();
}
#include "mediaui.h"
void stopSession()
{
    media::end();
    dockui::end();
    reconnect::reset();
    if (active && !demo)
        inputlink::link.disarm();
    galWait = 0;
    if (fullscreen)
        toggleFullscreen();
    if (precisionTimer)
    {
        timeEndPeriod(1);
        precisionTimer = false;
    }
    releaseDevices();
    videoThread.request_stop();
    audioThread.request_stop();
    videoThread = {};
    audioThread = {};
    visible = active = demo = false;
    ShowWindow(screen, SW_HIDE);
    renderer.reset();
    fps = shown = 0;
    {
        lock_guard l(stream.guard);
        stream.queue.frames.clear();
        stream.audioMs = 0;
        stream.video.clear();
        stream.videoFatal = false;
        stream.audio.clear();
    }
    stream.count = 0;
    stream.packets = 0;
    message = L"已断开";
    errAudio.clear();
    invalidate();
}
void connectDevice(bool test)
{
    if (active)
        return;
    if (!test && vid < 0)
    {
        message = L"请先选择视频设备";
        invalidate();
        return;
    }
    try
    {
        auto m = modes[mode];
        renderer = make_unique<Renderer>();
        renderer->init(screen, m);
        precisionTimer = timeBeginPeriod(1) == TIMERR_NOERROR;
        active = true;
        demo = test;
        message = test ? L"测试图案 · 无设备输入" : L"正在等待视频帧…";
        startTime = measured = GetTickCount64();
        previous = 0;
        if (!test)
        {
            reconnect::reset();
            reconnect::session.begin(videoList[vid], aud >= 0 ? audioList[aud] : Device{});
            videoThread = jthread(capture, videoList[vid].id, m);
            if (aud >= 0)
                audioThread = jthread(monitorAudio, audioList[aud].id);
        }
    }
    catch (HRESULT h)
    {
        stopSession();
        message = L"图形初始化失败  " + errorCode(h);
    }
    invalidate();
}
Str modeName(int i)
{
    auto m = modes[i];
    return to_wstring(m.w) + L" × " + to_wstring(m.h) + L"    /    " + to_wstring(m.fps) + L" FPS";
}
void paint(HDC dc)
{
    rect(dc, box(0, 0, width + 1, height + 1), bg);
    rect(dc, box(20, 18, 34, 34), accent, 12);
    label(dc, box(20, 17, 34, 34), L"V", bg, title, DT_CENTER);
    label(dc, box(65, 12, 120, 44), L"VitaLink", bright, title);
    label(dc, box(173, 17, 90, 35), L"v0.8.1", dim, normal);
    for (int i : {7, 8})
    {
        auto r = button(i);
        rect(dc, r, hover == i ? RGB(53, 65, 82) : field, 12);
        label(dc, r, i == 7 ? (stream.synced ? L"音画同步  ▾" : L"低延迟  ▾") : L"全屏   F11",
              i == 7    ? accent
              : visible ? bright
                        : dim,
              normal, DT_CENTER);
    }
    auto quality = button(9);
    rect(dc, quality, hover == 9 ? RGB(53, 65, 82) : field, 12);
    const wchar_t *names[] = {L"标准画质  ▾",    L"RTX VSR  ▾",     L"VSR 对比  ▾",    L"GPU 锐化  ▾", L"锐化对比  ▾",
                              L"Anime4K 均衡 ▾", L"Anime4K 柔和 ▾", L"Anime4K 降噪 ▾", L"整数缩放 ▾", L"清晰缩放 ▾"};
    static_assert(size(names) == qualityCount);
    label(dc, quality, names[enhancement], enhancement ? accent : bright, normal, DT_CENTER);
    label(dc, box(width - 168, 16, 148, 36),
          demo                           ? L"测试模式"
          : visible                      ? L"●  USB 已连接"
          : reconnect::session.waiting() ? L"●  正在重连"
          : active                       ? L"正在连接"
                                         : L"USB 未连接",
          visible ? accent : dim, bold, DT_RIGHT);
    rect(dc, preview(), RGB(8, 11, 16), 16);
    if (!visible)
    {
        int center = (height + 16) / 2;
        int mid = (width - 300) / 2;
        rect(dc, box(mid - 47, center - 89, 94, 50), field, 24);
        rect(dc, box(mid - 26, center - 84, 52, 40), bg, 6);
        rect(dc, box(mid - 39, center - 66, 9, 3), accent);
        rect(dc, box(mid - 36, center - 69, 3, 9), accent);
        rect(dc, box(mid + 32, center - 68, 6, 6), accent, 6);
        label(dc, box(20, center - 24, width - 340, 38),
              reconnect::session.waiting()
                  ? (reconnect::session.picture.due ? L"等待 PS Vita 重新连接" : L"正在恢复画面")
              : active  ? L"正在接收画面"
              : vid < 0 ? L"连接你的 PS Vita"
                        : L"准备开始投屏",
              bright, title, DT_CENTER);
        label(dc, box(20, center + 19, width - 340, 26),
              reconnect::session.waiting() ? L"重新插入 USB 数据线后将自动恢复投屏"
                                           : L"使用 VitaStream Webcam 版和 USB 数据线",
              dim, normal, DT_CENTER);
        label(dc, box(20, center + 45, width - 340, 26),
              reconnect::session.waiting() ? L"按 Esc 取消重连 · 恢复后请重新开启输入控制"
                                           : L"连接后刷新设备，选择视频与音频输入",
              dim, normal, DT_CENTER);
    }
    int x = width - 280;
    rect(dc, box(x - 20, 72, 280, height - 128), panel, 16);
    auto dockInfo = inputlink::link.read();
    bool panelOff = dockInfo.online && (dockInfo.panel & VL_DARK);
    rect(dc, button(12), hover == 12 ? RGB(53, 65, 82) : field, 10);
    label(dc, button(12), panelOff ? L"已熄屏 ▾" : L"掌机管理 ▾", panelOff ? accent : bright, normal, DT_CENTER);
    auto &ctl = inputlink::link;
    bool on = ctl.keyboard() || ctl.gamepad() || ctl.pointer();
    Str control = ctl.gamepad()    ? (xbox::slot < 0 ? L"等待手柄"
                                      : !xbox::ready ? L"松开手柄"
                                                     : L"Xbox " + to_wstring(xbox::slot + 1))
                  : ctl.keyboard() ? (gal::keyboard.layout.swapOX ? L"键盘 ×" : L"键盘 ○")
                                   : L"";
    if (ctl.pointer())
        control += control.empty() ? L"鼠标触屏" : L"+触";
    if (galWait)
        control = L"连接中…";
    if (control.empty())
        control = L"输入映射";
    rect(dc, button(11), on ? accent : hover == 11 ? RGB(53, 65, 82) : field, 10);
    label(dc, button(11), control + L" ▾", on ? bg : bright, normal, DT_CENTER);
    paintVolume(dc);
    auto info = inputlink::link.read();
    rect(dc, button(10), hover == 10 ? RGB(53, 65, 82) : field, 12);
    label(dc, button(10), info.online && GetTickCount64() < info.showUntil ? info.shortResult : info.brief,
          info.online ? accent : bright, normal, DT_CENTER);
    Str captions[] = {L"视频设备", L"采集规格", L"音频输入"};
    Str items[] = {vid < 0 ? L"选择视频设备" : videoList[vid].name,
                   modeName(mode),
                   aud < 0 ? L"仅画面" : audioList[aud].name,
                   reconnect::session.waiting() ? L"取消重连"
                   : active                     ? L"断开连接"
                                                : L"连接 PSV",
                   L"刷新设备",
                   stream.mute ? L"取消静音" : L"静音",
                   demo ? L"退出测试" : L"测试画面"};
    for (int i = 0; i < (int)size(items); i++)
    {
        auto r = button(i);
        bool disabled = active && (i < 3 || i == 4 || (i == 6 && !demo));
        if (i < 3)
            label(dc, box(x, 116 + 76 * i, 240, 24), captions[i], dim, normal);
        rect(dc, r,
             i == 3                    ? (hover == i ? RGB(141, 248, 218) : accent)
             : hover == i && !disabled ? RGB(53, 65, 82)
                                       : field,
             12);
        if (i < 3)
        {
            r.left += px(12);
            r.right -= px(28);
            label(dc, box(x + 210, 142 + i * 76, 25, 38), L"▾", dim, normal, DT_CENTER);
        }
        label(dc, r, items[i],
              i == 3     ? bg
              : disabled ? dim
                         : bright,
              i == 3 ? bold : normal, i < 3 ? DT_LEFT : DT_CENTER);
    }
    label(
        dc, box(20, height - 51, width - 340, 44),
        media::until ? media::note : (visible && renderer && renderer->timer.ms >= 0
             ? L"GPU " + to_wstring(renderer->timer.ms).substr(0, to_wstring(renderer->timer.ms).find(L".") + 3) +
                   L" ms"
             : message) +
            (visible && renderer && enhancement ? L"    " + renderer->qualityStatus : L"") +
            (visible && !demo && stream.synced ? L"    缓冲估算 " + to_wstring(stream.audioMs.load()) + L" ms" : L"") +
            (stream.offset != 0 ? Str(stream.offset > 0 ? L"    声音延后 " : L"    画面延后 ") +
                                      to_wstring(abs(stream.offset.load())) + L" ms"
                                : L"") +
            (visible ? L"     " + to_wstring(fps) + L" FPS" : L""),
        visible ? accent : dim, normal);
    Str sound = !errAudio.empty() ? errAudio
                : demo            ? L"测试图案无声音"
                : aud < 0         ? L"仅画面"
                : stream.mute     ? L"已静音"
                : stream.packets  ? L"48 kHz   /   立体声"
                                  : L"音频待机";
    label(dc, box(width - 330, height - 51, 168, 44), sound, dim, normal, DT_RIGHT);
    rect(dc, button(13), hover == 13 ? RGB(53, 65, 82) : field, 10);
    label(dc, button(13), media::caption(), media::recorder.running ? RGB(255, 116, 116) : bright, normal, DT_CENTER);
}
void changeQuality(int modeIndex)
{
    enhancement = modeIndex;
    if (renderer)
    {
        renderer->failure = S_OK;
        renderer->verified = 0;
        renderer->probeNext = false;
    }
    saveVolume();
    redraw = true;
    invalidate();
}
void checkQuality()
{
    if (renderer && (enhancement == 1 || enhancement == 2))
    {
        renderer->probeNext = true;
        renderer->failure = S_OK;
        redraw = true;
        invalidate();
    }
}

void galToggle(int device = 0)
{
    if (reconnect::session.waiting())
        return;
    auto &link = inputlink::link;
    releaseDevices();
    if (galWait)
    {
        galWait = 0;
        invalidate();
        return;
    }
    if (!device && link.keyboard())
    {
        link.toggleGal();
        invalidate();
        return;
    }
    auto info = link.read();
    if (!info.online)
    {
        link.start();
        waitingDevice = device;
        galWait = GetTickCount64() + 5000;
        invalidate();
        return;
    }
    if (device)
    {
        if (!info.extended)
            MessageBox(win, L"请更新 VitaLinkInput.skprx 至 v0.5.0 并重启掌机。", L"输入映射", MB_ICONINFORMATION);
        else
            link.toggleDevice(device == 2);
        invalidate();
        return;
    }
    if (!info.gal)
    {
        MessageBox(win, L"当前掌机插件仅支持单次测试。请将 VitaLinkInput.skprx 更新至 v0.5.0 并重启 PSV。", L"GAL 键盘",
                   MB_ICONINFORMATION);
        return;
    }
    link.toggleGal();
    invalidate();
}
void galSettings()
{
    releaseDevices();
    galWait = 0;
    if (DialogBoxW(GetModuleHandle(nullptr), MAKEINTRESOURCEW(101), win, gal::settings) == IDOK)
        gal::keyboard.layout.save(prefs);
    SetFocus(win);
    invalidate();
}
void click(int i)
{
    if (i == 13)
        return media::menu();
    if (i == 12)
    {
        dockui::menu();
        return;
    }
    if (i == 11)
    {
        auto r = button(11);
        POINT p{r.left, r.bottom};
        ClientToScreen(win, &p);
        auto menu = CreatePopupMenu();
        auto &ctl = inputlink::link;
        AppendMenu(menu, MF_STRING | (ctl.gamepad() ? MF_CHECKED : 0), 4, L"Xbox 360 / One 手柄    Ctrl+G");
        AppendMenu(menu, MF_STRING | (xbox::swapAB ? MF_CHECKED : 0), 6, L"手柄互换 A / B");
        AppendMenu(menu, MF_STRING | (ctl.pointer() ? MF_CHECKED : 0), 5, L"鼠标前触屏（实验）    Ctrl+T");
        AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenu(menu, MF_STRING, 1, inputlink::link.keyboard() ? L"关闭键盘控制    F8" : L"开启键盘控制    F8");
        AppendMenu(menu, MF_STRING, 2, L"查看与修改键位    F9");
        AppendMenu(menu, MF_STRING | (gal::keyboard.layout.swapOX ? MF_CHECKED : 0), 3, L"互换 ○ / ×    F3");
        int choice = TrackPopupMenu(menu, TPM_RETURNCMD, p.x, p.y, 0, win, nullptr);
        DestroyMenu(menu);
        if (choice == 4 || choice == 5)
            galToggle(choice - 3);
        if (choice == 6)
        {
            releaseDevices();
            xbox::swapAB = !xbox::swapAB;
            if (!prefs.empty())
                WritePrivateProfileString(L"Xbox", L"SwapAB", xbox::swapAB ? L"1" : L"0", prefs.c_str());
        }
        if (choice == 1)
            galToggle();
        if (choice == 2)
            galSettings();
        if (choice == 3)
        {
            releaseDevices();
            gal::keyboard.layout.swapOX = !gal::keyboard.layout.swapOX;
            gal::keyboard.layout.save(prefs);
            invalidate();
        }
        return;
    }
    if (i == 10)
    {
        auto &link = inputlink::link;
        if (!link.enabled())
        {
            link.start();
            invalidate();
            return;
        }
        auto info = link.read();
        HMENU menu = CreatePopupMenu();
        Str linkTitle = L"VitaLinkInput   " + info.port +
                        (info.online ? (info.dock       ? L"  0.5 兼容"
                                        : info.fix      ? L"  α3.1"
                                        : info.extended ? L"  α3"
                                        : info.gal      ? L"  α2"
                                        : info.patched  ? L"  α1.1"
                                                        : L"  α1")
                                     : L"");
        AppendMenu(menu, MF_GRAYED, 0, linkTitle.c_str());
        AppendMenu(menu, MF_GRAYED, 0, info.detail.c_str());
        if (info.online && info.fix)
        {
            Str shoulders = info.left + L"    " + info.right;
            if (!info.left.empty() || !info.right.empty())
                AppendMenu(menu, MF_GRAYED, 0, shoulders.c_str());
            if (!info.touch.empty())
                AppendMenu(menu, MF_GRAYED, 0, info.touch.c_str());
        }
        else if (info.online && info.extended)
            AppendMenu(menu, MF_GRAYED, 0, L"请升级至 v0.5.0 修复肩键及触屏");
        if (!info.test.empty())
            AppendMenu(menu, MF_GRAYED, 0, info.test.c_str());
        AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenu(
            menu,
            (info.online && !reconnect::session.waiting() && !link.keyboard() && !link.gamepad() && !link.pointer()
                 ? MF_STRING
                 : MF_GRAYED),
            1, L"发送一次十字键 ↓（会操作掌机）");
        AppendMenu(menu, MF_STRING, 2, L"断开输入连接");
        auto r = button(10);
        POINT p{r.left, r.top};
        ClientToScreen(win, &p);
        int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_BOTTOMALIGN, p.x, p.y, 0, win, nullptr);
        DestroyMenu(menu);
        if (choice == 1)
            link.down();
        if (choice == 2)
        {
            galWait = 0;
            releaseDevices();
            link.stop();
        }
        invalidate();
        return;
    }
    if (i == 9)
    {
        HMENU menu = CreatePopupMenu();
        const wchar_t *entries[] = {L"标准 · 双线性缩放",        L"NVIDIA RTX 视频超分（驱动请求）",
                                    L"左标准 / 右 RTX 视频处理", L"GPU 锐化",
                                    L"左标准 / 右 GPU 锐化",     L"Anime4K · 均衡 2×",
                                    L"Anime4K · 柔和修复 + 2×",  L"Anime4K · 降噪 2×",
                                    L"像素画 · 整数缩放", L"清晰缩放 · 文字与线稿"};
        static_assert(size(entries) == qualityCount);
        for (int j = 0; j < (int)size(entries); ++j)
            AppendMenu(menu, MF_STRING | (enhancement == j ? MF_CHECKED : 0), j + 1, entries[j]);
        AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenu(menu, MF_STRING | ((visible && (enhancement == 1 || enhancement == 2)) ? 0 : MF_GRAYED), 20,
                   L"检查 VSR 开关差异      V");
        AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenu(menu, MF_STRING | (animeCompare ? MF_CHECKED : 0), 21, L"Anime4K 左右对比     C");
        HMENU strength = CreatePopupMenu();
        for (int amount : {25, 50, 75, 100})
            AppendMenu(strength, MF_STRING | (animeStrength == amount ? MF_CHECKED : 0), 100 + amount,
                       (to_wstring(amount) + L"%").c_str());
        AppendMenu(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(strength), L"Anime4K 混合强度");
        AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenu(menu, MF_STRING | (clarityCompare ? MF_CHECKED : 0), 22, L"清晰缩放左右对比     C");
        HMENU clarity = CreatePopupMenu();
        for (int amount : {25, 50, 75, 100})
            AppendMenu(clarity, MF_STRING | (clarityStrength == amount ? MF_CHECKED : 0), 200 + amount,
                       (to_wstring(amount) + L"%").c_str());
        AppendMenu(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(clarity), L"清晰缩放强度");
        if (renderer)
        {
            AppendMenu(menu, MF_STRING | MF_GRAYED, 0, renderer->adapterName.c_str());
            AppendMenu(menu, MF_STRING | MF_GRAYED, 0, renderer->qualityStatus.c_str());
        }
        auto r = button(9);
        POINT p{r.left, r.bottom};
        ClientToScreen(win, &p);
        int choice = TrackPopupMenu(menu, TPM_RETURNCMD, p.x, p.y, 0, win, nullptr);
        DestroyMenu(menu);
        if (choice == 22 || choice >= 225)
        {
            if (choice == 22)
                clarityCompare = !clarityCompare;
            else
                clarityStrength = choice - 200;
            changeQuality(clarityMode);
        }
        else if (choice == 21)
        {
            animeCompare = !animeCompare;
            changeQuality(enhancement < 5 || enhancement > 7 ? 5 : enhancement);
        }
        else if (choice >= 125)
        {
            animeStrength = choice - 100;
            changeQuality(enhancement < 5 || enhancement > 7 ? 5 : enhancement);
        }
        else if (choice == 20)
            checkQuality();
        else if (choice)
            changeQuality(choice - 1);
        return;
    }
    if (i == 8)
    {
        toggleFullscreen();
        return;
    }
    if (i == 7)
    {
        HMENU menu = CreatePopupMenu();
        AppendMenu(menu, MF_STRING | (!stream.synced ? MF_CHECKED : 0), 1, L"低延迟 · 最新画面优先");
        AppendMenu(menu, MF_STRING | (stream.synced ? MF_CHECKED : 0), 2, L"音画同步 · 跟随音频缓冲");
        AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
        int offset = stream.offset;
        Str desc = L"手动补偿   " +
                   (offset == 0 ? Str(L"关闭")
                                : Str(offset > 0 ? L"声音延后 " : L"画面延后 ") + to_wstring(abs(offset)) + L" ms");
        AppendMenu(menu, MF_STRING | MF_GRAYED, 0, desc.c_str());
        AppendMenu(menu, MF_STRING, 3, L"声音偏早 · 延后声音 10 ms     →");
        AppendMenu(menu, MF_STRING, 4, L"声音偏晚 · 延后画面 10 ms     ←");
        AppendMenu(menu, MF_STRING, 5, L"清除手动补偿     0");
        auto r = button(7);
        POINT p{r.left, r.bottom};
        ClientToScreen(win, &p);
        int choice = TrackPopupMenu(menu, TPM_RETURNCMD, p.x, p.y, 0, win, nullptr);
        DestroyMenu(menu);
        if (choice == 1 || choice == 2)
            stream.synced = choice == 2;
        if (choice >= 3)
            stream.offset = choice == 5 ? 0 : clamp(offset + (choice == 3 ? 10 : -10), -150, 150);
        if (choice)
        {
            saveVolume();
            invalidate();
        }
        return;
    }
    if (i == 3)
    {
        if (active)
            stopSession();
        else
            connectDevice(false);
        return;
    }
    if (i == 5)
    {
        stream.mute = !stream.mute;
        saveVolume();
        invalidate();
        return;
    }
    if (i == 6 && demo)
    {
        stopSession();
        return;
    }
    if (active)
        return;
    if (i == 4)
    {
        refresh();
        return;
    }
    if (i == 6)
    {
        connectDevice(true);
        return;
    }
    if (i < 0 || i > 2)
        return;
    HMENU menu = CreatePopupMenu();
    int n = i == 1 ? (int)size(modes) : int((i ? audioList : videoList).size());
    int &idx = i == 0 ? vid : i == 1 ? mode : aud;
    for (int j = i == 1 ? 0 : -1; j < n; j++)
    {
        Str name = j < 0 ? (i ? L"仅画面" : L"未选择") : i == 1 ? modeName(j) : (i ? audioList : videoList)[j].name;
        AppendMenu(menu, MF_STRING | (idx == j ? MF_CHECKED : 0), j + 2, name.c_str());
    }
    auto r = button(i);
    POINT p{r.left, r.bottom};
    ClientToScreen(win, &p);
    int choice = TrackPopupMenu(menu, TPM_RETURNCMD, p.x, p.y, 0, win, nullptr);
    DestroyMenu(menu);
    if (choice)
    {
        if (i == 1)
            message = selectCaptureMode(choice - 2) ? L"采集规格已保存，下次启动自动恢复"
                                                    : L"配置写入失败，采集规格仅本次生效";
        else
        {
            idx = choice - 2;
            message = vid < 0 ? L"请先选择视频设备" : L"设备就绪，点击连接";
        }
        invalidate();
    }
}
void stopAudio()
{
    audioThread.request_stop();
    audioThread = {};
    lock_guard l(stream.guard);
    stream.audio.clear();
    stream.audioMs = 0;
    stream.packets = 0;
}
void losePicture(ULONGLONG now)
{
    media::end();
    dockui::end();
    auto &s = reconnect::session;
    ++reconnect::generation;
    s.lost(now, fullscreen);
    galWait = 0;
    releaseDevices();
    inputlink::link.disarm();
    videoThread.request_stop();
    audioThread.request_stop();
    if (fullscreen)
        toggleFullscreen();
    visible = false;
    ShowWindow(screen, SW_HIDE);
    videoThread = {};
    stopAudio();
    {
        lock_guard l(stream.guard);
        stream.queue.frames.clear();
        stream.count = 0;
        stream.video.clear();
        stream.videoFatal = false;
    }
    fps = shown = previous = 0;
    redraw = false;
    errAudio.clear();
    message = L"投屏中断，正在等待 VitaStream";
    invalidate();
}
void resumeScan(reconnect::Scan results, ULONGLONG now)
{
    auto &s = reconnect::session;
    if (results.generation != reconnect::generation || !active || demo)
        return;
    if (results.video)
    {
        int v = reconnect::match(s.video, results.videos);
        if (v < 0)
        {
            s.picture.schedule(now);
            invalidate();
            return;
        }
        videoList = move(results.videos);
        vid = v;
        s.video = videoList[v];
        s.picture.due = 0;
        startTime = measured = now;
        if (!testing)
            videoThread = jthread(capture, s.video.id, modes[mode]);
        message = L"已找到设备，正在恢复画面";
    }
    if (!s.audio.id.empty())
    {
        int a = reconnect::match(s.audio, results.audios);
        if (a < 0)
        {
            s.sound.schedule(now);
            errAudio = L"等待原音频设备";
        }
        else
        {
            audioList = move(results.audios);
            aud = a;
            s.audio = audioList[a];
            s.sound.due = 0;
            errAudio = L"正在恢复声音";
            if (!testing)
                audioThread = jthread(monitorAudio, s.audio.id);
        }
    }
    invalidate();
}
void pollRecovery(ULONGLONG now)
{
    auto &s = reconnect::session;
    auto &task = reconnect::task;
    if (task.valid())
    {
        if (task.wait_for(chrono::seconds(0)) != future_status::ready)
            return;
        try
        {
            resumeScan(task.get(), now);
        }
        catch (const exception &)
        {
            stopSession();
            message = L"重连失败，请重新连接";
        }
        return;
    }
    if (testing || !active || demo)
        return;
    bool video = s.picture.ready(now);
    if (!video && (!visible || !s.sound.ready(now)))
        return;
    try
    {
        task = async(launch::async, reconnect::scan, reconnect::generation, video, !s.audio.id.empty());
    }
    catch (const system_error &)
    {
        (video ? s.picture : s.sound).schedule(now);
    }
}
void tick()
{
    auto &session = reconnect::session;
    if (!active)
        return;
    auto now = GetTickCount64();
    Mode m = modes[mode];
    Bytes frame;
    Str error, audioErr;
    bool fatal = false;
    if (demo && ((now - startTime) * m.fps / 1000 >= unsigned(stream.count.load())))
    {
        frame = testPattern(m, stream.count++);
        media::recorder.push(false, clockMs(), frame.data(), frame.size());
    }
    else
    {
        lock_guard l(stream.guard);
        stream.queue.pull(clockMs(), stream.hold(), frame);
        error = stream.video;
        fatal = stream.videoFatal;
        audioErr = stream.audio;
    }
    if (!error.empty())
    {
        if (!fatal && session.eligible())
        {
            losePicture(now);
            return;
        }
        stopSession();
        message = error;
        invalidate();
        return;
    }
    if (!audioErr.empty() && !demo && reconnect::vita(session.video) && !session.audio.id.empty())
    {
        stopAudio();
        session.sound.schedule(now);
        errAudio = L"音频中断，正在重连";
        invalidate();
    }
    else if (session.sound.attempts)
    {
        if (stream.packets > 0)
        {
            session.sound = {};
            errAudio.clear();
            invalidate();
        }
    }
    else if (audioErr != errAudio)
    {
        errAudio = audioErr;
        invalidate();
    }
    if (!frame.empty() || (visible && redraw))
    {
        try
        {
            media::take(m, frame);
            bool received = !frame.empty();
            renderer->draw(screen, m, move(frame));
            redraw = false;
            if (received)
            {
                shown++;
                dockui::lastFrame = now;
            }
            if (!visible)
            {
                visible = true;
                ShowWindow(screen, SW_SHOWNA);
                if (!demo)
                {
                    if (dockui::live())
                        inputlink::link.start();
                    bool recovered = session.waiting();
                    session.firstFrame();
                    if (session.restoreFull && GetForegroundWindow() == win && !IsIconic(win))
                        toggleFullscreen();
                    session.restoreFull = false;
                    message = recovered ? L"已恢复投屏" : L"实时预览";
                }
                invalidate();
            }
        }
        catch (HRESULT h)
        {
            stopSession();
            message = L"显示失败  " + errorCode(h);
            invalidate();
            return;
        }
    }
    if (now - measured >= 1000)
    {
        fps = int((shown - previous) * 1000ULL / (now - measured));
        previous = shown;
        measured = now;
        invalidate();
    }
}
int hit(LPARAM l)
{
    POINT p{short(LOWORD(l)), short(HIWORD(l))};
    if (fullscreen)
        return -1;
    for (int i = 0; i < 14; i++)
    {
        auto r = button(i);
        if (PtInRect(&r, p))
            return i;
    }
    return -1;
}
LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize = {px(860), px(640)};
        return 0;
    case WM_SIZE: {
        if (wp == SIZE_MINIMIZED)
            return 0;
        width = int(LOWORD(lp) / dpiScale);
        height = int(HIWORD(lp) / dpiScale);
        RECT r = preview();
        if (screen)
            MoveWindow(screen, r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE);
        redraw = true;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (onSlider(lp))
        {
            dragging = true;
            SetCapture(hwnd);
            dragVolume(lp);
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (dragging)
        {
            dragging = false;
            saveVolume();
            invalidate();
        }
        return 0;
    case WM_MOUSEMOVE: {
        if (dragging)
        {
            dragVolume(lp);
            return 0;
        }
        if (onSlider(lp))
        {
            SetCursor(LoadCursor(nullptr, IDC_HAND));
            return 0;
        }
        int i = hit(lp);
        if (i != hover)
        {
            hover = i;
            invalidate();
        }
        if (i >= 0)
            SetCursor(LoadCursor(nullptr, IDC_HAND));
        return 0;
    }
    case WM_LBUTTONUP:
        if (dragging)
        {
            dragVolume(lp);
            ReleaseCapture();
            return 0;
        }
        click(hit(lp));
        return 0;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
        modalInput = false;
        break;
    case WM_KILLFOCUS:
    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
    case WM_CANCELMODE:
        if (msg == WM_ENTERMENULOOP || msg == WM_ENTERSIZEMOVE)
            modalInput = true;
        galWait = 0;
        releaseDevices();
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wp == VK_HOME)
            inputlink::link.homeKey(false);
        if (inputlink::link.keyboard() && gal::keyboard.event(UINT(wp), false, false))
        {
            inputlink::link.buttons(gal::keyboard.state());
            return 0;
        }
        break;
    case WM_SYSKEYDOWN:
        releaseDevices();
        if (wp == VK_RETURN && (lp & (1 << 29)))
        {
            if (!(lp & (1 << 30)))
                toggleFullscreen();
            return 0;
        }
        break;
    case WM_KEYDOWN:
        if ((wp == 'S' || wp == 'R') && (GetKeyState(VK_CONTROL) & 0x8000))
        {
            if (!(lp & (1 << 30)))
                media::action(wp == 'S' ? 1 : 2);
            return 0;
        }
        if ((wp == 'D' || wp == 'P') && (GetKeyState(VK_CONTROL) & 0x8000))
        {
            if (!(lp & (1 << 30)))
                dockui::action(wp == 'D' ? 3 : 4);
            return 0;
        }
        if (wp == VK_HOME && dockui::live() && (!inputlink::link.keyboard() || !gal::keyboard.layout.map(VK_HOME)))
        {
            if (!(lp & (1 << 30)))
                inputlink::link.homeKey(true);
            return 0;
        }
        if ((wp == 'G' || wp == 'T') && (GetKeyState(VK_CONTROL) & 0x8000))
        {
            if (!(lp & (1 << 30)))
                galToggle(wp == 'G' ? 1 : 2);
            return 0;
        }
        if (wp == VK_F8 || wp == VK_F9 || wp == VK_F3)
        {
            if (lp & (1 << 30))
                return 0;
            if (wp == VK_F8)
                galToggle();
            if (wp == VK_F9)
                galSettings();
            if (wp == VK_F3)
            {
                releaseDevices();
                gal::keyboard.layout.swapOX = !gal::keyboard.layout.swapOX;
                gal::keyboard.layout.save(prefs);
                invalidate();
            }
            return 0;
        }
        if (inputlink::link.keyboard())
        {
            if (wp == VK_CONTROL)
            {
                releaseDevices();
                return 0;
            }
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (!ctrl && gal::keyboard.event(UINT(wp), true, (lp & (1 << 30)) != 0))
            {
                inputlink::link.buttons(gal::keyboard.state());
                return 0;
            }
            if (!ctrl && (wp == VK_RETURN || (wp >= VK_LEFT && wp <= VK_DOWN)))
                return 0;
        }
        if (wp == 'V')
        {
            if (!(lp & (1 << 30)))
                checkQuality();
            return 0;
        }
        if (wp == 'C' && !(lp & (1 << 30)))
        {
            if (enhancement == clarityMode)
            {
                clarityCompare = !clarityCompare;
                changeQuality(clarityMode);
                return 0;
            }
            animeCompare = !animeCompare;
            changeQuality(enhancement < 5 || enhancement > 7 ? 5 : enhancement);
            return 0;
        }
        if (wp == 'Q')
        {
            if (!(lp & (1 << 30)))
                changeQuality((enhancement + 1) % qualityCount);
            return 0;
        }
        if (wp == VK_F11 || (wp == VK_ESCAPE && fullscreen))
        {
            if (!(lp & (1 << 30)))
                toggleFullscreen();
            return 0;
        }
        if (wp == VK_ESCAPE && (lp & (1 << 30)))
            return 0;
        if (wp == VK_LEFT || wp == VK_RIGHT || wp == '0')
        {
            stream.offset = wp == '0' ? 0 : clamp(stream.offset.load() + (wp == VK_RIGHT ? 10 : -10), -150, 150);
            saveVolume();
            invalidate();
            return 0;
        }
        if (wp == VK_UP || wp == VK_DOWN)
        {
            setVolume(stream.volume + (wp == VK_UP ? 5 : -5));
            saveVolume();
            return 0;
        }
        if (wp == 'M')
        {
            click(5);
            return 0;
        }
        if (wp == VK_ESCAPE && active)
            stopSession();
        if (wp == VK_F5 && !active)
            refresh();
        if (wp == VK_RETURN && !(lp & (1 << 30)))
            click(3);
        return 0;
    case WM_APP + 1:
    case WM_TIMER:
        if (msg == WM_TIMER)
        {
            auto &link = inputlink::link;
            media::poll();
            link.heartbeat();
            dockui::update();
            static int priorPanel = -1;
            int flags = link.read().panel;
            if (flags != priorPanel)
            {
                priorPanel = flags;
                invalidate();
            }
            pollRecovery(GetTickCount64());
            if (galWait)
            {
                if (GetTickCount64() >= galWait || GetForegroundWindow() != win)
                {
                    galWait = 0;
                    invalidate();
                }
                else if (link.read().online)
                {
                    galWait = 0;
                    galToggle(waitingDevice);
                }
            }
            static int lastMode = 0;
            int bits = (link.gamepad() ? 1 : 0) | (link.pointer() ? 2 : 0);
            if (lastMode != bits)
            {
                lastMode = bits;
                releaseDevices();
                invalidate();
            }
            if (xbox::poll(!modalInput && GetForegroundWindow() == win && GetFocus() == win))
                invalidate();
            static bool before = false;
            if (link.keyboard() != before)
            {
                before = link.keyboard();
                if (!before)
                    gal::keyboard.clear();
                invalidate();
            }
        }
        if (msg == WM_TIMER && inputlink::link.enabled() && !fullscreen)
        {
            static ULONGLONG next = 0;
            if (GetTickCount64() >= next)
            {
                next = GetTickCount64() + 300;
                RECT area = button(10);
                InvalidateRect(hwnd, &area, FALSE);
            }
        }
        tick();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT st;
        HDC dc = BeginPaint(hwnd, &st);
        RECT r;
        GetClientRect(hwnd, &r);
        HDC mem = CreateCompatibleDC(dc);
        auto bmp = CreateCompatibleBitmap(dc, r.right, r.bottom);
        auto old = SelectObject(mem, bmp);
        paint(mem);
        BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &st);
        return 0;
    }
    case WM_CLOSE:
        inputlink::link.stop();
        if (reconnect::task.valid())
            reconnect::task.wait();
        saveVolume();
        stopSession();
        media::poll(true);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
#include "validation.h"
#include "linktests.h"
#include "recoverytests.h"
#include "docktests.h"
#include "mediatests.h"
void selfTest()
{
    ofstream log("selftest.log");
    mediaTests(log);
    linkTests(log);
    keyboardTests(log);
    padTests(log);
    dockTests(log);
    recoveryTests(log);
    log << "Video devices: " << videoList.size() << " matched: " << vid << "\nAudio inputs: " << audioList.size()
        << " matched: " << aud << endl;
    {
        VideoQueue q;
        Bytes a{1}, b2{2}, dstFrame;
        q.push(10, a, 0);
        q.push(20, b2, 0);
        q.pull(21, 0, dstFrame);
        if (dstFrame != Bytes{2} || !q.frames.empty())
            throw E_FAIL;
        dstFrame.clear();
        for (int t = 0; t < 100; t++)
        {
            Bytes packet{BYTE(t)};
            q.push(t, packet, 50);
        }
        if (q.frames.size() != 20)
            throw E_FAIL;
        q.pull(129, 50, dstFrame);
        if (!dstFrame.empty())
            throw E_FAIL;
        q.pull(142, 50, dstFrame);
        if (dstFrame != Bytes{92})
            throw E_FAIL;
        q.pull(150, 0, dstFrame);
        if (dstFrame != Bytes{99})
            throw E_FAIL;
        AudioTiming timing;
        if (timing.estimate(1000, 9900000, 480) != 20)
            throw E_FAIL;
        AudioDelay delay;
        vector<UINT32> audio(8000);
        audio[0] = 0x55aa1234;
        delay.process(reinterpret_cast<BYTE *>(audio.data()), 8000, 150, false);
        if (audio[7200] != 0x55aa1234 || audio[0] != 0)
            throw E_FAIL;
        audio.assign(8000, 0);
        audio[0] = 12345;
        delay.process(reinterpret_cast<BYTE *>(audio.data()), 1, 10, false);
        delay.reset();
        delay.process(reinterpret_cast<BYTE *>(audio.data()), 8000, 10, true);
        if (any_of(audio.begin(), audio.end(), [](auto n) { return n != 0; }))
            throw E_FAIL;
        for (int step = 0; step < 1000; ++step)
        {
            Bytes one{1};
            int hold = (step % 2) ? 0 : 200;
            q.push(step, one, hold);
            q.pull(step, hold, dstFrame);
            if (!hold && !q.frames.empty())
                throw E_FAIL;
        }
        log << "Mute clears delayed PCM and repeated mode switching OK" << endl;
        log << "Newest frame, bounded queue, QPC audio estimate, 150 ms stereo delay OK" << endl;
    }
    PlaybackGain g;
    short samples[] = {-32768, 32767}, result[2] = {};
    auto apply = [&](int v, bool mute = false) {
        return g.apply(reinterpret_cast<BYTE *>(result), reinterpret_cast<const BYTE *>(samples), 1, v, mute);
    };
    for (int i = 0; i < 240; i++)
        apply(100);
    if (result[0] != -32768 || result[1] != 32767)
        throw E_FAIL;
    for (int i = 0; i < 240; i++)
        apply(50);
    if (result[0] != -16384 || result[1] != 16383 || apply(50, true) || apply(0))
        throw E_FAIL;
    log << "Stereo gain 0/50/100 and mute OK" << endl;
    wchar_t temp[MAX_PATH], file[MAX_PATH];
    if (!GetTempPath(MAX_PATH, temp) || !GetTempFileName(temp, L"vlt", 0, file))
        throw E_FAIL;
    prefs = file;
    if (loadCaptureMode() != 0)
        throw E_FAIL;
    for (int i = 0; i < int(size(modes)); ++i)
    {
        if (!selectCaptureMode(i))
            throw E_FAIL;
        mode = -1;
        readVolume();
        if (mode != i)
            throw E_FAIL;
    }
    if (!WritePrivateProfileString(L"Video", L"CaptureMode", L"invalid", prefs.c_str()) || loadCaptureMode() != 0)
        throw E_FAIL;
    if (!selectCaptureMode(2))
        throw E_FAIL;
    log << "Capture persistence: all 6 formats, missing and invalid fallback OK" << endl;
    stream.synced = true;
    stream.offset = -70;
    enhancement = clarityMode;
    clarityStrength = 50;
    setVolume(47);
    click(5);
    stream.synced = false;
    stream.offset = 0;
    stream.volume = 1;
    clarityStrength = 75;
    enhancement = 0;
    stream.mute = false;
    readVolume();
    bool saved = stream.volume == 47 && stream.mute && mode == 2;
    mode = 0;
    prefs.clear();
    DeleteFile(file);
    if (!stream.synced || stream.offset != -70 || stream.hold() != 70)
        throw E_FAIL;
    stream.offset = 0;
    stream.synced = false;
    if (enhancement != clarityMode || clarityStrength != 50)
        throw E_FAIL;
    clarityStrength = 75;
    enhancement = 0;
    if (!saved)
        throw E_FAIL;
    click(5);
    if (stream.volume != 47 || stream.mute)
        throw E_FAIL;
    log << "Volume/mute save, restore and unmute OK" << endl;
    for (auto dims : {pair{844, 600}, pair{1184, 700}, pair{1600, 900}})
    {
        width = dims.first;
        height = dims.second;
        auto track = slider();
        for (int v : {0, 50, 100})
        {
            auto point = MAKELPARAM(track.left + px(52) + MulDiv(v, px(132), 100), track.top + px(12));
            if (!onSlider(point))
                throw E_FAIL;
            dragVolume(point);
            if (stream.volume != v)
                throw E_FAIL;
        }
        for (int i = 0; i < 14; i++)
        {
            auto a = button(i), view = preview(), bar = slider();
            RECT intersection{};
            if (IntersectRect(&intersection, &a, &bar) || a.bottom > px(height) ||
                IntersectRect(&intersection, &a, &view))
                throw E_FAIL;
            for (int j = 0; j < i; j++)
            {
                auto b = button(j);
                if (IntersectRect(&intersection, &a, &b))
                    throw E_FAIL;
            }
        }
        HDC dc = GetDC(win);
        HDC mem = CreateCompatibleDC(dc);
        auto bmp = CreateCompatibleBitmap(dc, px(width), px(height));
        auto old = SelectObject(mem, bmp);
        paint(mem);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        ReleaseDC(win, dc);
    }
    log << "Layout and offscreen painting OK" << endl;
    for (int i = 0; i < (int)size(modes); i++)
    {
        mode = i;
        Mode m = modes[i];
        connectDevice(true);
        tick();
        if (!visible || shown != 1)
            throw E_FAIL;
        auto b = testPattern(m, 1);
        ComPtr<IMFSample> s;
        ComPtr<IMFMediaBuffer> buffer;
        check(MFCreateSample(&s));
        check(MFCreateMemoryBuffer((DWORD)b.size(), &buffer));
        BYTE *data;
        check(buffer->Lock(&data, nullptr, nullptr));
        memcpy(data, b.data(), b.size());
        buffer->Unlock();
        check(buffer->SetCurrentLength((DWORD)b.size()));
        check(s->AddBuffer(buffer.Get()));
        if (unpack(s.Get(), m, m.w) != b)
            throw E_FAIL;
        renderer->draw(screen, m, b);
        if (i == 0)
        {
            RECT before{}, after{}, child{}, client{};
            GetWindowRect(win, &before);
            SendMessage(win, WM_KEYDOWN, VK_F11, 0);
            GetClientRect(win, &client);
            GetClientRect(screen, &child);
            if (!fullscreen || !EqualRect(&child, &client))
                throw E_FAIL;
            renderer->draw(screen, m, b);
            for (int n = 1; n <= qualityCount; ++n)
            {
                SendMessage(win, WM_KEYDOWN, 'Q', 0);
                if (enhancement != n % qualityCount)
                    throw E_FAIL;
                renderer->draw(screen, m, b);
                if (n >= 5 && n <= 7)
                {
                    log << "CNN mode " << n << " hr " << hex << renderer->anime.failure << dec << endl;
                    if (FAILED(renderer->anime.failure))
                        throw renderer->anime.failure;
                }
                if (n == 1 && renderer->nvidia)
                {
                    SendMessage(win, WM_KEYDOWN, 'V', 0);
                    renderer->draw(screen, m, b);
                    log << "Live driver probe: " << renderer->verified << " HRESULT: " << hex << renderer->failure
                        << dec << endl;
                }
            }
            log << "Nine quality modes, hotkeys and fullscreen presentation OK" << endl;
            SendMessage(win, WM_KEYDOWN, VK_ESCAPE, 0);
            GetWindowRect(win, &after);
            if (fullscreen || !active || !EqualRect(&before, &after))
                throw E_FAIL;
            SendMessage(screen, WM_LBUTTONDBLCLK, 0, 0);
            if (!fullscreen)
                throw E_FAIL;
            SendMessage(win, WM_SYSKEYDOWN, VK_RETURN, 1 << 29);
            if (fullscreen)
                throw E_FAIL;
            renderer->draw(screen, m, b);
            for (int j = 0; j < 18; ++j)
                SendMessage(win, WM_KEYDOWN, VK_RIGHT, 0);
            if (stream.offset != 150)
                throw E_FAIL;
            for (int j = 0; j < 32; ++j)
                SendMessage(win, WM_KEYDOWN, VK_LEFT, 0);
            if (stream.offset != -150)
                throw E_FAIL;
            SendMessage(win, WM_KEYDOWN, '0', 0);
            if (stream.offset != 0)
                throw E_FAIL;
            log << "Manual offset keys, limits and reset OK" << endl;
            verifyAnime(log, m, b);
            log << "Fullscreen F11, Esc, double click, Alt+Enter, window restoration and resize OK" << endl;
        }
        if (i == 0 || i == 2)
        {
            int ow = i == 0 ? 1920 : 2560, oh = i == 0 ? 1088 : 1440;
            auto &gpu = *renderer;
            char name[512]{};
            WideCharToMultiByte(CP_UTF8, 0, gpu.adapterName.c_str(), -1, name, sizeof(name), nullptr, nullptr);
            log << "Adapter: " << name << endl;
            if (gpu.nvidia)
                try
                {
                    auto probe = b;
                    for (int row = 32; row < 400; row++)
                        for (int col = 80; col < 800; col++)
                            probe[row * m.w + col] =
                                BYTE(100 + 60 * sin(0.03 * col + 0.001 * row * col) + 30 * cos(0.07 * row));
                    auto evaluate = [&](bool on) {
                        VideoUpscaler vp;
                        vp.init(gpu.d.Get(), gpu.ctx.Get(), m, ow, oh, on);
                        for (int k = 0; k < (on ? 120 : 5); k++)
                        {
                            vp.run(gpu.ctx.Get(), m, probe);
                            Sleep(16);
                        }
                        return vp.readback(gpu.d.Get(), gpu.ctx.Get());
                    };
                    auto baseline = evaluate(false), processed = evaluate(true), restored = evaluate(false);
                    log << "Off/on/off baseline restored: " << (baseline == restored ? "yes" : "no") << endl;
                    int changed = 0, peak = 0;
                    for (size_t j = 0; j < baseline.size(); j += 4)
                    {
                        int delta = abs(int(baseline[j + 1]) - processed[j + 1]);
                        if (delta > 1)
                            changed++;
                        peak = max(peak, delta);
                    }
                    log << "VSR driver request OK " << m.w << "x" << m.h << " -> " << ow << "x" << oh
                        << ". Changed G pixels (>1): " << changed << " peak: " << peak << endl;
                }
                catch (HRESULT hr)
                {
                    log << "VSR driver error: " << hex << hr << dec << endl;
                }
        }
        log << m.w << "x" << m.h << " " << m.fps << " MF buffer + D3D11 " << (renderer->warp ? "WARP" : "hardware")
            << " OK" << endl;
        stopSession();
    }
    ComPtr<IMMDevice> output;
    check(enumerator()->GetDefaultAudioEndpoint(eRender, eConsole, &output));
    auto audio = audioClient(output.Get());
    ComPtr<IAudioRenderClient> out;
    check(audio->GetService(IID_PPV_ARGS(&out)));
    BYTE *dst;
    check(out->GetBuffer(480, &dst));
    check(out->ReleaseBuffer(480, AUDCLNT_BUFFERFLAGS_SILENT));
    check(audio->Start());
    Sleep(25);
    check(audio->Stop());
    log << "WASAPI 48kHz stereo silent playback OK" << endl;
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, LPWSTR args, int show)
{
    testing = Str(args) == L"--self-test";
    try
    {
        SetProcessDPIAware();
        dpiScale = GetDpiForSystem() / 96.f;
        Apartment apt;
        check(MFStartup(MF_VERSION));
        auto font = [](int sz, int weight) {
            return CreateFont(-px(sz), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                              L"Microsoft YaHei UI");
        };
        loadVolume();
        dockui::load();
        if (!testing && !prefs.empty())
            xbox::swapAB = GetPrivateProfileInt(L"Xbox", L"SwapAB", 0, prefs.c_str()) != 0;
        if (!testing && !prefs.empty())
            gal::keyboard.layout.load(prefs);
        normal = font(14, 400);
        bold = font(16, 700);
        title = font(23, 700);
        WNDCLASS wc{};
        wc.hInstance = h;
        wc.lpfnWndProc = proc;
        wc.lpszClassName = L"VitaLinkWindow";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
        RegisterClass(&wc);
        RECT area{};
        SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0);
        int w = min(px(1200), int(area.right - area.left)), hh = min(px(740), int(area.bottom - area.top));
        win = CreateWindow(wc.lpszClassName, L"VitaLink 0.8.1   ·   PS Vita USB",
                           WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, area.left + (area.right - area.left - w) / 2,
                           area.top + (area.bottom - area.top - hh) / 2, w, hh, nullptr, nullptr, h, nullptr);
        if (!win)
            throw E_FAIL;
        BOOL dark = TRUE;
        DwmSetWindowAttribute(win, 20, &dark, sizeof(dark));
        RECT r = preview();
        WNDCLASS videoClass{};
        videoClass.hInstance = h;
        videoClass.lpszClassName = L"VitaLinkPreview";
        videoClass.lpfnWndProc = videoProc;
        videoClass.style = CS_DBLCLKS;
        videoClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClass(&videoClass);
        screen = CreateWindow(videoClass.lpszClassName, nullptr, WS_CHILD, r.left, r.top, r.right - r.left,
                              r.bottom - r.top, win, nullptr, h, nullptr);
        if (!screen)
            throw E_FAIL;
        stream.notify = win;
        refresh();
        if (testing)
        {
            selfTest();
            connectDevice(true);
            tick();
            if (!visible) throw E_FAIL;
            media::recorder.begin(L"stop-test-close.mp4", modes[mode], false);
            for (int i = 0; i < 15; ++i)
            {
                Sleep(35);
                tick();
            }
            SendMessage(win, WM_CLOSE, 0, 0);
            if (IsWindow(win) || media::recorder.job.valid() || !media::note.starts_with(L"录像已保存"))
                throw E_FAIL;
            ofstream("selftest.log", ios::app) << "Demo stream WM_CLOSE finalized OK" << endl;
        }
        else
        {
            ShowWindow(win, show);
            UpdateWindow(win);
            SetTimer(win, 1, 10, nullptr);
            MSG msg;
            while (GetMessage(&msg, nullptr, 0, 0) > 0)
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
        DeleteObject(normal);
        DeleteObject(bold);
        DeleteObject(title);
        MFShutdown();
        return 0;
    }
    catch (HRESULT hr)
    {
        if (testing)
        {
            ofstream("selftest.log", ios::app) << "FAILED " << hex << hr << endl;
        }
        else
            MessageBox(nullptr, errorCode(hr).c_str(), L"VitaLink 启动失败", MB_ICONERROR);
        return 1;
    }
}
