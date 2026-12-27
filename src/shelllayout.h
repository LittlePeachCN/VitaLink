#pragma once
enum class Pane
{
    none,
    device,
    quality
};
Pane pane = Pane::none;
constexpr int controlCount = 42;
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
    pane = next;
    hover = -1;
    RECT r = preview();
    if (screen)
        MoveWindow(screen, r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE);
    redraw = true;
    InvalidateRect(win, nullptr, FALSE);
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
    case 7:
        return box(width - 116, 9, 100, 40);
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