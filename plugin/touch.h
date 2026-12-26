#pragma once
#include <psp2kern/kernel/sysmem/data_transfers.h>
#include <psp2/touch.h>
static atomic_uint contact, touch_flags;
static tai_hook_ref_t refs[8];

// Only write empty front samples. Driver buffers are kernel-owned, unlike syscall buffers.
static int touch_result(int n, int port, SceTouchData *data, int count, int user)
{
    unsigned value = atomic_load(&contact);
    if (port || !value || !data || n <= 0 || n > count || n > 64)
        return n;
    unsigned flags = VL_TOUCH_READ;
    unsigned xy = (value & 0xffffffu) - 1;
    SceTouchReport r = {.id = (uint8_t)(value >> 24), .force = 64, .x = xy & 2047, .y = xy >> 11};
    uint32_t state = 0;
    if (user)
    {
        ENTER_SYSCALL(state);
    }
    for (int i = 0; i < n; i++)
    {
        SceTouchData local;
        SceTouchData *dest = data + i;
        if (user)
        {
            if (ksceKernelCopyFromUser(&local, dest, sizeof(local)) < 0)
            {
                flags |= VL_TOUCH_COPY;
                break;
            }
            dest = &local;
        }
        if (dest->reportNum)
        {
            flags |= VL_TOUCH_PHYSICAL;
            continue;
        }
        dest->report[0] = r;
        dest->reportNum = 1;
        if (user && ksceKernelCopyToUser(data + i, dest, sizeof(local)) < 0)
        {
            flags |= VL_TOUCH_COPY;
            break;
        }
        flags |= VL_TOUCH_WRITTEN;
    }
    if (user)
    {
        EXIT_SYSCALL(state);
    }
    if (atomic_load(&contact) == value)
        atomic_fetch_or(&touch_flags, flags);
    return n;
}
#define SIMPLE(i, user)                                                                                                \
    static int handler##i(int p, SceTouchData *d, int c)                                                               \
    {                                                                                                                  \
        int n = TAI_CONTINUE(int, refs[i], p, d, c);                                                                   \
        return touch_result(n, p, d, c, user);                                                                         \
    }
#define REGION(i, user)                                                                                                \
    static int handler##i(int p, SceTouchData *d, int c, int region)                                                   \
    {                                                                                                                  \
        int n = TAI_CONTINUE(int, refs[i], p, d, c, region);                                                           \
        return touch_result(n, p, d, c, user);                                                                         \
    }
SIMPLE(0, 0)
SIMPLE(1, 0)
REGION(2, 0)
REGION(3, 0)
SIMPLE(4, 1)
SIMPLE(5, 1)
REGION(6, 1)
REGION(7, 1)
static void set_touch(uint32_t point)
{
    static int installed = 0;
    static unsigned id = 64;
    if (!point)
    {
        atomic_store(&contact, 0);
        return;
    }
    if (!installed)
    {
        const uint32_t nids[] = {0xBAD1960B, 0x70C8AACE, 0x9B3F7207, 0x9A91F624,
                                 0xFF082DF0, 0x169A1D58, 0x2CF6D7E2, 0x9F0ACAF9};
        const void *handlers[] = {handler0, handler1, handler2, handler3, handler4, handler5, handler6, handler7};
        unsigned total = 0;
        char line[] = "Touch driver=0 user=0\n";
        for (int i = 0; i < 8; i++)
        {
            if (taiHookFunctionExportForKernel(KERNEL_PID, &refs[i], "SceTouch", i < 4 ? 0xA4A7DAFC : 0x3E4F4A81,
                                               nids[i], handlers[i]) >= 0)
            {
                total++;
                line[i < 4 ? 13 : 20]++;
            }
        }
        installed = total ? 1 : -1;
        milestone(line, SCE_O_APPEND);
    }
    if (installed < 0)
    {
        atomic_store(&touch_flags, VL_TOUCH_MISSING);
        return;
    }
    if (!atomic_load(&contact))
    {
        id = 64 + ((id + 1) & 31);
        atomic_store(&touch_flags, 0);
    }
    atomic_store(&contact, point | (id << 24));
}
