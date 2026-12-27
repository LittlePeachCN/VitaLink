// Host-side contract test for the optional Vita analog adapter (compile as C11).
#include <assert.h>
#include "../shared/link.h"
typedef struct
{
    uint64_t time;
    uint32_t buttons;
    uint8_t lx, ly, rx, ry, rest[16];
} SceCtrlData;
typedef unsigned atomic_uint;
typedef int tai_hook_ref_t;
static unsigned clock_ms;
static int error;
#define atomic_load(a) (*(a))
#define atomic_store(a, b) (*(a) = (b))
#define atomic_fetch_or(a, b) (*(a) |= (b))
#define now_ms() clock_ms
#define ENTER_SYSCALL(s) ((void)(s))
#define EXIT_SYSCALL(s) ((void)(s))
#define TAI_CONTINUE(t, r, p, d, c) (c)
#define taiHookFunctionExportForKernel(...) 1
static int ksceKernelCopyToUser(void *to, const void *from, unsigned n)
{
    if (error)
        return -1;
    memcpy(to, from, n);
    return 0;
}
#include "../plugin/analog.h"
int main(void)
{
    SceCtrlData samples[2] = {{0}};
    samples[0].buttons = 0x4321;
    samples[0].rx = 20;
    set_direct(0x808080ff);
    axis0(1, samples, 2);
    assert(!samples[0].lx);
    axis0(0, samples, 2);
    assert(samples[0].lx == 255 && samples[0].ly == 128 && samples[0].rx == 20 && samples[1].lx == 255);
    assert(samples[0].buttons == 0x4321 && direct_flags == VL_AXIS_WRITTEN);
    set_direct(0xffff8080);
    axis1(0, samples, 1);
    assert(samples[0].lx == 255 && samples[0].rx == 255 && samples[0].ry == 255 && samples[1].rx == 0);
    set_direct(0x80800000);
    clock_ms += VL_LEASE;
    axis2(0, samples, 1);
    assert(samples[0].lx == 255);
    set_direct(VL_CENTER);
    axis3(0, samples, 1);
    assert(samples[0].lx == 255 && !direct_flags);
    set_direct(0x11223344);
    error = 1;
    axis4(0, samples, 1);
    assert(samples[0].lx == 255 && direct_flags == VL_AXIS_FAILED);
    error = 0;
    axis5(0, samples, 1);
    assert(samples[0].lx == 0x44 && samples[0].ly == 0x33 && samples[0].rx == 0x22 && samples[0].ry == 0x11);
    return 0;
}
