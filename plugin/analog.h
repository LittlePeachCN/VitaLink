#pragma once
#include <stddef.h>
// Apply only the active remote stick to successful user-mode reads on port 0.
// Do not change the raw kernel samples used for diagnostics.
_Static_assert(offsetof(SceCtrlData, ry) == offsetof(SceCtrlData, lx) + 3, "Vita analog layout");
static tai_hook_ref_t analog_refs[12];
static atomic_uint direct_axes = VL_CENTER, direct_time, direct_flags;
static int analog_result(int n, int port, SceCtrlData *data, int count)
{
    unsigned axes = atomic_load(&direct_axes);
    if (axes == VL_CENTER || port != 0 || !data || n < 1 || n > count || n > 64)
        return n;
    int left = (axes & 0xffff) != 0x8080, right = (axes >> 16) != 0x8080;
    unsigned offset = left ? 0 : 2, bytes = left && right ? 4 : 2;
    unsigned state = 0, flag = VL_AXIS_WRITTEN;
    ENTER_SYSCALL(state);
    if (now_ms() - atomic_load(&direct_time) >= VL_LEASE)
    {
        EXIT_SYSCALL(state);
        return n;
    }
    for (int i = 0; i < n; i++)
    {
        if (ksceKernelCopyToUser((uint8_t *)&data[i] + offsetof(SceCtrlData, lx) + offset,
                                 (const uint8_t *)&axes + offset, bytes) < 0)
        {
            flag = VL_AXIS_FAILED;
            break;
        }
    }
    EXIT_SYSCALL(state);
    if (atomic_load(&direct_axes) == axes)
        atomic_fetch_or(&direct_flags, flag);
    return n;
}
#define ANALOG(i)                                                                                                      \
    static int axis##i(int port, SceCtrlData *data, int count)                                                         \
    {                                                                                                                  \
        int n = TAI_CONTINUE(int, analog_refs[i], port, data, count);                                                  \
        return analog_result(n, port, data, count);                                                                    \
    }
ANALOG(0)
ANALOG(1)
ANALOG(2)
ANALOG(3)
ANALOG(4)
ANALOG(5)
ANALOG(6)
ANALOG(7)
ANALOG(8)
ANALOG(9)
ANALOG(10)
ANALOG(11)
#undef ANALOG
static void set_direct(unsigned axes)
{
    static int installed;
    if (axes != VL_CENTER && !installed)
    {
        // SceCtrl user exports in the VitaSDK 3.60 database.
        const uint32_t nids[] = {0xA9C3CED6, 0x15F81E8C, 0xA59454D3, 0x860BF292, 0x67E7AB83, 0xC4226A3E,
                                 0xE2D99296, 0xA7178860, 0x104ED1A7, 0x81A89660, 0x15F96FB0, 0x27A0C5FB};
        const void *handlers[] = {axis0, axis1, axis2, axis3, axis4, axis5, axis6, axis7, axis8, axis9, axis10, axis11};
        for (int i = 0; i < 12; i++)
            if (taiHookFunctionExportForKernel(KERNEL_PID, &analog_refs[i], "SceCtrl", 0xD197E3C7, nids[i],
                                               handlers[i]) >= 0)
                installed++;
        if (!installed)
            installed = -1;
    }
    if (axes == VL_CENTER || atomic_load(&direct_axes) == VL_CENTER)
        atomic_store(&direct_flags, axes != VL_CENTER && installed < 0 ? VL_AXIS_FAILED : 0);
    atomic_store(&direct_time, now_ms());
    atomic_store(&direct_axes, installed > 0 ? axes : VL_CENTER);
}
