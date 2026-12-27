#pragma once
#include <xinput.h>
#pragma comment(lib, "xinput.lib")
namespace xbox
{
struct State
{
    bool ps = false;
    uint16_t buttons = 0;
    uint32_t axes = VL_CENTER;
    bool neutral() const
    {
        return !ps && !buttons && axes == VL_CENTER;
    }
};
inline bool squareRange = true, direct = false;
inline uint16_t stick(SHORT x, SHORT y, int dead)
{
    double length = hypot(double(x), double(y));
    if (length <= dead)
        return 0x8080;
    // Keep the radial dead zone. Map the outer ring to the Vita's square axis range.
    double radius = min(1., (length - dead) / (32767. - dead));
    double scale = radius / length;
    if (squareRange)
    {
        double major = max(abs(double(x)), abs(double(y)));
        scale = radius / major;
    }
    // Blend only at the outer rim. Saturate both axes within ~12 degrees
    // of a diagonal, with a continuous transition from cardinal directions.
    auto axis = [=](double v) {
        double value = v * scale;
        if (squareRange && radius > .75)
        {
            double rim = clamp((radius - .75) / .16, 0., 1.);
            double ratio = abs(value) / radius;
            // Remove minor cross-axis noise at full travel only. Fade back
            // to normal steering from 4% to 12% of the dominant axis.
            double steer = clamp((ratio - .04) / .08, 0., 1.);
            value *= 1. - rim * (1. - steer * steer * (3. - 2. * steer));
            double weight = clamp((ratio - .45) / .21, 0., 1.);
            weight *= weight * (3. - 2. * weight);
            value += rim * (copysign(1., v) - value) * weight;
        }
        return int(lround(128. + value * (value < 0 ? 128. : 127.)));
    };
    return uint16_t(axis(x) | (axis(-double(y)) << 8));
}
inline State map(const XINPUT_GAMEPAD &p, bool swapAB)
{
    State s;
    auto b = p.wButtons;
    s.ps = (b & XINPUT_GAMEPAD_LEFT_THUMB) && (b & XINPUT_GAMEPAD_RIGHT_THUMB);
    if (b & XINPUT_GAMEPAD_DPAD_UP)
        s.buttons |= 0x10;
    if (b & XINPUT_GAMEPAD_DPAD_DOWN)
        s.buttons |= 0x40;
    if (b & XINPUT_GAMEPAD_DPAD_LEFT)
        s.buttons |= 0x80;
    if (b & XINPUT_GAMEPAD_DPAD_RIGHT)
        s.buttons |= 0x20;
    if ((s.buttons & 0x50) == 0x50)
        s.buttons &= ~0x50;
    if ((s.buttons & 0xa0) == 0xa0)
        s.buttons &= ~0xa0;
    if (b & XINPUT_GAMEPAD_A)
        s.buttons |= uint16_t(swapAB ? 0x2000 : 0x4000);
    if (b & XINPUT_GAMEPAD_B)
        s.buttons |= uint16_t(swapAB ? 0x4000 : 0x2000);
    if (b & XINPUT_GAMEPAD_X)
        s.buttons |= 0x8000;
    if (b & XINPUT_GAMEPAD_Y)
        s.buttons |= 0x1000;
    if (b & XINPUT_GAMEPAD_START)
        s.buttons |= 8;
    if (b & XINPUT_GAMEPAD_BACK)
        s.buttons |= 1;
    if ((b & XINPUT_GAMEPAD_LEFT_SHOULDER) || p.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
        s.buttons |= 0x100;
    if ((b & XINPUT_GAMEPAD_RIGHT_SHOULDER) || p.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
        s.buttons |= 0x200;
    s.axes = stick(p.sThumbLX, p.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) |
             (uint32_t(stick(p.sThumbRX, p.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE)) << 16);
    return s;
}
inline bool swapAB = false, ready = false, drag = false;
inline XINPUT_GAMEPAD previewPad{};
inline int slot = -1;
inline ULONGLONG retry = 0;
inline void release()
{
    previewPad = {};
    ready = false;
    if (drag)
    {
        drag = false;
        if (GetCapture())
            ReleaseCapture();
    }
    gal::release();
}
inline bool poll(bool focused)
{
    auto &link = inputlink::link;
    if (!link.gamepad())
    {
        slot = -1;
        ready = false;
        retry = 0;
        return false;
    }
    if (!focused)
    {
        if (ready)
            release();
        return false;
    }
    XINPUT_STATE raw{};
    bool dirty = false;
    if (slot < 0)
    {
        if (GetTickCount64() < retry)
            return false;
        retry = GetTickCount64() + 750;
        for (DWORD i = 0; i < XUSER_MAX_COUNT; i++)
        {
            XINPUT_CAPABILITIES caps{};
            if (XInputGetCapabilities(i, XINPUT_FLAG_GAMEPAD, &caps) == ERROR_SUCCESS &&
                caps.SubType == XINPUT_DEVSUBTYPE_GAMEPAD && XInputGetState(i, &raw) == ERROR_SUCCESS)
            {
                slot = int(i);
                dirty = true;
                break;
            }
        }
        if (slot < 0)
            return false;
    }
    else if (XInputGetState(DWORD(slot), &raw) != ERROR_SUCCESS)
    {
        slot = -1;
        release();
        retry = GetTickCount64() + 750;
        return true;
    }
    previewPad = raw.Gamepad;
    State s = map(raw.Gamepad, swapAB);
    if (!ready)
    {
        ready = s.neutral();
        return dirty || ready;
    }
    link.padState(s.buttons, s.axes, s.ps);
    return dirty;
}
inline uint32_t project(D3D11_VIEWPORT vp, int x, int y, bool clampDrag)
{
    if (vp.Width < 1 || vp.Height < 1)
        return 0;
    float u = (float(x) + 0.5f - vp.TopLeftX) / vp.Width, v = (float(y) + 0.5f - vp.TopLeftY) / vp.Height;
    if (!clampDrag && (u < 0 || u >= 1 || v < 0 || v >= 1))
        return 0;
    return 1u + unsigned(clamp(int(u * 1920), 0, 1919)) + (unsigned(clamp(int(v * 1088), 0, 1087)) << 11);
}
} // namespace xbox