#pragma once
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
void saveComparison(Bytes &data, UINT imageWidth, UINT imageHeight)
{
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    ComPtr<IWICStream> out;
    check(factory->CreateStream(&out));
    check(out->InitializeFromFilename(L"anime-test.png", GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> enc;
    check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc));
    check(enc->Initialize(out.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> page;
    check(enc->CreateNewFrame(&page, nullptr));
    check(page->Initialize(nullptr));
    check(page->SetSize(imageWidth, imageHeight));
    auto fmt = GUID_WICPixelFormat32bppBGRA;
    check(page->SetPixelFormat(&fmt));
    if (fmt != GUID_WICPixelFormat32bppBGRA)
        throw E_FAIL;
    check(page->WritePixels(imageHeight, imageWidth * 4, (UINT)data.size(), data.data()));
    check(page->Commit());
    check(enc->Commit());
}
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
        for (int i = 0; i < 30; i++)
            r.draw(screen, m, input);
        Bytes pixels;
        r.snapshot = &pixels;
        r.draw(screen, m, input);
        if (pixels.size() != size_t(m.w) * m.h * 16)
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
    saveComparison(sheet, 720, 640);
    SendMessage(win, WM_KEYDOWN, 'C', 0);
    Bytes splitFrame;
    r.snapshot = &splitFrame;
    r.draw(screen, m, input);
    if (!animeCompare)
        throw E_FAIL;
    for (int y = 0; y < 2 * m.h; y++)
        if (memcmp(splitFrame.data() + y * m.w * 8, reference.data() + y * m.w * 8, (m.w - 5) * 4))
            throw E_FAIL;
    SendMessage(win, WM_KEYDOWN, 'C', 0);
    animeStrength = 0;
    r.snapshot = &splitFrame;
    r.draw(screen, m, input);
    if (reference != splitFrame)
        throw E_FAIL;
    animeStrength = 75;
    enhancement = 0;
    log << "Left comparison and zero-strength baseline verified" << endl;
}
