#include <windows.h>
#include <mmdeviceapi.h>
#include <algorithm>
#include <atomic>
#include <audioclient.h>
#include <cmath>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dwmapi.h>
#include <fstream>
#include <functiondiscoverykeys_devpkey.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmdeviceapi.h>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <windows.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
using namespace std;
using Str = wstring;
using Bytes = vector<BYTE>;
void check(HRESULT h)
{
    if (FAILED(h))
        throw h;
}
Str errorCode(HRESULT h)
{
    wchar_t s[16];
    swprintf_s(s, L"0x%08X", (unsigned)h);
    return s;
}
struct Apartment
{
    Apartment()
    {
        check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    }
    ~Apartment()
    {
        CoUninitialize();
    }
};
struct Device
{
    Str name, id;
};
bool isVita(Str s)
{
    CharLowerBuffW(s.data(), (DWORD)s.size());
    return s.find(L"vitastream") != Str::npos || s.find(L"ps vita") != Str::npos || s.find(L"psvita") != Str::npos ||
           s.find(L"vid_054c&pid_1337") != Str::npos;
}
Str attribute(IMFAttributes *a, REFGUID key)
{
    WCHAR *p = nullptr;
    check(a->GetAllocatedString(key, &p, nullptr));
    Str s = p;
    CoTaskMemFree(p);
    return s;
}
ComPtr<IMFAttributes> videoAttributes()
{
    ComPtr<IMFAttributes> a;
    check(MFCreateAttributes(&a, 2));
    check(a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
    return a;
}
vector<Device> cameras()
{
    auto a = videoAttributes();
    IMFActivate **list = nullptr;
    UINT32 n = 0;
    check(MFEnumDeviceSources(a.Get(), &list, &n));
    vector<Device> out;
    for (UINT32 i = 0; i < n; i++)
    {
        try
        {
            out.push_back({attribute(list[i], MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME),
                           attribute(list[i], MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK)});
        }
        catch (HRESULT)
        {
        }
        list[i]->Release();
    }
    CoTaskMemFree(list);
    return out;
}
ComPtr<IMMDeviceEnumerator> enumerator()
{
    ComPtr<IMMDeviceEnumerator> e;
    check(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&e)));
    return e;
}
vector<Device> inputs()
{
    ComPtr<IMMDeviceCollection> list;
    check(enumerator()->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &list));
    UINT n = 0;
    check(list->GetCount(&n));
    vector<Device> out;
    for (UINT i = 0; i < n; i++)
    {
        ComPtr<IMMDevice> d;
        ComPtr<IPropertyStore> p;
        PROPVARIANT v{};
        LPWSTR id = nullptr;
        if (SUCCEEDED(list->Item(i, &d)) && SUCCEEDED(d->OpenPropertyStore(STGM_READ, &p)) &&
            SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR && SUCCEEDED(d->GetId(&id)))
            out.push_back({v.pwszVal, id});
        PropVariantClear(&v);
        CoTaskMemFree(id);
    }
    return out;
}
struct Mode
{
    int w, h, fps;
};
constexpr Mode modes[] = {{960, 544, 30}, {960, 544, 60}, {896, 504, 60},
                          {864, 488, 60}, {480, 272, 60}, {1280, 720, 30}};
#include "timing.h"
#include "media.h"
struct Stream
{
    HWND notify = nullptr;
    mutex guard;
    VideoQueue queue;
    atomic_int offset = 0, audioMs = 0;
    atomic_bool synced = false;
    int hold() const
    {
        return (synced.load() ? audioMs.load() : 0) + max(0, -offset.load());
    }
    Str video, audio;
    bool videoFatal = false;
    atomic_int count = 0, packets = 0;
    atomic_bool mute = false;
    atomic_int volume = 35;
    void frame(Bytes &b, Millis arrival)
    {
        media::recorder.push(false, arrival, b.data(), b.size());
        lock_guard l(guard);
        bool wake = queue.frames.empty();
        queue.push(arrival, b, hold());
        ++count;
        if (wake && notify)
            PostMessage(notify, WM_APP + 1, 0, 0);
    }
    void status(Str s, bool sound = false, bool fatal = false)
    {
        lock_guard l(guard);
        if (!sound)
            videoFatal = fatal;
        (sound ? audio : video) = s;
    }
} stream;
#include "capture.h"
#include "render.h"
#include "inputlink.h"
#include "keyboard.h"
#include "window.h"