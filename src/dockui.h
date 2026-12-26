#pragma once
namespace dockui
{
bool awake = true;
int automatic = 1; // 0 manual, 1 during remote control, 2 during capture
int overridePanel = -1;
ULONGLONG lastFrame = 0;
bool live()
{
    return !testing && visible && active && !demo && reconnect::vita(reconnect::session.video) && lastFrame &&
           GetTickCount64() - lastFrame < 1500;
}
bool wantDark()
{
    auto &l = inputlink::link;
    bool controlling = l.keyboard() || l.pointer() || (l.gamepad() && xbox::slot >= 0);
    return awake && (overridePanel >= 0 ? overridePanel != 0 : automatic == 2 || (automatic == 1 && controlling));
}
void update()
{
    auto &l = inputlink::link;
    l.power(live() && awake ? uint8_t(VL_AWAKE | (wantDark() ? VL_DARK : 0)) : 0);
}
void end()
{
    lastFrame = 0;
    overridePanel = -1;
    inputlink::link.power(0);
}
void load()
{
    if (testing || prefs.empty())
        return;
    awake = GetPrivateProfileInt(L"Dock", L"Awake", 1, prefs.c_str()) != 0;
    automatic = clamp(int(GetPrivateProfileInt(L"Dock", L"AutoBlank", 1, prefs.c_str())), 0, 2);
}
void action(int choice)
{
    auto &l = inputlink::link;
    if (!choice)
        return;
    if (choice == 7)
    {
        l.start();
        return;
    }
    if (choice == 1 || choice == 2)
    {
        if (live())
            l.pulsePS(choice == 2);
        return;
    }
    if (choice == 3)
    {
        if (!live())
            return;
        overridePanel = wantDark() ? 0 : 1;
        if (overridePanel)
            awake = true;
    }
    else if (choice == 4)
    {
        awake = !awake;
        overridePanel = -1;
    }
    else if (choice >= 10 && choice <= 12)
    {
        automatic = choice - 10;
        overridePanel = -1;
        if (automatic)
            awake = true;
    }
    if (!prefs.empty())
    {
        WritePrivateProfileString(L"Dock", L"Awake", awake ? L"1" : L"0", prefs.c_str());
        WritePrivateProfileString(L"Dock", L"AutoBlank", to_wstring(automatic).c_str(), prefs.c_str());
    }
    if (live() && !l.enabled())
        l.start();
    update();
    invalidate();
}
Str status(const inputlink::Info &i)
{
    if (!i.online)
        return L"等待输入连接";
    if (!i.dock)
        return L"请更新 VitaLinkInput 至 v0.5.0 并重启";
    if (!live())
        return L"等待 VitaStream 实时画面";
    if (i.panel & VL_POWER_ERROR)
        return L"防休眠接口报错";
    if (i.panel & VL_PANEL_ERROR)
        return L"屏幕控制异常，请检查掌机";
    if (i.panel & VL_EXTERNAL_DARK)
        return L"屏幕已由系统或其他插件关闭";
    return Str(i.panel & VL_DARK ? L"掌机已熄屏" : L"本客户端未熄屏") +
           (i.panel & VL_AWAKE ? L" · 防休眠中" : L" · 跟随原设置");
}
void menu()
{
    auto &l = inputlink::link;
    auto i = l.read();
    auto m = CreatePopupMenu();
    AppendMenu(m, MF_GRAYED, 0, status(i).c_str());
    if (!i.psResult.empty())
        AppendMenu(m, MF_GRAYED, 0, i.psResult.c_str());
    if (!l.enabled())
        AppendMenu(m, MF_STRING, 7, L"连接掌机输入通道");
    AppendMenu(m, MF_SEPARATOR, 0, nullptr);
    UINT ok = live() && i.online && i.dock ? MF_STRING : MF_GRAYED;
    AppendMenu(m, ok, 1, L"短按 PS    Home");
    AppendMenu(m, ok, 2, L"长按 PS    1.8 秒");
    AppendMenu(m, MF_SEPARATOR, 0, nullptr);
    AppendMenu(m, ok, 3, wantDark() ? L"恢复亮屏    Ctrl+D" : L"立即熄屏    Ctrl+D");
    AppendMenu(m, MF_STRING | (awake ? MF_CHECKED : 0), 4, L"投屏时防休眠    Ctrl+P");
    AppendMenu(m, MF_SEPARATOR, 0, nullptr);
    AppendMenu(m, MF_STRING, 10, L"仅手动熄屏");
    AppendMenu(m, MF_STRING, 11, L"开启远程控制时熄屏");
    AppendMenu(m, MF_STRING, 12, L"投屏后自动熄屏");
    CheckMenuRadioItem(m, 10, 12, 10 + automatic, MF_BYCOMMAND);
    auto r = button(12);
    POINT p{r.left, r.bottom};
    ClientToScreen(win, &p);
    int choice = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, win, nullptr);
    DestroyMenu(m);
    action(choice);
}
} // namespace dockui