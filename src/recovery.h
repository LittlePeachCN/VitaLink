#pragma once
#include <future>
namespace reconnect
{
inline bool vita(const Device &d)
{
    return isVita(d.name + L" " + d.id);
}
// Device indices change after unplug. Never fall back to the first camera or microphone.
inline int match(const Device &wanted, const vector<Device> &available)
{
    if (wanted.id.empty())
        return -1;
    int candidate = -1;
    for (int i = 0; i < int(available.size()); ++i)
    {
        if (available[i].id == wanted.id)
            return i;
        if (vita(wanted) && vita(available[i]))
            candidate = candidate == -1 ? i : -2;
    }
    return candidate < 0 ? -1 : candidate;
}
struct Retry
{
    unsigned attempts = 0;
    ULONGLONG due = 0;
    void schedule(ULONGLONG now)
    {
        due = now + (500ULL << min(attempts, 3u));
        ++attempts;
    }
    bool ready(ULONGLONG now) const
    {
        return due && now >= due;
    }
};
struct Session
{
    Device video, audio;
    Retry picture, sound;
    bool established = false, restoreFull = false;
    bool waiting() const
    {
        return picture.attempts != 0;
    }
    bool eligible() const
    {
        return established && vita(video);
    }
    void begin(Device v, Device a)
    {
        *this = {};
        video = v;
        audio = a;
    }
    void lost(ULONGLONG now, bool full)
    {
        restoreFull |= full;
        picture.schedule(now);
        sound = {};
    }
    void firstFrame()
    {
        picture = {};
        established = true;
    }
};
struct Scan
{
    unsigned generation = 0;
    bool video = false;
    vector<Device> videos, audios;
};
inline Session session;
inline unsigned generation = 0;
inline future<Scan> task;
inline Scan scan(unsigned token, bool video, bool audio)
{
    Scan result;
    result.generation = token;
    result.video = video;
    try
    {
        Apartment thread;
        if (video)
            result.videos = cameras();
        if (audio)
            result.audios = inputs();
    }
    catch (HRESULT)
    {
    }
    return result;
}
inline void reset()
{
    ++generation;
    session = {};
}
} // namespace reconnect
