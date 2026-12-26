#pragma once
#ifndef VL_SIM
#include <psp2kern/kernel/suspend.h>
#endif
// All panel calls run in the receiver thread, never in USB callbacks.
// Driver exports and restore ordering checked against VitaStream v2.5 src/settings.c.
typedef struct
{
    int (*on)(void), (*off)(void), (*get)(void);
    int (*set)(int);
} Panel;
static Panel display;
static int oled, saved, lcd_started, (*wake_display)(void);
static uint32_t last_dock, last_power, last_panel;
static uint8_t policy, ps_down, issues;

#ifndef VL_SIM
static int panel_api(Panel *p, const char *name, uint32_t lib, const uint32_t ids[4])
{
    uintptr_t f[4] = {0};
    for (int i = 0; i < 4; i++)
        if (module_get_export_func(KERNEL_PID, name, lib, ids[i], &f[i]) < 0 || !f[i])
            return 0;
    p->on = (int (*)(void))f[0];
    p->off = (int (*)(void))f[1];
    p->get = (int (*)(void))f[2];
    p->set = (int (*)(int))f[3];
    return 1;
}
static int identify_panel(void)
{
    if (display.get)
        return 1;
    const uint32_t a[] = {0x4C7836C7, 0xBC84602E, 0x43EF811A, 0xF9624C47};
    const uint32_t b[] = {0x5F4124AB, 0x1A0A7519, 0x3A6D6AC3, 0x581D3A87};
    Panel first = {0}, second = {0};
    oled = panel_api(&first, "SceOled", 0x60C7478A, a);
    int lcd = panel_api(&second, "SceLcd", 0xFA916D71, b);
    if (oled == lcd)
        return 0;
    uintptr_t fn = 0;
    if (module_get_export_func(KERNEL_PID, "ScePower", 0x1590166F, 0x3EA75C88, &fn) < 0 || !fn)
        return 0;
    wake_display = (int (*)(void))fn;
    display = oled ? first : second;
    return 1;
}
#else
static int identify_panel(void)
{
    return display.get != nullptr;
}
#endif
static int panel_change(int dark)
{
    if (dark)
    {
        if (!identify_panel())
            return VL_PANEL_ERROR;
        int panelLevel = display.get();
        if (panelLevel < 0)
            return VL_PANEL_ERROR;
        if (!panelLevel)
            return saved ? 0 : VL_EXTERNAL_DARK;
        if (display.off() < 0)
            return VL_PANEL_ERROR;
        if (!saved)
            saved = panelLevel;
        lcd_started = 0;
        return 0;
    }
    if (!saved)
        return 0;
    // OLED brightness transitions include display-on. Retry busy restores on later ticks.
    if (!oled && !lcd_started)
    {
        if (display.on() < 0)
            return VL_PANEL_ERROR;
        lcd_started = 1;
    }
    if (display.set(saved) < 0 || wake_display() < 0 || display.get() <= 0)
        return VL_PANEL_ERROR;
    saved = 0;
    lcd_started = 0;
    return 0;
}
static void ps_button(int press)
{
    if (!press && !ps_down)
        return;
    // Shell-only PS flag. Never expose it in the application mask.
    int rc = ksceCtrlSetButtonEmulation(0, 2, 0, press ? SCE_CTRL_PSBUTTON : 0, press ? 8 : 1);
    ps_down = press && rc >= 0;
    if (rc < 0)
        issues |= VL_PS_ERROR;
    else
        issues &= ~VL_PS_ERROR;
}
static void dock_tick(uint32_t now)
{
    if (now - last_dock >= VL_DOCK_TIMEOUT)
        policy = 0;
    if (ps_down && (!(policy & VL_PS) || now - last_dock >= VL_LEASE))
        ps_button(0);
    if ((policy & VL_AWAKE) && now - last_power >= 800)
    {
        last_power = now;
        int rc = ksceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        int dimResult = ksceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_DIMMING);
        if (rc < 0 || dimResult < 0)
            issues |= VL_POWER_ERROR;
        else
            issues &= ~VL_POWER_ERROR;
    }
    if (!(policy & VL_AWAKE))
        issues &= ~VL_POWER_ERROR;
    int dark = (policy & VL_DARK) && !(issues & VL_POWER_ERROR);
    if (now - last_panel >= 100)
    {
        last_panel = now;
        issues &= ~(VL_PANEL_ERROR | VL_EXTERNAL_DARK);
        issues |= panel_change(dark);
    }
}
static uint8_t dock_command(uint8_t flags, uint32_t now)
{
    if ((policy ^ flags) & VL_DARK)
        last_panel = now - 100;
    if ((policy ^ flags) & VL_AWAKE)
        last_power = now - 800;
    policy = flags;
    last_dock = now;
    ps_button(flags & VL_PS);
    dock_tick(now);
    return (uint8_t)(issues | ((flags & VL_AWAKE) && !(issues & VL_POWER_ERROR) ? VL_AWAKE : 0) |
                     (saved ? VL_DARK : 0) | (ps_down ? VL_PS : 0));
}