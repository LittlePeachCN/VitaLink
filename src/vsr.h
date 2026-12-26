#pragma once
// NVIDIA D3D11 video processor extension, as used by Chromium's
// ToggleNvidiaVpSuperResolution in ui/gl/swap_chain_presenter.cc.
struct VideoUpscaler
{
    ComPtr<ID3D11VideoContext> vc;
    ComPtr<ID3D11VideoProcessor> processor;
    ComPtr<ID3D11Texture2D> input, output;
    ComPtr<ID3D11VideoProcessorInputView> inView;
    ComPtr<ID3D11VideoProcessorOutputView> outView;
    ComPtr<ID3D11ShaderResourceView> result;
    UINT index = 0;
    int width = 0, height = 0;
    void enable(bool on)
    {
        const GUID ppe = {0xd43ce1b3, 0x1f4b, 0x48ac, {0xba, 0xee, 0xc3, 0xc2, 0x53, 0x75, 0xe6, 0xf7}};
        UINT request[] = {1, 2, on ? 1u : 0u};
        HRESULT hr = vc->VideoProcessorSetStreamExtension(processor.Get(), 0, &ppe, sizeof(request), request);
        if (hr != S_OK)
            throw FAILED(hr) ? hr : E_NOTIMPL;
    }
    void init(ID3D11Device *device, ID3D11DeviceContext *context, Mode m, int w, int h, bool on = true)
    {
        width = w;
        height = h;
        ComPtr<ID3D11VideoDevice> video;
        check(device->QueryInterface(IID_PPV_ARGS(&video)));
        check(context->QueryInterface(IID_PPV_ARGS(&vc)));
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC desc{};
        desc.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
        desc.InputWidth = m.w;
        desc.InputHeight = m.h;
        desc.OutputWidth = w;
        desc.OutputHeight = h;
        desc.InputFrameRate = desc.OutputFrameRate = {UINT(m.fps), 1};
        desc.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
        ComPtr<ID3D11VideoProcessorEnumerator> formats;
        check(video->CreateVideoProcessorEnumerator(&desc, &formats));
        check(video->CreateVideoProcessor(formats.Get(), 0, &processor));
        D3D11_TEXTURE2D_DESC tex{};
        tex.Width = m.w;
        tex.Height = m.h;
        tex.MipLevels = tex.ArraySize = tex.SampleDesc.Count = 1;
        tex.Format = DXGI_FORMAT_NV12;
        check(device->CreateTexture2D(&tex, nullptr, &input));
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC iv{};
        iv.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
        check(video->CreateVideoProcessorInputView(input.Get(), formats.Get(), &iv, &inView));
        tex.Width = w;
        tex.Height = h;
        tex.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        tex.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        check(device->CreateTexture2D(&tex, nullptr, &output));
        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov{};
        ov.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
        check(video->CreateVideoProcessorOutputView(output.Get(), formats.Get(), &ov, &outView));
        check(device->CreateShaderResourceView(output.Get(), nullptr, &result));
        RECT src{0, 0, m.w, m.h}, dst{0, 0, w, h};
        auto vp = processor.Get();
        vc->VideoProcessorSetStreamFrameFormat(vp, 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
        vc->VideoProcessorSetStreamSourceRect(vp, 0, TRUE, &src);
        vc->VideoProcessorSetStreamDestRect(vp, 0, TRUE, &dst);
        vc->VideoProcessorSetOutputTargetRect(vp, TRUE, &dst);
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE color{};
        color.Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_0_255;
        vc->VideoProcessorSetStreamColorSpace(vp, 0, &color);
        vc->VideoProcessorSetOutputColorSpace(vp, &color);

        enable(on);
    }
    void run(ID3D11DeviceContext *context, Mode m, const Bytes &frame)
    {
        context->UpdateSubresource(input.Get(), 0, nullptr, frame.data(), m.w, 0);
        D3D11_VIDEO_PROCESSOR_STREAM s{};
        s.Enable = TRUE;
        s.pInputSurface = inView.Get();
        s.InputFrameOrField = index;
        check(vc->VideoProcessorBlt(processor.Get(), outView.Get(), index++, 1, &s));
    }
    Bytes readback(ID3D11Device *d, ID3D11DeviceContext *c)
    {
        D3D11_TEXTURE2D_DESC tex;
        output->GetDesc(&tex);
        tex.BindFlags = 0;
        tex.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        tex.Usage = D3D11_USAGE_STAGING;
        ComPtr<ID3D11Texture2D> temp;
        check(d->CreateTexture2D(&tex, nullptr, &temp));
        c->CopyResource(temp.Get(), output.Get());
        Bytes data(size_t(width) * height * 4);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check(c->Map(temp.Get(), 0, D3D11_MAP_READ, 0, &mapped));
        for (int i = 0; i < height; i++)
            memcpy(data.data() + size_t(i) * width * 4, (BYTE *)mapped.pData + i * mapped.RowPitch, width * 4);
        c->Unmap(temp.Get(), 0);
        return data;
    }
};
