#include <psp2kern/kernel/modulemgr.h>
#include <psp2kern/kernel/threadmgr.h>
#include <psp2kern/kernel/cpu.h>
#include <psp2kern/udcd.h>
#include <psp2kern/ctrl.h>
#include <psp2kern/io/fcntl.h>
#include <taihen.h>
#include <stdatomic.h>
#include "../shared/link.h"

int module_get_export_func(SceUID, const char *, uint32_t, uint32_t, uintptr_t *);
typedef int (*GetEndpoints)(SceUdcdEndpoint **, SceUdcdEndpoint **);
typedef int (*IsConnected)(void);
static GetEndpoints endpoints;
static IsConnected connected;
static SceUdcdEndpoint *out_ep, *in_ep;
static SceUdcdDeviceRequest rx, tx;
static uint8_t incoming[512] __attribute__((aligned(64)));
static uint8_t outgoing[64] __attribute__((aligned(64)));
static atomic_int rx_busy, tx_busy;
static VLParser parser;
static VLState link_state;

static void received(SceUdcdDeviceRequest *request)
{
    (void)request;
    atomic_store(&rx_busy, 0);
}
static void sent(SceUdcdDeviceRequest *request)
{
    (void)request;
    atomic_store(&tx_busy, 0);
}
static void milestone(const char *, int);
static int press_down(void)
{
    // One request, two sampling paths. Never resend a press while waiting for readback.
    static unsigned diagnostics;
    int rc = ksceCtrlSetButtonEmulation(0, 3, SCE_CTRL_DOWN, SCE_CTRL_DOWN, 9);
    int result = VL_NO_SAMPLE;
    if (rc < 0)
        result = VL_API_ERROR;
    else
        for (int i = 0; i < 8; i++)
        {
            ksceKernelDelayThread(6000);
            SceCtrlData pad = {0};
            int n = ksceCtrlPeekBufferPositive(0, &pad, 1);
            if (n < 0)
                rc = n;
            if (n <= 0)
                continue;
            result = VL_UNSEEN;
            if (pad.buttons & SCE_CTRL_DOWN)
            {
                result = VL_SEEN;
                break;
            }
        }
    if (diagnostics < 4)
    {
        diagnostics++;
        char line[] = "DOWN status=0 rc=0x00000000\n";
        line[12] = (char)('0' + result);
        for (unsigned i = 0; i < 8; i++)
            line[19 + i] = "0123456789ABCDEF"[((uint32_t)rc >> (28 - i * 4)) & 15];
        milestone(line, SCE_O_APPEND);
    }
    return result;
}
static uint32_t now_ms(void)
{
    return (uint32_t)(ksceKernelGetSystemTimeWide() / 1000);
}
static int resolve(void)
{
    uintptr_t a = 0, b = 0;
    if (module_get_export_func(KERNEL_PID, "vitastream", 0xe3e46d90, 0x0f80e8d3, &a) < 0 ||
        module_get_export_func(KERNEL_PID, "vitastream", 0xe3e46d90, 0x2e9897f1, &b) < 0 || !a || !b)
        return 0;
    endpoints = (GetEndpoints)a;
    connected = (IsConnected)b;
    return endpoints(&out_ep, &in_ep) >= 0 && out_ep && in_ep;
}
// Log each milestone once per boot, only the first four manual tests have a diagnostic result.
static void milestone(const char *text, int flags)
{
    SceUID file = ksceIoOpen("ux0:data/vitalink_input.log", SCE_O_WRONLY | SCE_O_CREAT | flags, 6);
    if (file >= 0)
    {
        ksceIoWrite(file, text, strlen(text));
        ksceIoClose(file);
    }
}
_Static_assert((SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_CIRCLE | SCE_CTRL_CROSS |
                SCE_CTRL_TRIANGLE | SCE_CTRL_SQUARE | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START |
                SCE_CTRL_SELECT) == VL_ALLOWED,
               "Unexpected Vita button layout");
_Static_assert(SCE_CTRL_L1 == 0x400 && SCE_CTRL_R1 == 0x800, "Unexpected Ext2 layout");
static uint16_t held;
static uint8_t readback;
static void sample_shoulders(uint16_t next)
{
    if (held & 0x300)
    {
        SceCtrlData sample = {0};
        if (ksceCtrlPeekBufferPositive(0, &sample, 1) > 0)
        {
            if ((held & 0x100) && (sample.buttons & 0x500))
                readback |= VL_LEFT_SEEN;
            if ((held & 0x200) && (sample.buttons & 0xa00))
                readback |= VL_RIGHT_SEEN;
        }
    }
    if ((next & 0x100) && !(held & 0x100))
        readback &= ~VL_LEFT_SEEN;
    if ((next & 0x200) && !(held & 0x200))
        readback &= ~VL_RIGHT_SEEN;
}
static uint32_t renewed;
static int set_keys(uint16_t mask, uint32_t now)
{
    // A finite lease also expires if this thread or the USB transport stops.
    if (!mask && !held)
        return 0;
    sample_shoulders(mask);
    uint16_t bits = vl_emulated(mask);
    int rc = ksceCtrlSetButtonEmulation(0, 3, bits, bits, mask ? 6 : 1);
    held = rc < 0 ? 0 : mask;
    renewed = now;
    return rc;
}
#include "touch.h"
#include "analog.h"
#include "dock.h"
static uint32_t sticks = VL_CENTER;
static int apply_inputs(uint16_t mask, uint32_t axes, uint32_t point, uint32_t now)
{
    if (axes == VL_CENTER)
        set_direct(VL_CENTER);
    int rc = set_keys(mask, now);
    if (axes != VL_CENTER || sticks != VL_CENTER)
    {
        uint8_t x = axes, y = axes >> 8, u = axes >> 16, v = axes >> 24;
        int ar = ksceCtrlSetAnalogEmulation(0, 3, x, y, u, v, x, y, u, v, axes == VL_CENTER ? 1 : 6);
        if (ar < 0)
            rc = -1;
        sticks = axes;
    }
    renewed = now;
    set_touch(point);
    return rc;
}
static int worker(SceSize n, void *arg)
{
    (void)n;
    (void)arg;
    ksceKernelDelayThread(20000000);
    milestone("VitaLinkInput 0.9.3 started\n", SCE_O_TRUNC);
    while (!resolve())
        ksceKernelDelayThread(1000000);
    milestone("Serial exports resolved\n", SCE_O_APPEND);
    int attached = 0, queued = 0, answered = 0;
    int reading = 0, was_connected = 0;
    uint32_t sent_at = 0;
    for (;;)
    {
        dock_tick(now_ms());
        if (!connected())
        {
            apply_inputs(0, VL_CENTER, 0, 0);
            if (was_connected)
            {
                dock_command(0, now_ms());
                memset(&link_state, 0, sizeof(link_state));
                parser.used = 0;
                was_connected = 0;
            }
            reading = 0;
            ksceKernelDelayThread(50000);
            continue;
        }
        was_connected = 1;
        if (!attached)
        {
            milestone("USB attached\n", SCE_O_APPEND);
            attached = 1;
        }
        uint32_t now = now_ms();
        if ((held || sticks != VL_CENTER || atomic_load(&contact)) && now - renewed >= VL_LEASE)
            apply_inputs(0, VL_CENTER, 0, now);
        if (vl_expire(&link_state, now))
        {
            dock_command(0, now);
            parser.used = 0;
        }
        if (atomic_load(&tx_busy))
        {
            if (now - sent_at > 500)
            {
                ksceUdcdReqCancelAll(in_ep);
                sent_at = now;
            }
            ksceKernelDelayThread(2000);
            continue;
        }
        if (atomic_load(&rx_busy))
        {
            ksceKernelDelayThread(2000);
            continue;
        }
        if (reading)
        {
            reading = 0;
            if (rx.returnCode >= 0 && rx.transmitted > 0 && rx.transmitted <= (int)sizeof(incoming))
            {
                ksceKernelDcacheInvalidateRange(incoming, sizeof(incoming));
                VLPacket frame, reply;
                int have = 0;
                for (int i = 0; i < rx.transmitted; i++)
                {
                    if (vl_feed(&parser, incoming[i], &frame) &&
                        vl_accept(&link_state, &frame, now, press_down, &reply))
                    {
                        uint8_t op = frame.raw[3];
                        if (op == VL_KEYS || vl_axes_op(op))
                        {
                            int rc = apply_inputs(vl_mask(&frame), vl_axes_op(op) ? vl_read(frame.raw + 14) : VL_CENTER,
                                                  vl_axes_op(op) ? vl_read(frame.raw + 18) : 0, now);
                            if (rc >= 0)
                                set_direct(op == VL_DIRECT ? sticks : VL_CENTER);
                            if (rc < 0)
                                apply_inputs(0, VL_CENTER, 0, now);
                            reply = vl_packet(op | VL_ACK, link_state.session, link_state.seq,
                                              rc < 0 ? VL_API_ERROR
                                                     : (vl_axes_op(op) ? (readback | atomic_load(&touch_flags)) : 0));
                        }
                        else if (op == VL_PING)
                            reply = vl_packet(VL_PING | VL_ACK, link_state.session, link_state.seq, VL_SAMPLE_CAP);
                        else if (op == VL_SAMPLE)
                        {
                            SceCtrlData data = {0};
                            int valid = ksceCtrlPeekBufferPositive(0, &data, 1) > 0;
                            uint32_t sample = (uint32_t)data.lx | ((uint32_t)data.ly << 8) | ((uint32_t)data.rx << 16) |
                                              ((uint32_t)data.ry << 24);
                            reply = vl_sample_reply(link_state.session, link_state.seq,
                                                    (valid ? VL_AXIS_VALID : 0) | atomic_load(&direct_flags), sticks,
                                                    sample);
                        }
                        else if (op == VL_DOCK)
                        {
                            uint8_t state = dock_command(frame.raw[12], now);
                            reply = vl_packet(VL_DOCK | VL_ACK, link_state.session, link_state.seq, state);
                        }
                        else if (op == VL_HELLO || op == VL_BYE)
                        {
                            dock_command(0, now);
                            apply_inputs(0, VL_CENTER, 0, now);
                        }
                        have = 1;
                    }
                }
                if (have && connected())
                {
                    memcpy(outgoing, reply.raw, vl_size(&reply));
                    ksceKernelDcacheCleanRange(outgoing, sizeof(outgoing));
                    memset(&tx, 0, sizeof(tx));
                    tx.endpoint = in_ep;
                    tx.data = outgoing;
                    tx.size = vl_size(&reply);
                    tx.onComplete = sent;
                    atomic_store(&tx_busy, 1);
                    sent_at = now;
                    if (ksceUdcdReqSend(&tx) < 0)
                        atomic_store(&tx_busy, 0);
                    else if (!answered)
                    {
                        answered = 1;
                        milestone("First reply queued\n", SCE_O_APPEND);
                    }
                }
            }
            else
            {
                parser.used = 0;
                ksceKernelDelayThread(10000);
            }
        }
        if (!connected())
            continue;
        memset(&rx, 0, sizeof(rx));
        rx.endpoint = out_ep;
        rx.data = incoming;
        rx.size = sizeof(incoming);
        rx.onComplete = received;
        ksceKernelDcacheCleanInvalidateRange(incoming, sizeof(incoming));
        atomic_store(&rx_busy, 1);
        if (ksceUdcdReqRecv(&rx) < 0)
        {
            atomic_store(&rx_busy, 0);
            ksceKernelDelayThread(50000);
        }
        else
        {
            reading = 1;
            if (!queued)
            {
                queued = 1;
                milestone("Receive queued\n", SCE_O_APPEND);
            }
        }
    }
    return 0;
}
int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));
int module_start(SceSize n, const void *arg)
{
    (void)n;
    (void)arg;
    SceUID id = ksceKernelCreateThread("VitaLinkRx", worker, 0x60, 0x3000, 0, 0, NULL);
    if (id < 0)
        return SCE_KERNEL_START_FAILED;
    if (ksceKernelStartThread(id, 0, NULL) < 0)
    {
        ksceKernelDeleteThread(id);
        return SCE_KERNEL_START_FAILED;
    }
    return SCE_KERNEL_START_SUCCESS;
}
// The USB controller can own requests whose callbacks live in this module.
// Require a reboot to remove it instead of allowing unsafe live unloading.
int module_stop(SceSize n, const void *arg)
{
    (void)n;
    (void)arg;
    return SCE_KERNEL_STOP_FAIL;
}