#pragma once
namespace hot
{
enum Action
{
    Shot,
    Record,
    Folder,
    Full,
    AltFull,
    Connect,
    Refresh,
    Mute,
    Louder,
    Quieter,
    Earlier,
    Later,
    Reset,
    Quality,
    Compare,
    Probe,
    Keyboard,
    Bindings,
    Swap,
    Pad,
    Touch,
    Home,
    Dark,
    Awake,
    Count
};
constexpr UINT ctrl = 256, shift = 512, alt = 1024;
struct Item
{
    const wchar_t *label;
    UINT code;
    int button;
};
constexpr Item items[] = {{L"截图", ctrl + 'S', 15},
                          {L"录制", ctrl + 'R', 16},
                          {L"保存目录", ctrl + 'O', 13},
                          {L"全屏", VK_F11, 8},
                          {L"全屏备用", alt + VK_RETURN, -1},
                          {L"连接 / 断开", VK_RETURN, 3},
                          {L"刷新设备", VK_F5, 4},
                          {L"静音", 'M', 5},
                          {L"增大音量", VK_UP, -1},
                          {L"减小音量", VK_DOWN, -1},
                          {L"偏移 −10 ms", VK_LEFT, 78},
                          {L"偏移 +10 ms", VK_RIGHT, 79},
                          {L"偏移归零", '0', 80},
                          {L"切换画质", 'Q', 9},
                          {L"左右对比", 'C', 40},
                          {L"检测 VSR", 'V', 41},
                          {L"GAL 键盘", VK_F8, 45},
                          {L"键盘映射", VK_F9, 46},
                          {L"互换 ○ / ×", VK_F3, 47},
                          {L"Xbox 手柄", ctrl + 'G', 43},
                          {L"鼠标触屏", ctrl + 'T', 48},
                          {L"PS 键", VK_HOME, 68},
                          {L"熄屏 / 亮屏", ctrl + 'D', 70},
                          {L"防休眠", ctrl + 'P', 71}};
static_assert(size(items) == Count);
using Map = array<UINT, Count>;
constexpr Map defaults()
{
    Map a{};
    for (int i = 0; i < Count; i++)
        a[i] = items[i].code;
    return a;
}
inline Map codes = defaults();
inline int page = 0, capture = -1;
inline UINT psKey = 0;
inline UINT modifiers()
{
    return ((GetKeyState(VK_CONTROL) & 0x8000) ? ctrl : 0u) | ((GetKeyState(VK_SHIFT) & 0x8000) ? shift : 0u) |
           ((GetKeyState(VK_MENU) & 0x8000) ? alt : 0u);
}
inline int findKey(UINT code)
{
    if (code)
        for (int i = 0; i < Count; i++)
            if (codes[i] == code)
                return i;
    return -1;
}
inline bool valid(UINT code)
{
    UINT k = code & 255;
    return code == 0 ||
           (code < 2048 && k != VK_SHIFT && (gal::Layout::allowed(k) || k == VK_F8 || (k >= VK_F13 && k <= VK_F24)) &&
            !((code & alt) && (k == VK_F4 || k == VK_TAB || k == VK_SPACE)) &&
            !((code & alt) && (code & ctrl) && k == VK_DELETE));
}
inline Str label(UINT c)
{
    if (!c)
        return L"未绑定";
    Str s;
    if (c & ctrl)
        s += L"Ctrl+";
    if (c & alt)
        s += L"Alt+";
    if (c & shift)
        s += L"Shift+";
    return s + gal::name(c & 255);
}
inline bool blocked(UINT k)
{
    return inputlink::link.keyboard() &&
           (gal::keyboard.layout.map(k) || k == VK_RETURN || (k >= VK_LEFT && k <= VK_DOWN));
}
inline Str effective(int i)
{
    UINT c = codes[i];
    if (c && c < 256 && blocked(c))
        return findKey(c | ctrl) < 0 ? label(c | ctrl) : Str(L"游戏键位占用");
    return label(c);
}
constexpr int volumeSlider = -2;
inline Str hint(int id)
{
    if (id == volumeSlider)
        return L"音量 +   " + effective(Louder) + L"    −   " + effective(Quieter);
    if (id < 0)
        return {};
    if (id == 87)
        id = 13;
    if (id == 18)
        return L"关闭面板   Esc";
    if (id == 26 || id == 108)
        id = 3;
    for (int i = 0; i < Count; i++)
        if (items[i].button == id)
        {
            Str key = effective(i);
            if (i == Full && codes[AltFull])
                key = codes[Full] ? key + L" / " + effective(AltFull) : effective(AltFull);
            return Str(items[i].label) + L"    " + key;
        }
    return {};
}
inline bool save(const Str &path)
{
    Str value;
    for (UINT c : codes)
        value += to_wstring(c) + L",";
    return !path.empty() && WritePrivateProfileString(L"Shortcuts", L"Bindings", value.c_str(), path.c_str());
}
inline void load(const Str &path)
{
    codes = defaults();
    if (path.empty())
        return;
    wchar_t buf[256]{};
    GetPrivateProfileString(L"Shortcuts", L"Bindings", L"", buf, size(buf), path.c_str());
    Map a{};
    wchar_t *p = buf;
    for (int i = 0; i < Count; i++)
    {
        wchar_t *end = nullptr;
        UINT c = wcstoul(p, &end, 10);
        if (end == p || *end != L',' || !valid(c) || (c && find(a.begin(), a.begin() + i, c) != a.begin() + i))
            return;
        a[i] = c;
        p = end + 1;
    }
    if (!*p)
        codes = a;
}
inline HWND popup = nullptr;
inline void hide()
{
    if (popup)
        ShowWindow(popup, SW_HIDE);
}
inline void tooltip(int id, RECT r)
{
    hide();
    Str msg = hint(id);
    if (msg.empty() || !win)
        return;
    if (!popup)
    {
        popup = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW, L"STATIC", L"",
                                WS_POPUP | SS_CENTER | SS_CENTERIMAGE, 0, 0, 0, 0, win, nullptr,
                                GetModuleHandle(nullptr), nullptr);
        if (!popup)
            return;
        SetLayeredWindowAttributes(popup, 0, 242, LWA_ALPHA);
    }
    SendMessage(popup, WM_SETFONT, WPARAM(normal), FALSE);
    SetWindowText(popup, msg.c_str());
    HDC dc = GetDC(popup);
    auto old = SelectObject(dc, normal);
    SIZE sz{};
    GetTextExtentPoint32W(dc, msg.c_str(), int(msg.size()), &sz);
    SelectObject(dc, old);
    ReleaseDC(popup, dc);
    int w = sz.cx + px(28), h = px(34);
    POINT pt{clamp(int(r.left + r.right - w) / 2, px(4), max(px(4), px(width - 4) - w)),
             r.top > px(60) ? r.top - h - px(5) : r.bottom + px(5)};
    ClientToScreen(win, &pt);
    SetWindowPos(popup, HWND_TOP, pt.x, pt.y, w, h, SWP_NOACTIVATE | (testing ? 0 : SWP_SHOWWINDOW));
}
} // namespace hot
