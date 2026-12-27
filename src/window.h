#include <d2d1.h>
#include <dwrite.h>
#include "gamepad.h"
#include "recovery.h"
HWND win, screen;
HFONT normal;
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
#include "shelllayout.h"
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
        resetChrome();
        fullscreen = true;
        SetWindowLongPtr(win, GWL_STYLE, (originalStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        auto m = mi.rcMonitor;
        SetWindowPos(win, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top,
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    }
    else
    {
        resetChrome();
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
    if (fullscreen && msg == WM_MOUSEMOVE && !(wp & MK_LBUTTON) && short(HIWORD(lp)) >= px(height - 9))
        revealChrome(GetTickCount64());
    if (fullscreen && msg == WM_LBUTTONDOWN && pane != Pane::none)
    {
        showPane(Pane::none);
        return 0;
    }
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
    if (msg == WM_SETCURSOR && fullscreen && !barVisible)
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
void invalidate()
{
    if (fullscreen)
    {
        if (barVisible)
            for (auto h : chrome)
                if (h)
                    InvalidateRect(h, nullptr, FALSE);
        return;
    }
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
bool onSlider(LPARAM lp)
{
    if (fullscreen && !barVisible)
        return false;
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
    setVolume(MulDiv(short(LOWORD(lp)) - r.left - px(12), 100, px(172)));
}
int preferredSource(const vector<Device> &list, const wchar_t *key, const Str &priorId)
{
    wchar_t value[4096]{};
    if (!prefs.empty())
        GetPrivateProfileString(L"Sources", key, L"", value, DWORD(size(value)), prefs.c_str());
    Str saved = value;
    if (saved == L"off")
        return -1;
    for (int i = 0; i < int(list.size()); ++i)
        if (list[i].id == (saved.empty() ? priorId : saved))
            return i;
    if (saved.empty())
        for (int i = 0; i < int(list.size()); ++i)
            if (isVita(list[i].name + list[i].id))
                return i;
    return -1;
}
void refresh()
{
    auto update = [](auto &list, int &idx, auto scan, const wchar_t *key) {
        Str previousId = idx >= 0 ? list[idx].id : L"";
        auto found = scan();
        idx = preferredSource(found, key, previousId);
        list = move(found);
    };
    try
    {
        update(videoList, vid, cameras, L"Video");
        update(audioList, aud, inputs, L"Audio");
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
    return to_wstring(m.w) + L" × " + to_wstring(m.h) + L" · " + to_wstring(m.fps) + L" FPS";
}
#include "shellpaint.h"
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
#include "panelactions.h"
#include "shellactions.h"
#include "fullscreenui.h"
void click(int i)
{
    if (shellAction(i))
        return;
    if (i == 8)
        toggleFullscreen();
    else if (i == 5)
    {
        stream.mute = !stream.mute;
        saveVolume();
        invalidate();
    }
    else if (i == 4)
    {
        if (!active)
            refresh();
    }
    else
        panelAction(i);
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
int pressedButton = -1;
int hit(LPARAM l)
{
    POINT p{short(LOWORD(l)), short(HIWORD(l))};
    if (fullscreen && !barVisible)
        return -1;
    for (int i = 0; i < controlCount; i++)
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
    case WM_DPICHANGED: {
        auto suggested = reinterpret_cast<RECT *>(lp);
        MONITORINFO monitor{sizeof(MONITORINFO)};
        if (GetMonitorInfo(MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST), &monitor))
        {
            auto a = monitor.rcWork;
            dpiScale = min({HIWORD(wp) / 96.f, (a.right - a.left - 32) / 850.f, (a.bottom - a.top - 110) / 605.f});
            shellui::canvas = {};
            RECT r = fullscreen ? monitor.rcMonitor : *suggested;
            SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            invalidate();
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetTextColor(reinterpret_cast<HDC>(wp), RGB(245, 245, 245));
        SetBkColor(reinterpret_cast<HDC>(wp), RGB(0, 0, 0));
        return reinterpret_cast<LRESULT>(GetStockObject(BLACK_BRUSH));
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
        arrangeChrome();
        redraw = true;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN:
        pressedButton = hit(lp);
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
            TRACKMOUSEEVENT track{sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&track);
            hover = i;
            invalidate();
        }
        if (i >= 0)
            SetCursor(LoadCursor(nullptr, IDC_HAND));
        return 0;
    }
    case WM_MOUSELEAVE:
        hover = -1;
        invalidate();
        return 0;
    case WM_LBUTTONUP:
        if (dragging)
        {
            dragVolume(lp);
            ReleaseCapture();
            return 0;
        }
        if (int id = hit(lp); id >= 0 && id == pressedButton)
            click(id);
        pressedButton = -1;
        return 0;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
        modalInput = false;
        break;
    case WM_KILLFOCUS:
        if (msg == WM_KILLFOCUS)
        {
            gal::capture = -1;
            pressedButton = -1;
            invalidate();
        }
        [[fallthrough]];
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
        if (wp == VK_F10 && !(lp & (1 << 29)))
            return SendMessage(hwnd, WM_KEYDOWN, wp, lp);
        releaseDevices();
        if (wp == VK_RETURN && (lp & (1 << 29)))
        {
            if (!(lp & (1 << 30)))
                toggleFullscreen();
            return 0;
        }
        break;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE && (lp & (1 << 30)))
            return 0;
        if (editorKey(UINT(wp), (lp & (1 << 30)) != 0))
            return 0;
        if (wp == VK_ESCAPE && pane != Pane::none)
        {
            showPane(Pane::none);
            return 0;
        }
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
        if (wp == VK_F8 || wp == VK_F9 || wp == VK_F3)
        {
            if (lp & (1 << 30))
                return 0;
            if (wp == VK_F8)
                galToggle();
            if (wp == VK_F9)
                galSettings();
            if (wp == VK_F3)
                swapKeys();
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
            if (qualityGroup() == 2 || qualityGroup() == 4)
            {
                click(40);
                return 0;
            }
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
            auto now = GetTickCount64();
            if (fullscreen && barVisible)
            {
                POINT p{};
                GetCursorPos(&p);
                ScreenToClient(win, &p);
                updateChrome(now, p, GetForegroundWindow() == win);
            }
            static ULONGLONG nextPaint = 0;
            if (paneOpened && now - paneOpened >= 160)
            {
                paneOpened = 0;
                invalidate();
            }
            if (paneOpened && animatePanels && now + 16 < nextPaint)
                nextPaint = now;
            if (pane != Pane::none && now >= nextPaint)
            {
                bool animating = animatePanels && now - paneOpened < 180;
                nextPaint = now + (animating ? 16 : pane == Pane::controls && link.gamepad() ? 40 : 350);
                if (animating || pane == Pane::controls || pane == Pane::dock || pane == Pane::diagnostics ||
                    pane == Pane::audio || pane == Pane::device)
                {
                    if (fullscreen)
                        InvalidateRect(chrome[2], nullptr, FALSE);
                    else
                    {
                        auto region = chromeRect(2);
                        InvalidateRect(win, &region, FALSE);
                    }
                }
            }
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
            if (xbox::poll(pane != Pane::keyboard && !modalInput && GetForegroundWindow() == win && GetFocus() == win))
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
        tick();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        if (fullscreen)
        {
            ValidateRect(hwnd, nullptr);
            return 0;
        }
        PAINTSTRUCT st;
        HDC dc = BeginPaint(hwnd, &st);
        RECT r;
        GetClientRect(hwnd, &r);
        RECT area = st.rcPaint;
        if (!IsRectEmpty(&area))
        {
            HDC mem = CreateCompatibleDC(dc);
            int w = area.right - area.left, h = area.bottom - area.top;
            auto bmp = CreateCompatibleBitmap(dc, w, h);
            auto old = SelectObject(mem, bmp);
            try
            {
                shellui::canvas.paintTo(mem, area);
                BitBlt(dc, area.left, area.top, w, h, mem, 0, 0, SRCCOPY);
            }
            catch (HRESULT)
            {
                shellui::canvas = {};
                FillRect(dc, &area, (HBRUSH)GetStockObject(BLACK_BRUSH));
            }
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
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
    vector<Device> simulated = {{L"VitaStream", L"usbA"}, {L"VitaStream", L"usbB"}};
    for (auto value : {L"usbB", L"off", L"missing"})
    {
        WritePrivateProfileString(L"Sources", L"Audio", value, prefs.c_str());
        if (preferredSource(simulated, L"Audio", L"usbA") != (Str(value) == L"usbB" ? 1 : -1))
            throw E_FAIL;
    }
    log << "Saved input, missing source and video-only preference OK" << endl;
    click(17);
    if (pane != Pane::device)
        throw E_FAIL;
    if (loadCaptureMode() != 0)
        throw E_FAIL;
    for (int i = 0; i < int(size(modes)); ++i)
    {
        click(20 + i);
        mode = -1;
        readVolume();
        if (mode != i)
            throw E_FAIL;
    }
    if (!WritePrivateProfileString(L"Video", L"CaptureMode", L"invalid", prefs.c_str()) || loadCaptureMode() != 0)
        throw E_FAIL;
    if (!selectCaptureMode(2))
        throw E_FAIL;
    click(9);
    if (pane != Pane::quality)
        throw E_FAIL;
    for (int group = 0; group < 6; ++group)
    {
        click(27 + group);
        if (qualityGroup() != group)
            throw E_FAIL;
    }
    click(30);
    click(35);
    click(37);
    if (enhancement != 7 || animeStrength != 50)
        throw E_FAIL;
    click(38);
    click(18);
    if (pane != Pane::none)
        throw E_FAIL;
    log << "Device and quality panel navigation, presets and strength OK" << endl;
    click(42);
    click(82);
    click(83);
    click(84);
    showRecord = animatePanels = showStats = true;
    loadInterface();
    click(107);
    xbox::squareRange = true;
    loadInterface();
    if (xbox::squareRange)
        throw E_FAIL;
    click(107);
    if (showRecord || animatePanels || showStats)
        throw E_FAIL;
    click(82);
    click(83);
    click(84);
    click(86);
    click(77);
    click(79);
    if (!stream.synced || stream.offset != 10)
        throw E_FAIL;
    click(80);
    click(76);
    click(18);
    if (stream.synced || stream.offset != 0)
        throw E_FAIL;
    log << "Interface preferences and audio compensation OK" << endl;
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
    float systemScale = dpiScale;
    for (float scale : {1.f, 1.25f, 1.5f, 1.75f, 2.f})
        for (auto state : {Pane::none, Pane::device, Pane::quality, Pane::controls, Pane::keyboard, Pane::dock,
                           Pane::audio, Pane::settings, Pane::diagnostics, Pane::shortcuts, Pane::about, Pane::sources})
            for (auto dims : {pair{844, 600}, pair{1184, 700}, pair{1600, 900}})
            {
                dpiScale = scale;
                pane = state;
                enhancement = 5;
                width = dims.first;
                height = dims.second;
                active = true;
                auto disconnect = button(108);
                if (hit(MAKELPARAM((disconnect.left + disconnect.right) / 2,
                                   (disconnect.top + disconnect.bottom) / 2)) != 108)
                    throw E_FAIL;
                for (int j = 0; j < 108; ++j)
                {
                    auto other = button(j);
                    RECT overlap{};
                    if (IntersectRect(&overlap, &disconnect, &other))
                        throw E_FAIL;
                }
                active = false;
                auto track = slider();
                for (int v : {0, 50, 100})
                {
                    auto point = MAKELPARAM(track.left + px(12) + MulDiv(v, px(172), 100), track.top + px(12));
                    if (!onSlider(point))
                        throw E_FAIL;
                    dragVolume(point);
                    if (stream.volume != v)
                        throw E_FAIL;
                }
                for (int i = 0; i < controlCount; i++)
                {
                    auto a = button(i), view = preview(), bar = slider();
                    RECT intersection{};
                    if (IsRectEmpty(&a))
                        continue;
                    bool homeButton = i == 3 || i == 6 || i == 17 || i == 19;
                    if (IntersectRect(&intersection, &a, &bar) || a.bottom > px(height) || a.left < 0 ||
                        a.right > px(width) || (!homeButton && IntersectRect(&intersection, &a, &view)) ||
                        hit(MAKELPARAM((a.left + a.right) / 2, (a.top + a.bottom) / 2)) != i)
                        throw E_FAIL;
                    for (int j = 0; j < i; j++)
                    {
                        auto b = button(j);
                        if (IntersectRect(&intersection, &a, &b))
                            throw E_FAIL;
                    }
                }
                if (width != 844 || (scale != 1.f && scale != 2.f))
                    continue;
                if (state == Pane::none)
                    shellui::canvas = {};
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
    enhancement = 0;
    pane = Pane::none;
    shellui::canvas = {};
    dpiScale = systemScale;
    log << "12 panel states x 3 sizes x 5 DPI scales, hit testing and offscreen painting OK" << endl;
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
            click(14);
            GetClientRect(screen, &child);
            if (pane != Pane::device || child.right != px(canvasWidth()) || selectCaptureMode(2))
                throw E_FAIL;
            SendMessage(win, WM_KEYDOWN, VK_ESCAPE, 0);
            if (pane != Pane::none || !active)
                throw E_FAIL;
            log << "Live preview resize, format lock and Escape OK" << endl;
            GetWindowRect(win, &before);
            SendMessage(win, WM_KEYDOWN, VK_F11, 0);
            GetClientRect(win, &client);
            GetClientRect(screen, &child);
            if (!fullscreen || !EqualRect(&child, &client))
                throw E_FAIL;
            renderer->draw(screen, m, b);
            testFullscreenUi(log);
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
            log << "Ten quality modes, hotkeys and fullscreen presentation OK" << endl;
            SendMessage(win, WM_KEYDOWN, VK_ESCAPE, 0);
            SendMessage(win, WM_KEYDOWN, VK_ESCAPE, 0);
            SendMessage(win, WM_KEYDOWN, VK_ESCAPE, 1 << 30);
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
        auto r = button(108);
        auto target = MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2);
        SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, target);
        SendMessage(win, WM_LBUTTONUP, 0, target);
        if (active)
            throw E_FAIL;
    }
    log << "Repeated Escape keeps session, toolbar click ends session OK" << endl;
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
        if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
            SetProcessDPIAware();
        RECT area{};
        SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0);
        dpiScale = min(
            {GetDpiForSystem() / 96.f, (area.right - area.left - 32) / 850.f, (area.bottom - area.top - 110) / 605.f});
        Apartment apt;
        check(MFStartup(MF_VERSION));
        auto font = [](int sz, int weight) {
            return CreateFont(-px(sz), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                              L"Microsoft YaHei UI");
        };
        loadVolume();
        dockui::load();
        loadInterface();
        if (!testing && !prefs.empty())
            xbox::swapAB = GetPrivateProfileInt(L"Xbox", L"SwapAB", 0, prefs.c_str()) != 0;
        if (!testing && !prefs.empty())
            gal::keyboard.layout.load(prefs);
        normal = font(14, 400);
        WNDCLASS wc{};
        wc.hInstance = h;
        wc.lpfnWndProc = proc;
        wc.lpszClassName = L"VitaLinkWindow";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hIcon = LoadIcon(h, MAKEINTRESOURCE(102));
        RegisterClass(&wc);
        int w = min(px(1200), int(area.right - area.left)), hh = min(px(740), int(area.bottom - area.top));
        win = CreateWindow(wc.lpszClassName, L"VitaLink 0.9.1   ·   PS Vita USB", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                           area.left + (area.right - area.left - w) / 2, area.top + (area.bottom - area.top - hh) / 2,
                           w, hh, nullptr, nullptr, h, nullptr);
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
        screen = CreateWindow(videoClass.lpszClassName, nullptr, WS_CHILD | WS_CLIPSIBLINGS, r.left, r.top,
                              r.right - r.left, r.bottom - r.top, win, nullptr, h, nullptr);
        if (!screen)
            throw E_FAIL;
        initChrome(h);
        stream.notify = win;
        refresh();
        if (testing)
        {
            selfTest();
            connectDevice(true);
            tick();
            if (!visible)
                throw E_FAIL;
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
        shellui::canvas = {};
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
