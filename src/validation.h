#pragma once
void verifyAnime(ofstream &log, Mode m, const Bytes &input)
{
    auto &r = *renderer;
    MoveWindow(screen, 0, 0, 2 * m.w, 2 * m.h, FALSE);
    int stride = 720 * 4;
    Bytes sheet(stride * 160 * 4), reference;
    int row = 0;
    for (int preset : {0, 5, 6, 7})
    {
        enhancement = preset;
        Bytes uncached;
        if (preset)
        {
            for (int i = 0; i < 30; ++i)
            {
                r.anime.cachedPreset = -1;
                r.draw(screen, m, input);
            }
            log << "Forced CNN preset " << preset << " GPU ms (smoothed): " << r.timer.ms << endl;
            r.snapshot = &uncached;
            r.draw(screen, m, input);
        }
        auto runs = r.anime.runs;
        for (int i = 0; i < 90; i++)
            r.draw(screen, m, input);
        Bytes pixels;
        r.snapshot = &pixels;
        r.draw(screen, m, input);
        if (pixels.size() != size_t(m.w) * m.h * 16)
            throw E_FAIL;
        if (preset && (pixels != uncached || runs != r.anime.runs))
            throw E_FAIL;
        if (!preset)
            reference = pixels;
        size_t changed = 0;
        for (int y = 0; y < 160; y++)
        {
            int start = ((y + m.h - 80) * m.w * 2 + m.w / 2 - 360) * 4;
            memcpy(sheet.data() + (row * 160 + y) * stride, pixels.data() + start, stride);
            for (int k = start; k < start + stride; k += 4)
                if (abs(int(pixels[k]) - reference[k]) > 2)
                    ++changed;
        }
        log << "2x preset " << preset << " GPU ms (smoothed): " << r.timer.ms
            << " changed card pixels (>2): " << changed << endl;
        if (preset && changed < 500)
            throw E_FAIL;
        row++;
    }
    savePng(sheet, 720, 640, L"anime-test.png");
    Bytes motion = input;
    motion[m.w * m.h / 2] ^= 255;
    auto runs = r.anime.runs;
    r.draw(screen, m, move(motion));
    r.draw(screen, m, input);
    r.draw(screen, m, {});
    if (r.anime.runs != runs + 2)
        throw E_FAIL;
    log << "CNN cache: identical outputs, one-pixel change and redraw OK" << endl;
    animeStrength = 100;
    Bytes full;
    r.snapshot = &full;
    r.draw(screen, m, {});
    SendMessage(win, WM_KEYDOWN, 'C', 0);
    Bytes splitFrame;
    r.snapshot = &splitFrame;
    r.draw(screen, m, input);
    if (!animeCompare)
        throw E_FAIL;
    for (int y = 0; y < 2 * m.h; y++)
    {
        if (memcmp(splitFrame.data() + y * m.w * 8, reference.data() + y * m.w * 8, (m.w - 5) * 4))
            throw E_FAIL;
        int right = y * m.w * 8 + (m.w + 5) * 4;
        if (memcmp(splitFrame.data() + right, full.data() + right, (m.w - 5) * 4))
            throw E_FAIL;
    }
    SendMessage(win, WM_KEYDOWN, 'C', 0);
    animeStrength = 0;
    r.snapshot = &splitFrame;
    r.draw(screen, m, input);
    if (reference != splitFrame)
        throw E_FAIL;
    animeStrength = 75;
    enhancement = clarityMode;
    Bytes detail, mild;
    clarityStrength = 25;
    r.snapshot = &mild;
    r.draw(screen, m, input);
    clarityStrength = 100;
    r.snapshot = &detail;
    r.draw(screen, m, {});
    if (detail == mild || mild == reference || detail.size() != reference.size())
        throw E_FAIL;
    SendMessage(win, WM_KEYDOWN, 'C', 0);
    r.snapshot = &splitFrame;
    r.draw(screen, m, {});
    if (!clarityCompare || splitFrame.size() != detail.size())
        throw E_FAIL;
    for (int y = 0; y < 2 * m.h; ++y)
    {
        size_t offset = size_t(y) * m.w * 8;
        size_t right = offset + (m.w + 5) * 4;
        if (memcmp(splitFrame.data() + offset, reference.data() + offset, (m.w - 5) * 4) ||
            memcmp(splitFrame.data() + right, detail.data() + right, (m.w - 5) * 4))
            throw E_FAIL;
    }
    SendMessage(win, WM_KEYDOWN, 'C', 0);
    Bytes comparison(stride * 320);
    for (int y = 0; y < 160; ++y)
    {
        int start = ((y + m.h - 80) * m.w * 2 + m.w / 2 - 360) * 4;
        memcpy(comparison.data() + y * stride, reference.data() + start, stride);
        memcpy(comparison.data() + (160 + y) * stride, detail.data() + start, stride);
    }
    savePng(comparison, 720, 320, L"clarity-test.png");
    clarityStrength = 75;
    log << "Clarity 25/100 intensity and split reference OK" << endl;
    enhancement = 0;
    log << "Left comparison and zero-strength baseline verified" << endl;
}

void testFullscreenUi(ofstream &log)
{
    auto now = GetTickCount64();
    xbox::drag = true;
    revealChrome(now);
    xbox::drag = false;
    if (barVisible)
        throw E_FAIL;
    SendMessage(screen, WM_MOUSEMOVE, 0, MAKELPARAM(px(400), px(height - 2)));
    if (!barVisible || !(GetWindowLong(chrome[0], GWL_STYLE) & WS_VISIBLE))
        throw E_FAIL;
    auto nav = button(11);
    auto point = MAKELPARAM((nav.left + nav.right) / 2, (nav.top + nav.bottom) / 2);
    SendMessage(chrome[0], WM_LBUTTONDOWN, 0, point);
    SendMessage(chrome[0], WM_LBUTTONUP, 0, point);
    if (pane != Pane::controls || !(GetWindowLong(chrome[2], GWL_STYLE) & WS_VISIBLE))
        throw E_FAIL;
    POINT mid{px(310), px(310)};
    updateChrome(barUntil + 1, mid, true);
    if (!barVisible)
        throw E_FAIL;
    SendMessage(win, WM_KEYDOWN, VK_ESCAPE, 0);
    if (!fullscreen || pane != Pane::none)
        throw E_FAIL;
    updateChrome(barUntil - 1, mid, true);
    if (!barVisible)
        throw E_FAIL;
    updateChrome(barUntil + 1, mid, true);
    if (barVisible || hit(point) != -1)
        throw E_FAIL;
    log << "Fullscreen overlay, touch drag guard, panel click, Escape and timeout OK" << endl;
}