#pragma once
#include <setupapi.h>
#include "keyqueue.h"
#include "../shared/link.h"
#include "dockstate.h"
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "advapi32.lib")

namespace inputlink
{
struct Info
{
    Str port, brief = L"输入连接", detail = L"未开启", test;
    bool online = false, patched = false, gal = false, extended = false, fix = false;
    bool dock = false;
    uint8_t panel = 0;
    Str psResult;
    uint8_t axisFlags = 0;
    bool canSample = false, sampleValid = false;
    uint32_t commanded = VL_CENTER, sampled = VL_CENTER;
    ULONGLONG sampleAt = 0;
    Str left, right, touch;
    void observe(unsigned flags, uint16_t shoulders, bool touched)
    {
        if (shoulders & 0x100)
            left = flags & VL_LEFT_SEEN ? L"L 已采样" : L"L 已收包，未采样";
        if (shoulders & 0x200)
            right = flags & VL_RIGHT_SEEN ? L"R 已采样" : L"R 已收包，未采样";
        if (touched)
            touch = flags & VL_TOUCH_MISSING    ? L"触屏接口不可用"
                    : flags & VL_TOUCH_WRITTEN  ? L"触点已写入采样"
                    : flags & VL_TOUCH_COPY     ? L"触屏采样复制失败"
                    : flags & VL_TOUCH_PHYSICAL ? L"实体触点优先"
                                                : L"触点已收包，未见前屏读取";
    }
    ULONGLONG showUntil = 0;
    Str shortResult;
    int roundTrip = 0;
    unsigned replies = 0;
};
inline bool match(Str id)
{
    constexpr wchar_t prefix[] = L"USB\\VID_054C&PID_1337&MI_04\\";
    return _wcsnicmp(id.c_str(), prefix, size(prefix) - 1) == 0;
}
inline bool portName(const Str &name)
{
    return name.size() >= 4 && name.size() <= 8 && name.substr(0, 3) == L"COM" &&
           name.find_first_not_of(L"0123456789", 3) == Str::npos;
}
vector<Str> ports()
{
    constexpr GUID cls = {0x4d36e978, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18}};
    auto list = SetupDiGetClassDevsW(&cls, nullptr, nullptr, DIGCF_PRESENT);
    vector<Str> result;
    if (list == INVALID_HANDLE_VALUE)
        return result;
    SP_DEVINFO_DATA node{};
    node.cbSize = sizeof(node);
    for (DWORD i = 0; SetupDiEnumDeviceInfo(list, i, &node); ++i)
    {
        wchar_t id[512]{};
        if (!SetupDiGetDeviceInstanceIdW(list, &node, id, 512, nullptr) || !match(id))
            continue;
        auto key = SetupDiOpenDevRegKey(list, &node, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_QUERY_VALUE);
        if (key == INVALID_HANDLE_VALUE)
            continue;
        wchar_t name[32]{};
        DWORD bytes = sizeof(name);
        auto status = RegGetValueW(key, nullptr, L"PortName", RRF_RT_REG_SZ, nullptr, name, &bytes);
        RegCloseKey(key);
        if (status == ERROR_SUCCESS && portName(name))
            result.emplace_back(name);
    }
    SetupDiDestroyDeviceInfoList(list);
    return result;
}
struct Serial
{
    HANDLE h = INVALID_HANDLE_VALUE;
    ~Serial()
    {
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
    bool open(const Str &port)
    {
        h = CreateFileW((L"\\\\.\\" + port).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0,
                        nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        DCB d{};
        d.DCBlength = sizeof(d);
        if (!GetCommState(h, &d))
            return false;
        d.BaudRate = CBR_115200;
        d.ByteSize = 8;
        d.Parity = NOPARITY;
        d.StopBits = ONESTOPBIT;
        d.fBinary = TRUE;
        d.fParity = d.fOutxCtsFlow = d.fOutxDsrFlow = d.fOutX = d.fInX = d.fAbortOnError = d.fNull = d.fErrorChar =
            d.fDsrSensitivity = FALSE;
        d.fDtrControl = DTR_CONTROL_ENABLE;
        d.fRtsControl = RTS_CONTROL_DISABLE;
        COMMTIMEOUTS t{MAXDWORD, MAXDWORD, 25, 0, 120};
        return SetCommState(h, &d) && SetCommTimeouts(h, &t) && PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    }
    bool writePacket(const VLPacket &req)
    {
        DWORD n = 0;
        DWORD len = vl_size(&req);
        return WriteFile(h, req.raw, len, &n, nullptr) && n == len;
    }
    bool exchange(const VLPacket &req, VLPacket &reply, stop_token stop)
    {
        if (!writePacket(req))
            return false;
        auto deadline = GetTickCount64() + 250;
        VLParser parser{};
        while (!stop.stop_requested() && GetTickCount64() < deadline)
        {
            BYTE data[64];
            DWORD n = 0;
            if (!ReadFile(h, data, sizeof(data), &n, nullptr))
                return false;
            for (DWORD i = 0; i < n; i++)
                if (vl_feed(&parser, data[i], &reply) && vl_matches(&req, &reply))
                    return true;
        }
        return false;
    }
};
class Client
{
    friend bool verifyDisarm();
    mutex guard;
    Info status;
    atomic_bool pending = false;
    condition_variable wake;
    KeyQueue keys;
    DockState dock;
    bool armed = false, pad = false, mouse = false;
    uint32_t axes = VL_CENTER;
    ContactQueue touch;
    bool changed = false, inspectAxes = false, direct = false;
    bool busy() const
    {
        return keys.sent || !keys.queue.empty() || touch.sent || !touch.queue.empty() || axes != VL_CENTER || changed;
    }
    void cancelAll()
    {
        dock.release();
        keys.cancel();
        touch.cancel();
        changed |= axes != VL_CENTER;
        axes = VL_CENTER;
    }
    void resetAll()
    {
        dock = {};
        keys.reset();
        touch.reset();
        axes = VL_CENTER;
        changed = false;
        armed = mouse = pad = false;
    }

    ULONGLONG uiTick = 0;
    void clearKeys()
    {
        lock_guard l(guard);
        armed = false;
        resetAll();
    }
    jthread worker;
    void publish(const Info &info)
    {
        lock_guard l(guard);
        status = info;
        if (!info.online)
        {
            resetAll();
            armed = false;
        }
    }
    static void pause(stop_token stop, int steps)
    {
        for (int i = 0; i < steps && !stop.stop_requested(); i++)
            Sleep(10);
    }
    void run(stop_token stop)
    {
        while (!stop.stop_requested())
        {
            pending = false;
            auto found = ports();
            Info info;
            if (found.size() != 1)
            {
                info.brief = found.empty() ? L"等待串口" : L"多个设备";
                info.detail = found.empty() ? L"请连接 PSV，检查 serial=on" : L"请只连接一台 PSV";
                publish(info);
                pause(stop, 100);
                continue;
            }
            info.port = found.front();
            {
                Serial serial;
                if (!serial.open(info.port))
                {
                    auto error = GetLastError();
                    info.brief = L"串口失败";
                    info.detail = L"端口占用或配置失败，Windows 错误 " + to_wstring(error);
                    publish(info);
                }
                else
                {
                    info.brief = L"握手中";
                    info.detail = L"等待 VitaLinkInput 回包";
                    publish(info);
                    LARGE_INTEGER q;
                    QueryPerformanceCounter(&q);
                    uint32_t session = q.LowPart | 1u, seq = 0;
                    bool failed = false;
                    uint16_t priorMask = 0;
                    bool priorTouch = false;
                    while (!stop.stop_requested())
                    {
                        uint8_t op = static_cast<uint8_t>(seq == 0 ? VL_HELLO : VL_PING);
                        uint16_t mask = 0;
                        uint8_t flags = 0;
                        uint32_t sticks = VL_CENTER, point = 0;
                        if (seq)
                        {
                            lock_guard l(guard);
                            // Stop renewing held buttons if the window stops processing messages.
                            if ((busy() || dock.sent || dock.power || dock.home || dock.chord) &&
                                GetTickCount64() - uiTick > 500)
                            {
                                dock.power = 0;
                                cancelAll();
                                pad = mouse = armed = false;
                            }
                            if (info.dock && dock.due(GetTickCount64(), uiTick))
                            {
                                op = VL_DOCK;
                                flags = dock.take(GetTickCount64(), uiTick);
                            }
                            else if (info.canSample && inspectAxes && !pending && !changed && keys.queue.empty() &&
                                     touch.queue.empty() && GetTickCount64() - info.sampleAt >= 100)
                                op = VL_SAMPLE;
                            else if (info.gal && busy())
                            {
                                op = static_cast<uint8_t>(info.canSample && direct && pad ? VL_DIRECT
                                                          : info.extended                 ? VL_EXT
                                                                                          : VL_KEYS);
                                sticks = axes;
                                point = touch.take(GetTickCount64());
                                changed = false;
                                mask = keys.take(GetTickCount64());
                            }
                            else if (pending.exchange(false))
                                op = static_cast<uint8_t>(info.patched ? VL_DOWN_DIAG : VL_DOWN);
                        }
                        ++seq;
                        auto request = vl_axes_op(op)  ? vl_axes_packet(op, session, seq, mask, sticks, point)
                                       : op == VL_KEYS ? vl_keys(session, seq, mask)
                                                       : vl_packet(op, session, seq, flags);
                        VLPacket response{};
                        auto before = clockMs();
                        if (!serial.exchange(request, response, stop))
                        {
                            failed = true;
                            info.online = false;
                            info.brief = L"未收回包";
                            info.detail = (op == VL_DOWN || op == VL_DOWN_DIAG) ? L"测试回包丢失，未重发按键"
                                                                                : L"检查插件、加载顺序和 USB 连接";
                            publish(info);
                            break;
                        }
                        if (op == VL_PING)
                            info.canSample = response.raw[12] == VL_SAMPLE_CAP;
                        if (op == VL_SAMPLE)
                        {
                            info.sampleAt = GetTickCount64();
                            info.axisFlags = response.raw[12];
                            info.sampleValid = (info.axisFlags & VL_AXIS_VALID) != 0;
                            info.commanded = vl_read(response.raw + 14);
                            info.sampled = vl_read(response.raw + 18);
                        }
                        if (op == VL_HELLO)
                        {
                            info.dock = response.raw[12] == VL_BETA2;
                            info.fix = info.dock || response.raw[12] == VL_FIX;
                            info.extended = info.fix || response.raw[12] == VL_PAD;
                            info.gal = info.extended || response.raw[12] == VL_GAL;
                            info.patched = info.gal || response.raw[12] == VL_PATCH;
                        }
                        if (op == VL_DOCK)
                        {
                            info.panel = response.raw[12];
                            {
                                lock_guard l(guard);
                                dock.restoring = !(flags & VL_DARK) && (info.panel & VL_DARK);
                            }
                            if (flags & VL_PS)
                                info.psResult = info.panel & VL_PS_ERROR ? L"PS 模拟失败" : L"PS 指令已回包";
                        }
                        if (vl_axes_op(op) && info.fix && !(response.raw[12] & VL_API_ERROR))
                        {
                            info.observe(response.raw[12], uint16_t(mask | priorMask), point || priorTouch);
                            priorMask = mask;
                            priorTouch = point != 0;
                        }
                        if ((op == VL_KEYS || vl_axes_op(op)) && (response.raw[12] & VL_API_ERROR))
                        {
                            clearKeys();
                            info.test = L"模拟输入失败，控制已关闭，请检查掌机日志";
                            info.shortResult = L"按键失败";
                            info.showUntil = GetTickCount64() + 5000;
                        }
                        if (op == VL_HELLO || op == VL_PING || op == VL_KEYS || vl_axes_op(op))
                            info.roundTrip = int(clockMs() - before);
                        info.online = true;
                        ++info.replies;
                        info.brief = info.port + L" · " + to_wstring(info.roundTrip) + L" ms";
                        info.detail = L"双向通信正常，回包 " + to_wstring(info.replies) + L" 次";
                        if (op == VL_DOWN || op == VL_DOWN_DIAG)
                        {
                            switch (response.raw[12])
                            {
                            case 0:
                                info.shortResult = L"↓ 已回包";
                                info.test = L"旧插件已回包，无法回读系统按键";
                                break;
                            case VL_SEEN:
                                info.shortResult = L"↓ 已读到";
                                info.test = L"指令已回包，系统采样读到 ↓";
                                break;
                            case VL_API_ERROR:
                                info.shortResult = L"↓ 模拟失败";
                                info.test = L"指令已回包，模拟接口报错，详见掌机日志";
                                break;
                            case VL_UNSEEN:
                                info.shortResult = L"↓ 未读到";
                                info.test = L"指令已回包，系统采样未见 ↓";
                                break;
                            default:
                                info.shortResult = L"↓ 无采样";
                                info.test = L"指令已回包，未获得有效系统采样";
                                break;
                            }
                            info.showUntil = GetTickCount64() + 5000;
                        }
                        publish(info);
                        {
                            unique_lock l(guard);
                            auto now = GetTickCount64();
                            ULONGLONG delay = op == VL_SAMPLE && busy() ? 0 : busy() ? 12 : 100;
                            if (info.dock && (dock.sent || dock.restoring))
                                delay = min(delay, dock.next > now ? dock.next - now : 0ULL);
                            if (!keys.queue.empty())
                                delay = min(delay, keys.due > now ? keys.due - now : 0ULL);
                            wake.wait_for(l, chrono::milliseconds(delay), [&] {
                                return (info.dock && dock.due(GetTickCount64(), uiTick)) || stop.stop_requested() ||
                                       (pending && !busy()) || changed || touch.ready(GetTickCount64()) ||
                                       keys.ready(GetTickCount64());
                            });
                        }
                    }
                    if (!failed && seq)
                        serial.writePacket(vl_packet(VL_BYE, session, ++seq, 0));
                }
            }
            pause(stop, 90);
        }
    }

  public:
    bool enabled() const
    {
        return worker.joinable();
    }
    void start()
    {
        if (!enabled())
        {
            pending = false;
            worker = jthread([this](stop_token stop) { run(stop); });
        }
    }
    void stop()
    {
        worker.request_stop();
        wake.notify_all();
        worker = {};
        pending = false;
        publish(Info{});
    }
    Info read()
    {
        lock_guard l(guard);
        return status;
    }
    void heartbeat(bool inspect = false, bool useDirect = false)
    {
        lock_guard l(guard);
        inspectAxes = inspect;
        direct = useDirect;
        uiTick = GetTickCount64();
    }
    bool keyboard()
    {
        lock_guard l(guard);
        return armed;
    }
    bool gamepad()
    {
        lock_guard l(guard);
        return pad;
    }
    bool pointer()
    {
        lock_guard l(guard);
        return mouse;
    }
    void toggleDevice(bool isMouse)
    {
        lock_guard l(guard);
        if (!status.online || !status.extended)
            return;
        cancelAll();
        pending = false;
        uiTick = GetTickCount64();
        if (isMouse)
            mouse = !mouse;
        else
        {
            pad = !pad;
            armed = false;
        }
        wake.notify_one();
    }
    void power(uint8_t flags)
    {
        lock_guard l(guard);
        if (!status.dock || !status.online)
            return;
        if (dock.power != flags)
        {
            dock.power = flags;
            wake.notify_one();
        }
    }
    void homeKey(bool down)
    {
        lock_guard l(guard);
        if (!status.dock || !status.online)
            return;
        dock.press(dock.home, down, GetTickCount64());
        wake.notify_one();
    }
    void pulsePS(bool longPress)
    {
        lock_guard l(guard);
        if (!status.dock || !status.online)
            return;
        dock.until = GetTickCount64() + (longPress ? 1800 : 120);
        wake.notify_one();
    }
    void padState(uint16_t mask, uint32_t value, bool chord = false)
    {
        lock_guard l(guard);
        if (!pad)
            return;
        if (status.dock)
            dock.press(dock.chord, chord, GetTickCount64());
        keys.push(mask);
        changed |= axes != value;
        axes = value;
        wake.notify_one();
    }
    void contact(uint32_t xy)
    {
        lock_guard l(guard);
        if (!mouse)
            return;
        touch.update(xy);
        wake.notify_one();
    }
    bool toggleGal()
    {
        lock_guard l(guard);
        cancelAll();
        pad = false;
        uiTick = GetTickCount64();
        armed = !armed && status.online && status.gal;
        pending = false;
        wake.notify_one();
        return armed;
    }
    void buttons(uint16_t mask)
    {
        lock_guard l(guard);
        if (!armed)
            return;
        keys.push(mask);
        wake.notify_one();
    }
    void disarm()
    {
        lock_guard l(guard);
        pending = false;
        armed = pad = mouse = false;
        dock.power = 0;
        cancelAll();
        wake.notify_one();
    }
    void neutral()
    {
        lock_guard l(guard);
        cancelAll();
        wake.notify_one();
    }
    void down()
    {
        lock_guard l(guard);
        if (status.online)
        {
            status.test = L"等待测试回包";
            pending = true;
            wake.notify_one();
        }
    }
};
inline Client link;
} // namespace inputlink