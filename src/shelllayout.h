#pragma once
enum class Pane
{
    none,
    device,
    quality,
    controls,
    keyboard,
    dock,
    audio,
    settings,
    shortcuts,
    diagnostics,
    about,
    sources
};
Pane pane = Pane::none;
constexpr int controlCount = 121;
ULONGLONG paneOpened = 0, barUntil = 0;
bool barVisible = false, showRecord = true, animatePanels = true, showStats = true;
HWND chrome[3]{};
void arrangeChrome();
void invalidate();
void resetChrome();
void revealChrome(ULONGLONG);
int canvasWidth()
{
    return width - (pane == Pane::none ? 0 : 312);
}
int homeY()
{
    return height / 2 + 49;
}
RECT preview()
{
    if (fullscreen)
    {
        RECT r{};
        GetClientRect(win, &r);
        return r;
    }
    return box(0, 58, canvasWidth(), height - 114);
}
void showPane(Pane next)
{
    if (next != pane)
    {
        hot::hide();
        hot::capture = -1;
        gal::capture = -1;
        paneOpened = GetTickCount64();
    }
    pane = next;
    hover = -1;
    RECT r = preview();
    if (screen)
        MoveWindow(screen, r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE);
    redraw = true;
    if (fullscreen)
        revealChrome(GetTickCount64());
    arrangeChrome();
    invalidate();
}
int qualityGroup()
{
    constexpr int groups[] = {0, 4, 4, 2, 2, 3, 3, 3, 5, 1};
    static_assert(size(groups) == qualityCount);
    return groups[enhancement];
}
RECT slider()
{
    return box(width - 492, height - 44, 236, 32);
}
RECT panelControl(int i, int x);
RECT button(int i)
{
    int mid = canvasWidth() / 2, x = width - 294, top = width / 2 - 176, y = height - 46;
    switch (i)
    {
    case 14:
        return box(top, 9, 84, 40);
    case 9:
        return box(top + 88, 9, 84, 40);
    case 11:
        return box(top + 176, 9, 84, 40);
    case 12:
        return box(top + 264, 9, 84, 40);
    case 108:
        return active ? box(width - 245, 9, 78, 40) : RECT{};
    case 42:
        return box(width - 55, 9, 41, 40);
    case 7:
        return box(width - 163, 9, 100, 40);
    case 1:
        return active ? box(12, y, 222, 36) : RECT{};
    case 5:
        return box(width - 532, y, 40, 36);
    case 15:
        return box(width - 252, y, 64, 36);
    case 16:
        return box(width - 186, y, 94, 36);
    case 13:
        return box(width - 90, y, 38, 36);
    case 8:
        return box(width - 50, y, 38, 36);
    }
    if (!visible)
    {
        int a = homeY();
        if (i == 3)
            return box(mid - 112, a, 224, 45);
        if (!active)
        {
            if (i == 17)
                return box(mid - 128, a + 55, 256, 36);
            if (i == 6)
                return box(mid - 108, a + 101, 104, 34);
            if (i == 19)
                return box(mid + 4, a + 101, 104, 34);
        }
    }
    if (pane == Pane::none)
        return {};
    if (i == 18)
        return box(width - 50, 70, 32, 32);
    if (i >= 43)
        return panelControl(i, x);
    if (pane == Pane::device)
    {
        if (i == 0)
            return box(x, 114, 276, 34);
        if (i == 2)
            return box(x, 153, 276, 34);
        if (i >= 20 && i <= 25)
            return box(x, 222 + (i - 20) * 32, 276, 30);
        if (i == 10)
            return box(x, 444, 276, 32);
        if (i == 4)
            return box(x, 484, 100, 39);
        if (i == 26)
            return box(x + 108, 484, 168, 39);
    }
    if (pane == Pane::quality)
    {
        int g = qualityGroup();
        if (i >= 27 && i <= 32)
            return box(x, 116 + 37 * (i - 27), 276, 35);
        if (g == 3 && i >= 33 && i <= 35)
            return box(x + (i - 33) * 94, 351, 88, 32);
        if ((g == 1 || g == 3) && i >= 36 && i <= 39)
            return box(x + (i - 36) * 70, 412, 66, 30);
        if (g >= 1 && g <= 4 && i == 40)
            return box(x, 452, 276, 32);
        if (g == 4 && i == 41)
            return box(x, 352, 276, 36);
    }
    return {};
}
bool choosingAudio = false;
int sourcePage = 0;
const vector<Device> &sources()
{
    return choosingAudio ? audioList : videoList;
}
RECT panelControl(int i, int x)
{
    auto row = [=](int y, int h = 34) { return box(x, y, 276, h); };
    auto half = [=](int y, bool right) { return box(x + (right ? 142 : 0), y, 134, 34); };
    switch (pane)
    {
    case Pane::controls:
        if (i == 43)
            return row(109);
        if (i == 44)
            return row(297, 32);
        if (i == 45)
            return row(334, 32);
        if (i == 46 || i == 47)
            return half(371, i == 47);
        if (i == 48)
            return row(409, 32);
        if (i == 107 || i == 120)
            return half(446, i == 120);
        if (i == 49)
            return row(489);
        break;
    case Pane::keyboard:
        if (i >= 50 && i <= 64)
            return box(x + (i - 50) / 8 * 142, 145 + (i - 50) % 8 * 37, 134, 33);
        if (i == 65 || i == 66)
            return half(489, i == 66);
        if (i == 67)
            return box(x + 142, 404, 134, 33);
        break;
    case Pane::dock:
        if (i == 68 || i == 69)
            return half(228, i == 69);
        if (i == 70 || i == 71)
            return row(269 + 41 * (i - 70));
        if (i >= 72 && i <= 74)
            return row(382 + 35 * (i - 72), 32);
        if (i == 75)
            return row(491, 31);
        break;
    case Pane::audio:
        if (i == 76 || i == 77)
            return half(143, i == 77);
        if (i == 78 || i == 79)
            return half(289, i == 79);
        if (i == 80)
            return row(330);
        if (i == 81)
            return row(481);
        break;
    case Pane::settings:
        if (i >= 82 && i <= 90)
            return row(115 + 45 * (i - 82), 38);
        break;
    case Pane::diagnostics:
        if (i >= 91 && i <= 93)
            return row(353 + 41 * (i - 91));
        break;
    case Pane::shortcuts:
        if (i >= 109 && i <= 116)
            return row(140 + (i - 109) * 37, 33);
        if (i >= 117 && i <= 119)
            return box(x + 94 * (i - 117), 443, 88, 34);
        break;
    case Pane::sources:
        if (i >= 95 && i < 105 && sourcePage * 10 + i - 95 <= int(sources().size()))
            return row(114 + (i - 95) * 34, 31);
        if (i == 105 || i == 106)
            return half(458, i == 106);
        break;
    default:
        break;
    }
    if (i == 94 &&
        (pane == Pane::shortcuts || pane == Pane::about || pane == Pane::diagnostics || pane == Pane::sources))
        return row(500, 29);
    return {};
}