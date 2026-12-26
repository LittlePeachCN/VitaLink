#pragma once
#include "../build/anime.dxbc.h"
int animeStrength = 75;
bool animeCompare = false;
const wchar_t *animeLabels[] = {L"均衡", L"柔和修复", L"降噪"};
struct GpuTimer
{
    ComPtr<ID3D11Query> interval, begin, end;
    bool pending = false, started = false, disabled = false;
    double ms = -1;
    int mode = -1;
    void start(ID3D11Device *d, ID3D11DeviceContext *c, int current)
    {
        if (disabled)
            return;
        if (!interval)
        {
            D3D11_QUERY_DESC desc{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
            HRESULT hr = d->CreateQuery(&desc, &interval);
            desc.Query = D3D11_QUERY_TIMESTAMP;
            if (FAILED(hr) || FAILED(d->CreateQuery(&desc, &begin)) || FAILED(d->CreateQuery(&desc, &end)))
            {
                disabled = true;
                return;
            }
        }
        if (current != mode)
            ms = -1;
        if (pending)
        {
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT data{};
            UINT64 a = 0, b = 0;
            constexpr auto flag = D3D11_ASYNC_GETDATA_DONOTFLUSH;
            if (c->GetData(interval.Get(), &data, sizeof(data), flag) != S_OK ||
                c->GetData(begin.Get(), &a, sizeof(a), flag) != S_OK ||
                c->GetData(end.Get(), &b, sizeof(b), flag) != S_OK)
                return;
            if (!data.Disjoint && data.Frequency && b >= a && current == mode)
            {
                double sample = 1000.0 * (b - a) / data.Frequency;
                ms = ms < 0 ? sample : .9 * ms + .1 * sample;
            }
            pending = false;
        }
        mode = current;
        c->Begin(interval.Get());
        c->End(begin.Get());
        started = true;
    }
    void finish(ID3D11DeviceContext *c)
    {
        if (started)
        {
            c->End(end.Get());
            c->End(interval.Get());
            pending = true;
            started = false;
        }
    }
};
struct AnimePipeline
{
    struct Target
    {
        ComPtr<ID3D11RenderTargetView> rtv;
        ComPtr<ID3D11ShaderResourceView> srv;
    };
    Target slots[11]; // RGB, 8 convolution outputs, restored RGB, 2x result
    using Shader = ComPtr<ID3D11PixelShader>;
    Shader normal[9], noise[9], restore[4];
    ComPtr<ID3D11Buffer> blend;
    bool ready = false;
    HRESULT failure = S_OK;
    static void loadPasses(ID3D11Device *d, const ModelPass *sources, Shader *shaders, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            if (shaders[i])
                continue;
            check(d->CreatePixelShader(sources[i].bytes, sources[i].length, nullptr, &shaders[i]));
        }
    }
    void prepare(ID3D11Device *d, Mode m, int preset)
    {
        if (FAILED(failure))
            throw failure;
        if (!ready)
        {
            if (d->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0)
                throw E_NOTIMPL;
            for (int i = 0; i < 11; i++)
            {
                D3D11_TEXTURE2D_DESC t{};
                t.Width = m.w * (i == 10 ? 2 : 1);
                t.Height = m.h * (i == 10 ? 2 : 1);
                t.MipLevels = t.ArraySize = t.SampleDesc.Count = 1;
                t.Format = i == 10 ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R16G16B16A16_FLOAT;
                t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
                ComPtr<ID3D11Texture2D> tex;
                check(d->CreateTexture2D(&t, nullptr, &tex));
                check(d->CreateShaderResourceView(tex.Get(), nullptr, &slots[i].srv));
                check(d->CreateRenderTargetView(tex.Get(), nullptr, &slots[i].rtv));
            }
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = 16;
            bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            check(d->CreateBuffer(&bd, nullptr, &blend));
            ready = true;
        }
        if (preset == 6)
            loadPasses(d, restoreSources, restore, 4);
        if (preset == 7)
            loadPasses(d, denoiseSources, noise, 9);
        else
            loadPasses(d, upscaleSources, normal, 9);
    }
    void run(ID3D11DeviceContext *c, Mode m, int preset, ID3D11PixelShader *rgb, ID3D11ShaderResourceView *y,
             ID3D11ShaderResourceView *uv)
    {
        ID3D11ShaderResourceView *empty[8]{};
        auto pass = [&](ID3D11PixelShader *shader, int target, ID3D11ShaderResourceView **inputs) {
            float scale = target == 10 ? 2.f : 1.f;
            D3D11_VIEWPORT v{0, 0, m.w * scale, m.h * scale, 0, 1};
            c->RSSetViewports(1, &v);
            c->OMSetRenderTargets(1, slots[target].rtv.GetAddressOf(), nullptr);
            c->PSSetShaderResources(0, 8, inputs);
            c->PSSetShader(shader, nullptr, 0);
            c->Draw(3, 0);
            c->PSSetShaderResources(0, 8, empty);
        };
        ID3D11ShaderResourceView *source[8] = {y, uv};
        pass(rgb, 0, source);
        if (preset == 6)
        {
            for (int i = 0; i < 4; ++i)
            {
                ID3D11ShaderResourceView *inputs[8] = {slots[i].srv.Get()};
                inputs[7] = slots[0].srv.Get();
                pass(restore[i].Get(), i == 3 ? 9 : i + 1, inputs);
            }
        }
        auto base = slots[preset == 6 ? 9 : 0].srv.Get();
        Shader *network = preset == 7 ? noise : normal;
        for (int i = 0; i < 9; ++i)
        {
            ID3D11ShaderResourceView *inputs[8] = {i ? slots[i].srv.Get() : base};
            if (i == 7)
                for (int j = 0; j < 7; j++)
                    inputs[j] = slots[j + 1].srv.Get();
            inputs[7] = base;
            pass(network[i].Get(), i == 8 ? 10 : i + 1, inputs);
        }
        float params[4] = {animeStrength / 100.f, animeCompare ? 1.f : 0.f, 0, 0};
        c->UpdateSubresource(blend.Get(), 0, nullptr, params, 0, 0);
        c->PSSetConstantBuffers(0, 1, blend.GetAddressOf());
    }
};
