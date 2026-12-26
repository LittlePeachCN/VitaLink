#pragma once
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
void savePng(Bytes &data, UINT imageWidth, UINT imageHeight, const wchar_t *path)
{
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    ComPtr<IWICStream> out;
    check(factory->CreateStream(&out));
    check(out->InitializeFromFilename(path, GENERIC_WRITE));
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
