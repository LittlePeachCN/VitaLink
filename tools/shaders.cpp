#include <windows.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <fstream>
#include <iostream>
#include "../src/models.h"
using Microsoft::WRL::ComPtr;
template <size_t N> bool emit(std::ostream &out, const char *name, const char *const (&sources)[N])
{
    for (size_t i = 0; i < N; i++)
    {
        ComPtr<ID3DBlob> code, err;
        if (FAILED(D3DCompile(sources[i], strlen(sources[i]), nullptr, nullptr, nullptr, "main", "ps_5_0",
                              D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err)))
        {
            if (err)
                std::cerr << (char *)err->GetBufferPointer();
            return false;
        }
        auto data = (BYTE *)code->GetBufferPointer();
        out << "alignas(4) static constexpr unsigned char " << name << i << "[]={";
        for (size_t j = 0; j < code->GetBufferSize(); j++)
        {
            if (j % 32 == 0)
                out << "\n";
            out << int(data[j]) << ",";
        }
        out << "};\n";
    }
    out << "static constexpr ModelPass " << name << "Sources[]={";
    for (size_t i = 0; i < N; i++)
        out << "{" << name << i << ",sizeof(" << name << i << ")},";
    out << "};\n";
    return out.good();
}
int main()
{
    std::ofstream out("build/anime.dxbc.h");
    out << "struct ModelPass {const unsigned char* bytes;size_t length;};\n";
    return emit(out, "restore", restoreSources) && emit(out, "denoise", denoiseSources) &&
                   emit(out, "upscale", upscaleSources) && out.flush()
               ? 0
               : 1;
}
