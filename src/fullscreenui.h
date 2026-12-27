#pragma once
// Dedicated sibling windows intercept UI hits before they reach the Vita touch surface.
RECT chromeRect(int part)
{
    if (part == 0)
        return box(0, 0, width, 58);
    if (part == 1)
        return box(0, height - 56, width, 56);
    return box(width - 312, 58, 312, height - 114);
}
void arrangeChrome()
{
    for (int i = 0; i < 3; i++)
    {
        if (!chrome[i])
            continue;
        RECT r = chromeRect(i);
        bool show = fullscreen && barVisible && (i != 2 || pane != Pane::none);
        if (show)
            SetWindowPos(chrome[i], HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
        else
            ShowWindow(chrome[i], SW_HIDE);
    }
}
void resetChrome()
{
    barUntil = 0;
    barVisible = false;
    pane = Pane::none;
    gal::capture = -1;
    hot::hide();
    hot::capture=-1;
    hover = -1;
    arrangeChrome();
}
void revealChrome(ULONGLONG now)
{
    if (!fullscreen || xbox::drag)
        return;
    barUntil = now + 2500;
    if (barVisible)
        return;
    barVisible = true;
    arrangeChrome();
    invalidate();
}
void updateChrome(ULONGLONG now, POINT mouse, bool focused)
{
    if (!fullscreen || !barVisible)
        return;
    if (focused)
    {
        for (int i = 0; i < 3; ++i)
        {
            if (i == 2 && pane == Pane::none)
                continue;
            RECT r = chromeRect(i);
            if (PtInRect(&r, mouse))
            {
                barUntil = now + 2500;
                return;
            }
        }
        if (dragging || pane != Pane::none || now < barUntil)
            return;
    }
    resetChrome();
}
LRESULT CALLBACK chromeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg == WM_PAINT)
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        int part = hwnd == chrome[0] ? 0 : hwnd == chrome[1] ? 1 : 2;
        auto r = chromeRect(part);
        try
        {
            shellui::canvas.paintTo(dc, r);
        }
        catch (HRESULT)
        {
            shellui::canvas = {};
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP)
    {
        POINT p{short(LOWORD(lp)), short(HIWORD(lp))};
        MapWindowPoints(hwnd, win, &p, 1);
        if (msg == WM_LBUTTONDOWN)
            SetFocus(win);
        if (msg == WM_MOUSEMOVE)
        {
            TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tracking);
        }
        return SendMessage(win, msg, wp, MAKELPARAM(p.x, p.y));
    }
    if (msg == WM_MOUSELEAVE)
        return SendMessage(win, msg, wp, lp);
    return DefWindowProc(hwnd, msg, wp, lp);
}
void initChrome(HINSTANCE h)
{
    WNDCLASS wc{};
    wc.hInstance = h;
    wc.lpfnWndProc = chromeProc;
    wc.lpszClassName = L"VitaLinkControls";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClass(&wc))
        throw E_FAIL;
    for (auto &child : chrome)
    {
        child =
            CreateWindow(wc.lpszClassName, nullptr, WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 0, 0, win, nullptr, h, nullptr);
        if (!child)
            throw E_FAIL;
    }
}