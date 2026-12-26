#include "vsr.h"
#include "anime.h"
int enhancement = 0;
constexpr int clarityMode = 9, qualityCount = clarityMode + 1;
int clarityStrength = 75;
bool clarityCompare = false;
struct Renderer
{
    D3D11_VIEWPORT displayed{};
    ComPtr<ID3D11Device> d;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11Texture2D> y, uv;
    ComPtr<ID3D11ShaderResourceView> sy, suv;
    ComPtr<ID3D11SamplerState> sampler;
    int w = 0, h = 0;
    Bytes *snapshot = nullptr;
    ComPtr<ID3D11SamplerState> nearest;
    int verified = 0;
    bool probeNext = false;
    int lastMode = -1;
    bool warp = false, nvidia = false;
    Str qualityStatus, adapterName;
    VideoUpscaler up;
    ComPtr<ID3D11PixelShader> enhanced, split, sharp, sharpSplit, animePS;
    ComPtr<ID3D11PixelShader> clarityPS;
    ComPtr<ID3D11Buffer> blend;
    int blendAmount = -1;
    bool blendSplit = false;
    AnimePipeline anime;
    GpuTimer timer;
    Bytes lastFrame;
    HRESULT failure = S_OK;
    void init(HWND hwnd, Mode m)
    {
        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.OutputWindow = hwnd;
        desc.Windowed = TRUE;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGIFactory1> adapters;
        ComPtr<IDXGIAdapter1> chosen;
        if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&adapters))))
        {
            for (UINT i = 0;; i++)
            {
                ComPtr<IDXGIAdapter1> a;
                if (FAILED(adapters->EnumAdapters1(i, &a)))
                    break;
                DXGI_ADAPTER_DESC1 info{};
                a->GetDesc1(&info);
                if (info.VendorId == 0x10de)
                {
                    chosen = a;
                    break;
                }
            }
        }
        auto create = [&](D3D_DRIVER_TYPE driver) {
            return D3D11CreateDeviceAndSwapChain(chosen.Get(), chosen ? D3D_DRIVER_TYPE_UNKNOWN : driver, nullptr, 0,
                                                 nullptr, 0, D3D11_SDK_VERSION, &desc, &swap, &d, nullptr, &ctx);
        };
        if (chosen && FAILED(create(D3D_DRIVER_TYPE_HARDWARE)))
            chosen.Reset();
        if (!d && FAILED(create(D3D_DRIVER_TYPE_HARDWARE)))
        {
            warp = true;
            check(create(D3D_DRIVER_TYPE_WARP));
        }
        ComPtr<IDXGIDevice1> latency;
        if (SUCCEEDED(d.As(&latency)))
        {
            latency->SetMaximumFrameLatency(1);
            ComPtr<IDXGIAdapter> a;
            DXGI_ADAPTER_DESC info{};
            if (SUCCEEDED(latency->GetAdapter(&a)) && SUCCEEDED(a->GetDesc(&info)))
            {
                adapterName = info.Description;
                nvidia = info.VendorId == 0x10de;
            }
        }
        ComPtr<IDXGIFactory> factory;
        if (SUCCEEDED(swap->GetParent(IID_PPV_ARGS(&factory))))
            factory->MakeWindowAssociation(GetAncestor(hwnd, GA_ROOT), DXGI_MWA_NO_ALT_ENTER);
        const char *shader = R"(
 struct V{float4 pos:SV_POSITION;float2 uv:TEXCOORD;};
 V vertex(uint id:SV_VertexID){V o;o.uv=float2((id<<1)&2,id&2);o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;}
 Texture2D luma:register(t0);Texture2D chroma:register(t1);SamplerState linearSampler:register(s0);
 float4 pixel(V i):SV_TARGET{
 float y=luma.Sample(linearSampler,i.uv).r;
 float2 c=chroma.Sample(linearSampler,i.uv).rg-128.0/255.0;
 return float4(y+1.402*c.y,y-0.344136*c.x-0.714136*c.y,y+1.772*c.x,1);}
 float4 sharpen(V i):SV_TARGET{
 uint w,h;luma.GetDimensions(w,h);float2 dx=float2(1.0/w,0),dy=float2(0,1.0/h);
 float center=luma.Sample(linearSampler,i.uv).r;
 float4 neighbors=float4(luma.Sample(linearSampler,i.uv+dx).r,luma.Sample(linearSampler,i.uv-dx).r,
 luma.Sample(linearSampler,i.uv+dy).r,luma.Sample(linearSampler,i.uv-dy).r);
 float detail=clamp(0.85*(center-dot(neighbors,float4(.25,.25,.25,.25))),-.065,.065);
 return float4(pixel(i).rgb+detail,1);}
 float4 sharpenCompare(V i):SV_TARGET{
 float4 a=pixel(i),b=sharpen(i);
 if(abs(i.uv.x-0.5)<0.0008)return float4(0.37,0.9,0.76,1);
 return i.uv.x<0.5?a:b;}
 Texture2D processed:register(t2);
 cbuffer Settings:register(b0){float strength;float compareMode;float2 unused;};
 // Catmull-Rom reconstruction on luma only. Limit overshoot to the
 // central 2x2 footprint so text on flat backgrounds stays halo-free.
 float4 weights(float t){
    float t2=t*t, t3=t2*t;
    return float4(-.5*t+t2-.5*t3, 1-2.5*t2+1.5*t3,
                  .5*t+2*t2-1.5*t3, -.5*t2+.5*t3);
 }
 float4 clarity(V i):SV_TARGET{
    float4 raw=pixel(i);
    uint w,h; luma.GetDimensions(w,h);
    float2 size=float2(w,h);
    float2 pos=i.uv*size-.5, f=frac(pos);
    float2 base=(floor(pos)+.5)/size;
    float4 wx=weights(f.x), wy=weights(f.y);
    float4 rows;
    float lo=1, hi=0;
    [unroll] for(int j=0;j<4;++j){
        float4 row;
        [unroll] for(int k=0;k<4;++k)
            row[k]=luma.SampleLevel(linearSampler,base+float2(k-1,j-1)/size,0).r;
        rows[j]=dot(row,wx);
        if(j==1 || j==2){
            lo=min(lo,min(row.y,row.z));
            hi=max(hi,max(row.y,row.z));
        }
    }
    float y=luma.SampleLevel(linearSampler,i.uv,0).r;
    float delta=clamp(dot(rows,wy),lo,hi)-y;
    if(compareMode>.5){
        if(abs(i.uv.x-.5)<.0008)return float4(.37,.9,.76,1);
        if(i.uv.x<.5)return raw;
    }
    return float4(raw.rgb+strength*delta,1);
 }
 float4 animeFinal(V i):SV_TARGET{
 float4 raw=pixel(i);
 float3 mixed=lerp(raw.rgb,processed.Sample(linearSampler,i.uv).rgb,strength);
 if(compareMode>0.5){
 if(abs(i.uv.x-.5)<.0008)return float4(.37,.9,.76,1);
 if(i.uv.x<.5)return raw;}
 return float4(mixed,1);}
 float4 vsr(V i):SV_TARGET{return float4(processed.Sample(linearSampler,i.uv).rgb,1);}
 float4 compare(V i):SV_TARGET{
 float4 left=pixel(i),right=vsr(i);
 if(abs(i.uv.x-0.5)<0.0008)return float4(0.37,0.9,0.76,1);
 return i.uv.x<0.5?left:right;}
 )";
        auto compile = [&](const char *entry, const char *profile) {
            ComPtr<ID3DBlob> b;
            check(D3DCompile(shader, strlen(shader), nullptr, nullptr, nullptr, entry, profile, 0, 0, &b, nullptr));
            return b;
        };
        auto v = compile("vertex", "vs_4_0"), p = compile("pixel", "ps_4_0");
        check(d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs));
        check(d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps));
        auto e = compile("vsr", "ps_4_0"), s = compile("compare", "ps_4_0");
        check(d->CreatePixelShader(e->GetBufferPointer(), e->GetBufferSize(), nullptr, &enhanced));
        check(d->CreatePixelShader(s->GetBufferPointer(), s->GetBufferSize(), nullptr, &split));
        auto sh = compile("sharpen", "ps_4_0"), sc = compile("sharpenCompare", "ps_4_0");
        check(d->CreatePixelShader(sh->GetBufferPointer(), sh->GetBufferSize(), nullptr, &sharp));
        check(d->CreatePixelShader(sc->GetBufferPointer(), sc->GetBufferSize(), nullptr, &sharpSplit));
        auto a4 = compile("animeFinal", "ps_4_0");
        check(d->CreatePixelShader(a4->GetBufferPointer(), a4->GetBufferSize(), nullptr, &animePS));
        auto clearText = compile("clarity", "ps_4_0");
        check(d->CreatePixelShader(clearText->GetBufferPointer(), clearText->GetBufferSize(), nullptr, &clarityPS));
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = 16;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        check(d->CreateBuffer(&bd, nullptr, &blend));
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        check(d->CreateSamplerState(&sd, &sampler));
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        check(d->CreateSamplerState(&sd, &nearest));
        D3D11_TEXTURE2D_DESC td{};
        td.Width = m.w;
        td.Height = m.h;
        td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
        td.Format = DXGI_FORMAT_R8_UNORM;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        check(d->CreateTexture2D(&td, nullptr, &y));
        check(d->CreateShaderResourceView(y.Get(), nullptr, &sy));
        td.Width /= 2;
        td.Height /= 2;
        td.Format = DXGI_FORMAT_R8G8_UNORM;
        check(d->CreateTexture2D(&td, nullptr, &uv));
        check(d->CreateShaderResourceView(uv.Get(), nullptr, &suv));
    }
    void draw(HWND hwnd, Mode m, Bytes frame)
    {
        RECT rc;
        GetClientRect(hwnd, &rc);
        if (!rc.right || !rc.bottom)
            return;
        if (w != rc.right || h != rc.bottom)
        {
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
            target.Reset();
            w = rc.right;
            h = rc.bottom;
            check(swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0));
            ComPtr<ID3D11Texture2D> back;
            check(swap->GetBuffer(0, IID_PPV_ARGS(&back)));
            check(d->CreateRenderTargetView(back.Get(), nullptr, &target));
        }
        bool cnn = enhancement >= 5 && enhancement <= 7;
        // Only reuse deterministic CNN output. Keep VSR's temporal input sequence intact.
        if (!frame.empty() && !(cnn && lastFrame == frame))
        {
            ctx->UpdateSubresource(y.Get(), 0, nullptr, frame.data(), m.w, 0);
            ctx->UpdateSubresource(uv.Get(), 0, nullptr, frame.data() + m.w * m.h, m.w, 0);
            anime.cachedPreset = -1;
            if (cnn || enhancement == 1 || enhancement == 2)
                lastFrame = move(frame);
            else
                lastFrame.clear();
        }
        float scale = min(float(w) / m.w, float(h) / m.h);
        if (enhancement == 8 && scale >= 1)
            scale = floorf(scale);
        D3D11_VIEWPORT vp{(w - scale * m.w) / 2, (h - scale * m.h) / 2, scale * m.w, scale * m.h, 0, 1};
        bool active = false;
        int outW = int(vp.Width + 0.5f) & ~1, outH = int(vp.Height + 0.5f) & ~1;
        if (lastMode != enhancement)
        {
            verified = 0;
            failure = S_OK;
            lastMode = enhancement;
        }
        if (cnn)
        {
            try
            {
                anime.prepare(d.Get(), m, enhancement);
            }
            catch (HRESULT hr)
            {
                anime.failure = hr;
                cnn = false;
            }
        }
        timer.start(d.Get(), ctx.Get(), enhancement);
        if (!enhancement || enhancement >= 3)
        {
            qualityStatus = enhancement == 3 ? L"GPU 锐化" : enhancement == 4 ? L"左标准 / 右锐化" : L"标准";
            up = {};
            failure = S_OK;
            probeNext = false;
        }
        else if (!nvidia)
            qualityStatus = L"非 NVIDIA · 标准";
        else if (outW <= m.w || outH <= m.h)
            qualityStatus = L"未放大 · 标准";
        else if (lastFrame.empty())
            qualityStatus = L"等待下一帧";
        else
        {
            if (up.width != outW || up.height != outH)
            {
                up = {};
                failure = S_OK;
                verified = 0;
            }
            if (SUCCEEDED(failure))
            {
                try
                {
                    if (!up.processor)
                        up.init(d.Get(), ctx.Get(), m, outW, outH);
                    up.run(ctx.Get(), m, lastFrame);
                    active = true;
                    if (probeNext)
                    {
                        probeNext = false;
                        try
                        {
                            VideoUpscaler baseline;
                            baseline.init(d.Get(), ctx.Get(), m, outW, outH, false);
                            baseline.run(ctx.Get(), m, lastFrame);
                            auto off = baseline.readback(d.Get(), ctx.Get()), on = up.readback(d.Get(), ctx.Get());
                            size_t count = 0;
                            for (size_t j = 0; j < off.size(); j += 4)
                            {
                                if (abs(int(off[j]) - on[j]) > 1 || abs(int(off[j + 1]) - on[j + 1]) > 1 ||
                                    abs(int(off[j + 2]) - on[j + 2]) > 1)
                                    ++count;
                            }
                            verified = count > 0 ? 1 : -1;
                        }
                        catch (HRESULT)
                        {
                            verified = -2;
                        }
                    }
                    qualityStatus = verified == 1    ? L"VSR 开关有差异"
                                    : verified == -1 ? L"VSR 未测出差异"
                                    : verified == -2 ? L"VSR 检测失败"
                                                     : L"VSR 已请求 · V 检测";
                }
                catch (HRESULT hr)
                {
                    failure = hr;
                    up = {};
                    up.width = outW;
                    up.height = outH;
                }
            }
            if (FAILED(failure))
                qualityStatus = L"标准回退 " + errorCode(failure);
        }
        if (enhancement == 8)
            qualityStatus = scale >= 1 ? to_wstring(int(scale)) + L"× 整数缩放" : L"窗口较小 · 最近邻";
        else if (enhancement == clarityMode)
            qualityStatus = Str(clarityCompare ? L"左原图 / 右清晰 " : L"清晰缩放 ") + to_wstring(clarityStrength) + L"%";
        else if (enhancement >= 5 && enhancement <= 7)
        {
            if (cnn)
            {
                ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                ctx->VSSetShader(vs.Get(), nullptr, 0);
                ctx->PSSetSamplers(0, 1, sampler.GetAddressOf());
                if (anime.cachedPreset != enhancement)
                    anime.run(ctx.Get(), m, enhancement, ps.Get(), sy.Get(), suv.Get());
                qualityStatus = Str(animeCompare ? L"左原图 / 右" : L"") + animeLabels[enhancement - 5] + L" " +
                                to_wstring(animeStrength) + L"%";
            }
            else
                qualityStatus = L"Anime4K 回退标准 " + errorCode(anime.failure);
        }
        if (cnn || enhancement == clarityMode)
        {
            int amount = cnn ? animeStrength : clarityStrength;
            bool compare = cnn ? animeCompare : clarityCompare;
            if (amount != blendAmount || compare != blendSplit)
            {
                float params[4] = {amount / 100.f, compare ? 1.f : 0.f, 0, 0};
                ctx->UpdateSubresource(blend.Get(), 0, nullptr, params, 0, 0);
                blendAmount = amount;
                blendSplit = compare;
            }
            ctx->PSSetConstantBuffers(0, 1, blend.GetAddressOf());
        }
        if (vp.TopLeftX > 0 || vp.TopLeftY > 0)
        {
            float black[4] = {0, 0, 0, 1};
            ctx->ClearRenderTargetView(target.Get(), black);
        }
        ctx->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
        displayed = vp;
        ctx->RSSetViewports(1, &vp);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs.Get(), nullptr, 0);
        // At full mix the 2x texture is already the final image.
        ctx->PSSetShader(cnn && animeStrength == 100 && !animeCompare ? enhanced.Get()
                         : cnn ? animePS.Get()
                         : enhancement == clarityMode ? clarityPS.Get()
                         : enhancement == 3 ? sharp.Get()
                         : enhancement == 4 ? sharpSplit.Get()
                         : active           ? (enhancement == 2 ? split.Get() : enhanced.Get())
                                            : ps.Get(),
                         nullptr, 0);
        ID3D11ShaderResourceView *views[] = {sy.Get(), suv.Get()};
        ctx->PSSetShaderResources(0, 2, views);
        ctx->PSSetSamplers(0, 1, enhancement == 8 ? nearest.GetAddressOf() : sampler.GetAddressOf());
        ID3D11ShaderResourceView *view = cnn ? anime.slots[10].srv.Get() : active ? up.result.Get() : nullptr;
        ctx->PSSetShaderResources(2, 1, &view);
        ctx->Draw(3, 0);
        view = nullptr;
        ctx->PSSetShaderResources(2, 1, &view);
        timer.finish(ctx.Get());
        if (snapshot)
        {
            VideoUpscaler reader;
            reader.width = w;
            reader.height = h;
            check(swap->GetBuffer(0, IID_PPV_ARGS(&reader.output)));
            *snapshot = reader.readback(d.Get(), ctx.Get());
            snapshot = nullptr;
        }
        check(swap->Present(0, 0));
    }
};
Bytes textCard()
{
    constexpr int W = 360, H = 80;
    BITMAPINFO bi{};
    auto &info = bi.bmiHeader;
    info.biSize = sizeof(info);
    info.biWidth = W;
    info.biHeight = -H;
    info.biPlanes = 1;
    info.biBitCount = 32;
    HDC dc = CreateCompatibleDC(nullptr);
    void *bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !dc)
    {
        if (bmp)
            DeleteObject(bmp);
        if (dc)
            DeleteDC(dc);
        return {};
    }
    auto old = SelectObject(dc, bmp);
    RECT all{0, 0, W, H};
    auto background = CreateSolidBrush(RGB(26, 26, 26));
    FillRect(dc, &all, background);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(235, 235, 235));
    for (int i = 0; i < 2; i++)
    {
        auto f = CreateFontW(i ? -15 : -21, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                             L"Microsoft YaHei UI");
        auto original = SelectObject(dc, f);
        const wchar_t *text = i ? L"远处的灯塔亮了，海面泛起微光。" : L"画质测试   /   VitaLink";
        TextOutW(dc, 12, i ? 41 : 10, text, lstrlen(text));
        SelectObject(dc, original);
        DeleteObject(f);
    }
    SelectObject(dc, GetStockObject(WHITE_PEN));
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, 282, 10, 340, 68);
    for (int k = 0; k < 5; k++)
    {
        MoveToEx(dc, 264 + k * 6, 66, nullptr);
        LineTo(dc, 313 + k * 6, 11);
    }
    GdiFlush();
    Bytes out(W * H);
    for (int i = 0; i < W * H; i++)
        out[i] = ((BYTE *)bits)[i * 4];
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteObject(background);
    DeleteDC(dc);
    return out;
}
Bytes testPattern(Mode m, int step)
{
    Bytes b(m.w * m.h * 3 / 2, 128);
    constexpr BYTE bars[][3] = {{255, 128, 128}, {226, 1, 149}, {179, 171, 1},  {150, 44, 21},
                                {105, 212, 235}, {76, 85, 255}, {29, 255, 107}, {0, 128, 128}};
    for (int j = 0; j < m.h; j++)
        for (int i = 0; i < m.w; i++)
        {
            auto c = bars[i * 8 / m.w];
            b[j * m.w + i] = j < m.h * 3 / 4 ? c[0] : BYTE(i * 255 / m.w);
            if (j < m.h * 3 / 4 && j % 2 == 0)
                b[m.w * m.h + j / 2 * m.w + i] = c[1 + i % 2];
        }
    static const Bytes card = textCard();
    if (!card.empty())
        for (int x : {m.w / 4 - 180, 3 * m.w / 4 - 180})
        {
            if (m.w < 720)
                x = m.w / 2 - 180;
            for (int y0 = 0; y0 < 80; y0++)
            {
                int row = (m.h / 2 - 40) + y0;
                memcpy(b.data() + row * m.w + x, card.data() + 360 * y0, 360);
                memset(b.data() + m.w * m.h + (row / 2) * m.w + x, 128, 360);
            }
            if (m.w < 720)
                break;
        }
    for (int j = m.h * 4 / 5; j < m.h * 9 / 10; j++)
        b[j * m.w + (step * 5) % m.w] = 255;
    return b;
}
