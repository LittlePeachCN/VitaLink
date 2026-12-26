#pragma once
#include <deque>
#include <mmsystem.h>
using Millis = long long;
Millis clockMs()
{
    static const auto freq = []() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f.QuadPart;
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (t.QuadPart / freq) * 1000 + (t.QuadPart % freq) * 1000 / freq;
}
// Queue only when video needs to wait. Discard superseded frames, including after a UI stall.
struct VideoQueue
{
    struct Item
    {
        Millis arrival;
        Bytes pixels;
    };
    deque<Item> frames;
    void push(Millis t, Bytes &b, int wait)
    {
        if (!wait)
            frames.clear();
        while (frames.size() >= 20)
            frames.pop_front();
        frames.push_back({t, move(b)});
    }
    void pull(Millis now, int wait, Bytes &b)
    {
        while (!frames.empty() && frames.front().arrival + wait <= now)
        {
            b.swap(frames.front().pixels);
            frames.pop_front();
        }
    }
};
struct AudioTiming
{
    double smoothed = 0;
    int estimate(Millis now, UINT64 timestamp, UINT32 padding)
    {
        // WASAPI reports first sample position as QPC in 100 ns units.
        auto age = now - static_cast<Millis>(timestamp / 10000);
        if (!timestamp || age < 0 || age > 150)
            age = 10;
        double ms = clamp(double(age) + padding / 48.0, 0.0, 60.0);
        smoothed = smoothed ? smoothed * 0.9 + ms * 0.1 : ms;
        return int(round(smoothed));
    }
};
// Keep a 150 ms history of stereo PCM. Store silence on mute so it cannot replay later.
struct AudioDelay
{
    static constexpr size_t length = 150 * 48 + 1;
    vector<UINT32> ring = vector<UINT32>(length);
    size_t pos = 0;
    bool dirty = false;
    void reset()
    {
        if (dirty)
            fill(ring.begin(), ring.end(), 0);
        dirty = false;
    }
    void process(BYTE *pcm, UINT32 frames, int ms, bool silent)
    {
        dirty = true;
        size_t shift = size_t(ms) * 48;
        for (UINT32 f = 0; f < frames; ++f)
        {
            UINT32 value = 0;
            if (!silent)
                memcpy(&value, pcm + 4 * f, 4);
            ring[pos] = value;
            if (shift || silent)
                memcpy(pcm + 4 * f, &ring[(pos + length - shift) % length], 4);
            pos = (pos + 1) % length;
        }
    }
};
