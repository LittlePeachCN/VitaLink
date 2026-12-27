#pragma once
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
namespace shellui
{
constexpr int white = 245, soft = 176, black = 12;
struct Canvas
{
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> writer;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<IDWriteTextFormat> fonts[5][2];
    void init()
    {
        if (!factory)
            check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf()));
        if (!writer)
            check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                      reinterpret_cast<IUnknown **>(writer.GetAddressOf())));
        if (!target)
        {
            auto props = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
                96, 96);
            check(factory->CreateDCRenderTarget(&props, &target));
        }
        if (!brush)
            check(target->CreateSolidColorBrush(D2D1::ColorF(0u), &brush));
    }
    ID2D1Brush *ink(int g)
    {
        brush->SetColor(D2D1::ColorF(UINT32(g) * 0x010101u));
        return brush.Get();
    }
    D2D1_RECT_F bounds(RECT r)
    {
        return D2D1::RectF(float(r.left), float(r.top), float(r.right), float(r.bottom));
    }
    void fill(RECT r, int g, int radius = 0)
    {
        float a = float(px(radius));
        target->FillRoundedRectangle(D2D1::RoundedRect(bounds(r), a, a), ink(g));
    }
    void text(RECT r, const Str &s, int g = white, int style = 0, bool centered = true)
    {
        auto &f = fonts[style][centered];
        if (!f)
        {
            constexpr int sizes[] = {14, 16, 23, 27, 17};
            check(writer->CreateTextFormat(
                style == 4   ? L"Segoe MDL2 Assets"
                : style == 2 ? L"Segoe UI"
                             : L"Microsoft YaHei UI",
                nullptr, style > 0 && style < 4 ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sizes[style] * dpiScale, L"zh-CN", &f));
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            f->SetTextAlignment(centered ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
        }
        target->DrawText(s.c_str(), UINT32(s.size()), f.Get(), bounds(r), ink(g), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void key(int id, Str label, bool selected = false, bool enabled = true, int base = 27)
    {
        auto r = button(id);
        if (IsRectEmpty(&r))
            return;
        fill(r, selected ? 238 : enabled && hover == id ? 51 : base, 7);
        text(r, label, selected ? black : enabled ? white : 130);
    }
    void line(float x, float y, float u, float v, int c, float thick = 1.5f)
    {
        target->DrawLine({x * dpiScale, y * dpiScale}, {u * dpiScale, v * dpiScale}, ink(c), thick * dpiScale);
    }
    void mark(float x, float y, float unit)
    {
        auto p = [=](float a, float b) { return D2D1::Point2F((x + a * unit) * dpiScale, (y + b * unit) * dpiScale); };
        auto f = unit * dpiScale;
        auto a = p(3, 9), b = p(61, 43);
        target->DrawRoundedRectangle({{a.x, a.y, b.x, b.y}, 17 * f, 17 * f}, ink(white), 5 * f);
        ComPtr<ID2D1PathGeometry> shape;
        ComPtr<ID2D1GeometrySink> sink;
        check(factory->CreatePathGeometry(&shape));
        check(shape->Open(&sink));
        sink->BeginFigure(p(17, 16), D2D1_FIGURE_BEGIN_FILLED);
        for (auto point : {p(25, 16), p(32, 29), p(39, 16), p(47, 16), p(35, 37), p(29, 37)})
            sink->AddLine(point);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        check(sink->Close());
        target->FillGeometry(shape.Get(), ink(white));
        target->FillEllipse({p(51.5f, 26), 3.4f * f, 3.4f * f}, ink(white));
    }
    void home()
    {
        int cx = canvasWidth() / 2, y = homeY(), cy = y - 167;
        for (int j = 0; j < 22; j++)
        {
            float prev = 0;
            for (int k = 0; k <= canvasWidth(); k += 6)
            {
                float v = cy + float(sin((k - cx) * .009 + j * .077) * 34 + j * 2 - 18);
                if (k)
                    line(float(k - 6), prev, float(k), v, 32 + j / 2, .7f);
                prev = v;
            }
        }
        auto pill = [&](int w, int h, int g) { fill(box(cx - w / 2, cy - h / 2, w, h), g, h / 2); };
        pill(390, 164, 148);
        pill(386, 160, 6);
        pill(380, 154, 38);
        pill(378, 152, 22);
        fill(box(cx - 116, cy - 68, 232, 136), 56, 7);
        fill(box(cx - 115, cy - 67, 230, 134), 6, 6);
        mark(float(cx - 32), float(cy - 26), 1.f);
        for (int side : {-1, 1})
        {
            int x = cx + side * 141;
            fill(box(x - 17, cy + 10, 34, 34), 5, 17);
            fill(box(x - 14, cy + 13, 28, 28), 71, 14);
            fill(box(x - 13, cy + 14, 26, 26), 29, 13);
        }
        for (int d : {-1, 1})
        {
            fill(box(cx + 143 + d * 19, cy - 32, 17, 17), 62, 9);
            fill(box(cx + 143, cy - 32 + d * 19, 17, 17), 62, 9);
        }
        text(box(cx + 143, cy - 51, 17, 17), L"△");
        text(box(cx + 143, cy - 13, 17, 17), L"×");
        text(box(cx + 124, cy - 32, 17, 17), L"□");
        text(box(cx + 162, cy - 32, 17, 17), L"○");
        fill(box(cx - 172, cy - 31, 42, 14), 65, 3);
        fill(box(cx - 158, cy - 45, 14, 42), 65, 3);
        fill(box(cx - 134, cy + 51, 10, 10), 221, 5);
        fill(box(cx - 132, cy + 53, 6, 6), 26, 3);
        text(box(0, y - 76, 2 * cx, 39),
             reconnect::session.waiting() ? L"等待重新连接"
             : active                     ? L"正在接收画面"
                                          : L"连接你的 PS Vita",
             white, 3);
        text(box(12, y - 37, 2 * cx - 24, 28), active ? message : L"使用 USB 数据线连接掌机与电脑", soft);
        key(3, active ? L"取消连接" : L"连接设备", true);
        key(17, L"采集规格   " + modeName(mode) + L"   ›");
        key(6, L"测试画面", false, true, black);
        key(19, L"安装帮助", false, true, black);
    }
#include "panelpaint.h"
    void drawer()
    {
        if (pane == Pane::none)
            return;
        int x = width - 294;
        fill(box(width - 312, 58, 312, height - 114), 19);
        fill(box(width - 312, 58, 1, height - 114), 49);
        bool device = pane == Pane::device;
        const wchar_t *titles[] = {L"",           L"设备",         L"画质设置",
                                   L"控制",       L"GAL 键盘映射", L"掌机管理",
                                   L"音频与延迟", L"设置",         L"快捷键",
                                   L"连接诊断",   L"关于",         choosingAudio ? L"选择音频输入" : L"选择视频设备"};
        text(box(x, 70, 210, 32), titles[int(pane)], white, 1, false);
        key(18, L"×", false, true, 19);
        if (pane != Pane::device && pane != Pane::quality)
        {
            details(x);
            return;
        }
        if (device)
        {
            key(0, vid < 0 ? L"选择视频设备" : L"视频   " + videoList[vid].name + L"  ▾", false, !active);
            key(2, aud < 0 ? L"音频   仅画面  ▾" : L"音频   " + audioList[aud].name + L"  ▾", false, !active);
            text(box(x, 191, 276, 28), L"采集规格", soft, 0, false);
            static_assert(size(modes) == 6);
            for (int i = 0; i < 6; i++)
                key(20 + i, modeName(i) + (i == mode ? L"    ✓" : L""), i == mode, !active, 19);
            text(box(x, 414, 276, 27), active ? L"断开投屏后可更改规格" : L"选择后自动保存，下次启动沿用", soft);
            auto info = inputlink::link.read();
            key(10, !inputlink::link.enabled()
                        ? Str(L"连接掌机输入通道")
                        : L"输入通道   " +
                              (info.online && GetTickCount64() < info.showUntil ? info.shortResult : info.brief));
            key(4, L"刷新设备", false, !active);
            key(26, active ? L"断开连接" : L"连接设备", true);
        }
        else
        {
            int group = qualityGroup();
            const wchar_t *names[] = {L"标准画质", L"清晰缩放", L"GPU 锐化", L"Anime4K", L"RTX VSR", L"整数缩放"};
            for (int i = 0; i < 6; i++)
                key(27 + i, names[i], i == group, true, 19);
            if (group == 3)
                for (int j = 0; j < 3; j++)
                    key(33 + j, animeLabels[j], enhancement == 5 + j);
            if (group == 3 || group == 1)
            {
                text(box(x, 384, 276, 26), L"增强强度", soft, 0, false);
                for (int j = 1; j <= 4; j++)
                    key(35 + j, to_wstring(25 * j) + L"%", (group == 1 ? clarityStrength : animeStrength) == 25 * j);
            }
            if (group == 4)
                key(41, L"检测 RTX VSR 效果", false, visible);
            bool split = group == 1 ? clarityCompare : group == 3 ? animeCompare : enhancement == 2 || enhancement == 4;
            key(40, split ? L"左右对比    已开启" : L"左右对比    已关闭", split);
            if (renderer)
            {
                text(box(x, 485, 276, 25), renderer->qualityStatus, soft);
                if (showStats && renderer->timer.ms >= 0)
                {
                    wchar_t buf[64];
                    swprintf_s(buf, L"GPU   %.2f ms", renderer->timer.ms);
                    text(box(x, 509, 276, 23), buf, soft);
                }
            }
        }
    }

    void draw()
    {
        target->Clear(D2D1::ColorF(0x0c0c0cu));
        fill(box(0, 57, width, 1), 42);
        fill(box(0, height - 56, width, 1), 42);
        mark(21, 13, .62f);
        text(box(71, 0, 123, 57), L"VitaLink", white, 2, false);
        auto &ctl = inputlink::link;
        auto nav = [&](int i, const wchar_t *glyph, const wchar_t *label, bool on) {
            auto r = button(i);
            if (on || hover == i)
                fill(r, on ? 46 : 33, 8);
            if (on)
                fill({r.left + px(15), r.bottom - px(2), r.right - px(15), r.bottom}, white, 1);
            RECT a = r;
            a.right = a.left + px(37);
            text(a, glyph, white, 4);
            r.left += px(33);
            r.right -= px(7);
            text(r, label, white);
        };
        nav(14, L"\uE7F8", L"设备", pane == Pane::device);
        nav(9, L"\uE91B", L"画质", pane == Pane::quality);
        nav(11, L"\uE7FC", galWait ? L"连接中" : L"控制", pane == Pane::controls || pane == Pane::keyboard);
        nav(12, L"\uE7E8", ctl.read().panel & VL_DARK ? L"已熄屏" : L"掌机", pane == Pane::dock);
        if (active)
            key(108, reconnect::session.waiting() ? L"取消重连" : demo ? L"退出测试" : L"断开连接");
        key(7, stream.synced ? L"音画同步  ›" : L"低延迟  ›", pane == Pane::audio, true, black);
        auto gear = button(42);
        if (hover == 42 || pane == Pane::settings)
            fill(gear, 46, 8);
        text(gear, L"\uE713", white, 4);
        if (!visible)
            home();
        drawer();
        auto age = GetTickCount64() - paneOpened;
        if (animatePanels && pane != Pane::none && age < 150)
        {
            auto c = D2D1::ColorF(0x131313u, 0.65f * (1 - float(age) / 150.f));
            brush->SetColor(c);
            target->FillRectangle(bounds(box(width - 312, 58, 312, height - 114)), brush.Get());
        }
        int y = height - 46;
        if (media::until)
            text(box(16, y, width - 550, 36), media::note, white, 0, false);
        else if (!active)
            text(box(20, y, width - 560, 36), message, soft, 0, false);
        else
        {
            auto m = modes[mode];
            key(1,
                (demo                           ? Str(L"测试画面")
                 : reconnect::session.waiting() ? Str(L"重连中")
                                                : Str(L"USB 投屏")) +
                    L"    " + to_wstring(m.w) + L" × " + to_wstring(m.h) +
                    (showStats ? L"   " + to_wstring(fps) + L" FPS  ›" : Str(L"  ›")),
                false, true, black);
            Str info = !errAudio.empty() ? errAudio
                       : demo            ? L"无音频"
                       : aud < 0         ? L"仅画面"
                       : stream.mute     ? L"已静音"
                                         : L"立体声";
            if (stream.offset != 0)
                info += L"  " + to_wstring(stream.offset.load()) + L" ms";
            if (renderer && width > 1000)
                info += L"     " + renderer->qualityStatus;
            text(box(244, y, width - 784, 36), info, soft, 0, false);
        }
        auto glyph = [&](int id, const wchar_t *s) {
            auto r = button(id);
            if (hover == id)
                fill(r, 43, 7);
            text(r, s, white, 4);
        };
        glyph(5, stream.mute ? L"\uE74F" : L"\uE995");
        auto r = slider();
        int v = stream.volume.load();
        LONG x = r.left + px(12), middle = (r.bottom + r.top) / 2, tip = x + MulDiv(v, px(172), 100);
        fill({x, middle - px(2), x + px(172), middle + px(2)}, 67, 2);
        if (v)
            fill({x, middle - px(2), tip, middle + px(2)}, stream.mute ? 128 : 240, 2);
        int t = px(dragging ? 8 : 6);
        fill({tip - t, middle - t, tip + t, middle + t}, stream.mute ? 160 : 245, 7);
        r.left += px(188);
        text(r, to_wstring(v) + L"%");
        key(15, L"截图", false, visible, black);
        key(16, media::recorder.job.valid() ? media::caption() : L"○  录制", media::recorder.running, visible, black);
        glyph(13, L"\uE838");
        glyph(8, L"\uE740");
    }
    void paintTo(HDC dc, RECT region = {})
    {
        init();
        if (IsRectEmpty(&region))
            region = box(0, 0, width, height);
        RECT area = {0, 0, region.right - region.left, region.bottom - region.top};
        check(target->BindDC(dc, &area));
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        target->BeginDraw();
        target->SetTransform(D2D1::Matrix3x2F::Translation(-float(region.left), -float(region.top)));
        try
        {
            draw();
        }
        catch (...)
        {
            target->EndDraw();
            throw;
        }
        check(target->EndDraw());
    }
};
inline Canvas canvas;
} // namespace shellui
void paint(HDC dc)
{
    if (fullscreen || !width || !height)
        return;
    try
    {
        shellui::canvas.paintTo(dc);
    }
    catch (HRESULT)
    {
        shellui::canvas = {};
        shellui::canvas.paintTo(dc);
    }
}