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
        return (k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || (k >= VK_NUMPAD0 && k <= VK_DIVIDE) ||
               (k >= VK_PRIOR && k <= VK_DOWN) || k == VK_SPACE || k == VK_BACK || k == VK_TAB || k == VK_RETURN ||
               k == VK_INSERT || k == VK_DELETE || k == VK_SHIFT || (k >= VK_F1 && k <= VK_F12 && k != VK_F8) ||
               (k >= VK_OEM_1 && k <= VK_OEM_3) || (k >= VK_OEM_4 && k <= VK_OEM_8) || k == VK_OEM_102;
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
    if (key == VK_DIVIDE)
        return L"Num /";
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
} // namespace gal
