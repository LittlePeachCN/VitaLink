#pragma once
namespace mockDock
{
enum
{
    SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND = 1,
    SCE_KERNEL_POWER_TICK_DISABLE_OLED_DIMMING = 6,
    SCE_CTRL_PSBUTTON = 65536
};
inline int level, onCalls, wakes, ticks, failPower, busySet, ps;
inline int ksceKernelPowerTick(int)
{
    ++ticks;
    return failPower;
}
inline int ksceCtrlSetButtonEmulation(int port, int slot, int user, int kernel, int)
{
    if (port || slot != 2 || user || (kernel && kernel != SCE_CTRL_PSBUTTON))
        throw E_FAIL;
    ps = kernel;
    return 0;
}
#define VL_SIM
#include "../plugin/dock.h"
#undef VL_SIM
inline void verify(ofstream &log)
{
    display = {[]() {
                   ++onCalls;
                   return 0;
               },
               []() {
                   level = 0;
                   return 0;
               },
               []() { return level; },
               [](int v) {
                   if (busySet)
                       return -1;
                   level = v;
                   return 0;
               }};
    wake_display = []() {
        ++wakes;
        return 0;
    };
    for (int t = 0; t < 2; t++)
    {
        oled = t;
        level = 77;
        onCalls = wakes = ticks = 0;
        if (dock_command(7, 100) != 7 || level || saved != 77 || !ps || ticks != 2)
            throw E_FAIL;
        dock_tick(220);
        if (ps || level)
            throw E_FAIL;
        for (uint32_t n = 250; n <= 1150; n += 150)
            dock_command(3, n);
        if (ticks < 4 || level)
            throw E_FAIL;
        busySet = 1;
        dock_tick(2000);
        if (!saved || !(issues & VL_PANEL_ERROR))
            throw E_FAIL;
        busySet = 0;
        dock_tick(2110);
        if (level != 77 || saved || onCalls != 1 - t || wakes != 1 || policy)
            throw E_FAIL;
        level = 0;
        if (!(dock_command(3, 2300) & VL_EXTERNAL_DARK))
            throw E_FAIL;
        dock_command(0, 2400);
        if (wakes != 1 || level)
            throw E_FAIL;
        level = 65;
        failPower = -1;
        if (!(dock_command(3, 2500) & VL_POWER_ERROR) || level != 65)
            throw E_FAIL;
        failPower = 0;
        dock_command(0, 2600);
        if (dock_command(3, 0xffffff00u) != 3 || level)
            throw E_FAIL;
        dock_tick(600);
        if (level != 65 || policy)
            throw E_FAIL;
    }
    log << "Dock plugin simulation: OLED/LCD, timeout, restore retry, external dark, PS expiry, power failure, wrap OK"
        << endl;
}
} // namespace mockDock
inline void dockTests(ofstream &log)
{
    mockDock::verify(log);
    VLState state{};
    VLPacket ack{};
    auto hello = vl_packet(VL_HELLO, 50, 1, 0);
    if (!vl_accept(&state, &hello, 1, nullptr, &ack) || ack.raw[12] != VL_BETA2)
        throw E_FAIL;
    for (int i = 0; i < 256; i++)
    {
        auto r = vl_packet(VL_DOCK, 50, state.seq + 1, uint8_t(i));
        bool ok = vl_accept(&state, &r, 2, nullptr, &ack) != 0;
        if (ok != (i == 0 || i == 1 || i == 3 || i == 4 || i == 5 || i == 7))
            throw E_FAIL;
        if (ok && (!vl_matches(&r, &ack) || vl_accept(&state, &r, 2, nullptr, &ack)))
            throw E_FAIL;
    }
    DockState d;
    d.power = 3;
    d.press(d.home, true, 100);
    d.press(d.home, false, 105);
    if (d.take(110, 110) != 7 || d.take(200, 200) != 3)
        throw E_FAIL;
    d.press(d.chord, true, 250);
    if (d.take(1800, 1800) != 7 || d.take(2301, 1800) != 0)
        throw E_FAIL;
    d.release();
    if (d.take(2302, 2302) != 3)
        throw E_FAIL;
    XINPUT_GAMEPAD pad{};
    pad.wButtons = XINPUT_GAMEPAD_LEFT_THUMB;
    if (xbox::map(pad, false).ps)
        throw E_FAIL;
    pad.wButtons |= XINPUT_GAMEPAD_RIGHT_THUMB;
    if (!xbox::map(pad, false).ps || xbox::map(pad, false).neutral())
        throw E_FAIL;
    log << "Dock protocol: all 256 flags, replay rejection, PS tap/hold, Xbox chord, stale UI watchdog OK" << endl;
}
