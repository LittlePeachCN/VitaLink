#pragma once
namespace media
{
inline future<HRESULT> shot;
inline bool requested = false;
inline Str note;
inline ULONGLONG until = 0;
inline void tell(Str text)
{
    note = move(text);
    until = GetTickCount64() + 3000;
    invalidate();
}
inline void feedback()
{
    static HWND toast = nullptr;
    static Str lastNotice;
    if (!fullscreen || !until || GetForegroundWindow() != win || IsIconic(win))
    {
        if (toast)
            DestroyWindow(toast);
        toast = nullptr;
        return;
    }
    if (toast && lastNotice == note)
        return;
    if (!toast)
    {
        RECT r;
        GetWindowRect(win, &r);
        toast = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW, L"STATIC", L"",
                                WS_POPUP | SS_CENTER | SS_CENTERIMAGE, r.left + px(20), r.top + px(20), px(340), px(40),
                                win, nullptr, GetModuleHandle(nullptr), nullptr);
        if (!toast)
            return;
        SetLayeredWindowAttributes(toast, 0, 230, LWA_ALPHA);
        SendMessage(toast, WM_SETFONT, WPARAM(normal), FALSE);
    }
    lastNotice = note;
    SetWindowText(toast, note.c_str());
    ShowWindow(toast, SW_SHOWNOACTIVATE);
}
inline void poll(bool wait = false)
{
    auto done = [wait](auto &task) {
        return task.valid() && (wait || task.wait_for(chrono::milliseconds(0)) == future_status::ready);
    };
    if (done(shot))
    {
        auto hr = shot.get();
        tell(FAILED(hr) ? L"截图失败 " + errorCode(hr) : L"截图已保存到 视频\\VitaLink");
    }
    if (done(recorder.job))
    {
        auto hr = recorder.job.get();
        tell(FAILED(hr)      ? L"录制失败 " + errorCode(hr)
             : hr == S_FALSE ? L"编码过慢，已提前保存录像"
                             : L"录像已保存到 视频\\VitaLink");
    }
    if (until && GetTickCount64() >= until)
    {
        until = 0;
        invalidate();
    }
    feedback();
}
inline void end()
{
    requested = false;
    recorder.stop();
}
inline void take(Mode m, const Bytes &b)
{
    if (!requested || b.empty())
        return;
    requested = false;
    try
    {
        shot = async(launch::async, [m, b]() -> HRESULT {
            try
            {
                Apartment apt;
                png(reserve(L".png"), m, b);
                return S_OK;
            }
            catch (HRESULT hr)
            {
                return hr;
            }
            catch (...)
            {
                return E_FAIL;
            }
        });
    }
    catch (...)
    {
        tell(L"无法启动截图任务");
    }
}
inline Str caption()
{
    if (!recorder.running)
        return recorder.job.valid() ? L"正在保存…" : L"截图 / 录制 ▾";
    auto sec = (clockMs() - recorder.start) / 1000;
    wchar_t buf[48];
    swprintf_s(buf, L"● %02lld:%02lld ▾", sec / 60, sec % 60);
    return buf;
}
inline void action(int choice)
{
    try
    {
        if (choice == 3)
        {
            if (INT_PTR(ShellExecuteW(win, L"open", folder().c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
                tell(L"无法打开 视频\\VitaLink");
        }
        else if (choice == 2 && recorder.running)
        {
            recorder.stop();
            tell(L"正在保存录像…");
        }
        else if (!visible)
            tell(L"请先连接投屏或启动测试画面");
        else if (choice == 1 && !shot.valid())
            requested = true;
        else if (choice == 2 && !recorder.job.valid())
        {
            bool audio = !demo && aud >= 0;
            recorder.begin(reserve(L".mp4"), modes[mode], audio);
            tell(audio ? L"● 录制中 · " + audioList[aud].name : L"● 录制中 · 仅画面");
        }
    }
    catch (HRESULT hr)
    {
        tell(L"媒体操作失败 " + errorCode(hr));
    }
}
inline void menu()
{
    auto r = button(13);
    POINT p{r.right, r.top};
    ClientToScreen(win, &p);
    auto popup = CreatePopupMenu();
    AppendMenu(popup, visible ? MF_STRING : MF_GRAYED, 1, L"截图 PNG\tCtrl+S");
    AppendMenu(popup, visible || recorder.running ? MF_STRING : MF_GRAYED, 2,
               recorder.running ? L"停止录制\tCtrl+R" : L"录制 MP4\tCtrl+R");
    AppendMenu(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenu(popup, MF_STRING, 3, L"打开保存目录");
    int choice = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_BOTTOMALIGN, p.x, p.y, 0, win, nullptr);
    DestroyMenu(popup);
    if (choice)
        action(choice);
}
} // namespace media