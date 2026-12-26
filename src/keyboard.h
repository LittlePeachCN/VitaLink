#pragma once
#include <array>
namespace gal
{
struct Binding
{
    const wchar_t *label;
    UINT vk;
    uint16_t button;
};
constexpr Binding defaults[] = {
    {L"↑   上", VK_UP, 0x10},      {L"↓   下", VK_DOWN, 0x40},       {L"←   左", VK_LEFT, 0x80},
    {L"→   右", VK_RIGHT, 0x20},   {L"○   主键", VK_RETURN, 0x2000}, {L"○   备用 1", VK_SPACE, 0x2000},
    {L"○   备用 2", 'Z', 0x2000},  {L"×   主键", VK_BACK, 0x4000},   {L"×   备用", 'X', 0x4000},
    {L"□   方块", 'A', 0x8000},    {L"△   三角", 'S', 0x1000},       {L"L   左肩", VK_PRIOR, 0x100},
    {L"R   右肩", VK_NEXT, 0x200}, {L"SELECT", VK_TAB, 1},           {L"START", VK_F1, 8}};
struct Layout
{
    array<UINT, size(defaults)> codes{};
    bool swapOX = false;
    Layout()
    {
        for (size_t i = 0; i < codes.size(); ++i)
            codes[i] = defaults[i].vk;
    }
    static bool allowed(UINT k)
    {
        if (k == 'M' || k == 'Q' || k == 'V' || k == 'C' || k == '0')
            return false;
        return (k >= 'A' && k <= 'Z') || (k >= '1' && k <= '9') || (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) ||
               (k >= VK_PRIOR && k <= VK_DOWN) || k == VK_SPACE || k == VK_BACK || k == VK_TAB || k == VK_RETURN ||
               k == VK_INSERT || k == VK_DELETE || k == VK_F1 || k == VK_F2 || k == VK_F4 || k == VK_F6 || k == VK_F7 ||
               k == VK_F12;
    }
    bool assign(size_t i, UINT key)
    {
        if (i >= codes.size() || !allowed(key))
            return false;
        for (auto &code : codes)
            if (code == key)
            {
                swap(code, codes[i]);
                return true;
            }
        codes[i] = key;
        return true;
    }
    uint16_t map(UINT key) const
    {
        for (size_t i = 0; i < codes.size(); ++i)
            if (key == codes[i])
            {
                auto b = defaults[i].button;
                return swapOX && (b & 0x6000) ? uint16_t(b ^ 0x6000) : b;
            }
        return 0;
    }
    void load(const Str &path)
    {
        Layout parsed;
        for (size_t i = 0; i < codes.size(); ++i)
        {
            UINT k = GetPrivateProfileInt(L"Keyboard", to_wstring(i).c_str(), defaults[i].vk, path.c_str());
            if (!allowed(k) || find(parsed.codes.begin(), parsed.codes.begin() + i, k) != parsed.codes.begin() + i)
                return;
            parsed.codes[i] = k;
        }
        parsed.swapOX = GetPrivateProfileInt(L"Keyboard", L"SwapOX", 0, path.c_str()) != 0;
        *this = parsed;
    }
    void save(const Str &path) const
    {
        if (path.empty())
            return;
        for (size_t i = 0; i < codes.size(); ++i)
            WritePrivateProfileString(L"Keyboard", to_wstring(i).c_str(), to_wstring(codes[i]).c_str(), path.c_str());
        WritePrivateProfileString(L"Keyboard", L"SwapOX", swapOX ? L"1" : L"0", path.c_str());
    }
};
struct Keyboard
{
    Layout layout;
    bool pressed[256]{};
    void clear()
    {
        fill(begin(pressed), end(pressed), false);
    }
    uint16_t state() const
    {
        uint16_t result = 0;
        for (auto k : layout.codes)
            if (pressed[k])
                result |= layout.map(k);
        if ((result & 0x50) == 0x50)
            result &= ~0x50;
        if ((result & 0xa0) == 0xa0)
            result &= ~0xa0;
        return result;
    }
    bool event(UINT key, bool down, bool repeat)
    {
        if (key > 255 || !layout.map(key))
            return false;
        if (!repeat)
            pressed[key] = down;
        return true;
    }
};
inline Keyboard keyboard;
void release()
{
    keyboard.clear();
    inputlink::link.neutral();
}
Str name(UINT key)
{
    if (key == VK_PRIOR)
        return L"Page Up";
    if (key == VK_NEXT)
        return L"Page Down";
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
        return L"Num " + to_wstring(key - VK_NUMPAD0);
    wchar_t buf[64]{};
    auto scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
    if ((key >= VK_END && key <= VK_DOWN) || key == VK_DELETE || key == VK_INSERT)
        scan |= 0x100;
    if (GetKeyNameTextW(LONG(scan << 16), buf, 64))
        return buf;
    return to_wstring(key);
}
inline Layout draft;
inline int capture = -1;
inline WNDPROC original = nullptr;
void display(HWND dlg, int index)
{
    auto list = GetDlgItem(dlg, 1001);
    SendMessage(list, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < draft.codes.size(); ++i)
    {
        Str row = defaults[i].label;
        if (draft.swapOX && (row[0] == L'○' || row[0] == L'×'))
            row[0] = row[0] == L'○' ? L'×' : L'○';
        row += L"\t" + name(draft.codes[i]);
        SendMessage(list, LB_ADDSTRING, 0, (LPARAM)row.c_str());
    }
    SendMessage(list, LB_SETCURSEL, index, 0);
}
LRESULT CALLBACK keyProc(HWND list, UINT msg, WPARAM key, LPARAM lp)
{
    auto dlg = GetParent(list);
    if (capture >= 0)
    {
        if (msg == WM_GETDLGCODE)
            return DLGC_WANTALLKEYS;
        if (msg == WM_KILLFOCUS)
        {
            capture = -1;
            SetDlgItemText(dlg, 1005, L"已取消本次改键");
        }
        if (msg == WM_KEYDOWN)
        {
            if (lp & (1 << 30))
                return 0;
            if (key == VK_ESCAPE)
            {
                capture = -1;
                SetDlgItemText(dlg, 1005, L"已取消本次改键");
                return 0;
            }
            if (!draft.assign(capture, UINT(key)))
            {
                SetDlgItemText(dlg, 1005, L"此键保留或不支持，请换一个键。Esc 取消。");
                return 0;
            }
            int idx = capture;
            capture = -1;
            display(dlg, idx);
            SetDlgItemText(dlg, 1005, L"已修改，点击保存后生效。");
            return 0;
        }
    }
    return CallWindowProcW(original, list, msg, key, lp);
}
INT_PTR CALLBACK settings(HWND dlg, UINT msg, WPARAM wp, LPARAM)
{
    if (msg == WM_INITDIALOG)
    {
        draft = keyboard.layout;
        capture = -1;
        auto list = GetDlgItem(dlg, 1001);
        int tab = 126;
        SendMessage(list, LB_SETTABSTOPS, 1, (LPARAM)&tab);
        original = (WNDPROC)SetWindowLongPtr(list, GWLP_WNDPROC, (LONG_PTR)keyProc);
        display(dlg, 0);
        return TRUE;
    }
    if (msg == WM_CLOSE)
    {
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    int id = LOWORD(wp);
    int idx = int(SendDlgItemMessage(dlg, 1001, LB_GETCURSEL, 0, 0));
    if (id == 1002 || (id == 1001 && HIWORD(wp) == LBN_DBLCLK))
    {
        if (idx < 0)
            return TRUE;
        capture = idx;
        SetFocus(GetDlgItem(dlg, 1001));
        SetDlgItemText(dlg, 1005, L"请按一个新按键，Esc 取消。重复键位将自动互换。");
        return TRUE;
    }
    if (id == 1003 || id == 1004)
    {
        if (id == 1003)
            draft.swapOX = !draft.swapOX;
        else
            draft = Layout{};
        display(dlg, max(0, idx));
        SetDlgItemText(dlg, 1005, L"点击保存后生效。");
        return TRUE;
    }
    if (id == IDOK || id == IDCANCEL)
    {
        if (id == IDOK)
            keyboard.layout = draft;
        EndDialog(dlg, id);
        return TRUE;
    }
    return FALSE;
}
} // namespace gal
