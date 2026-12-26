#pragma once
// Accessed under the serial client's mutex. PS is never encoded in game button bits.
struct DockState
{
    uint8_t power = 0, sent = 0;
    bool home = false, chord = false, restoring = false;
    ULONGLONG until = 0, next = 0;
    void release()
    {
        home = chord = false;
        until = 0;
    }
    void press(bool &source, bool down, ULONGLONG now)
    {
        if (down && !source)
            until = max(until, now + 90);
        source = down;
    }
    uint8_t requested(ULONGLONG now, ULONGLONG heartbeat) const
    {
        if (now - heartbeat > 500)
            return 0;
        return uint8_t(power | ((home || chord || now < until) ? VL_PS : 0));
    }
    bool due(ULONGLONG now, ULONGLONG heartbeat) const
    {
        auto flags = requested(now, heartbeat);
        return flags != sent || ((flags || restoring) && now >= next);
    }
    uint8_t take(ULONGLONG now, ULONGLONG heartbeat)
    {
        sent = requested(now, heartbeat);
        next = now + ((sent & VL_PS) ? 32 : 180);
        return sent;
    }
};