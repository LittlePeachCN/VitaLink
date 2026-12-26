#pragma once
#include <shlobj.h>
#include <future>
#include <condition_variable>
#include "png.h"
#pragma comment(lib, "shell32.lib")
namespace media
{
inline Str folder()
{
    PWSTR p = nullptr;
    check(SHGetKnownFolderPath(FOLDERID_Videos, KF_FLAG_CREATE, nullptr, &p));
    Str path = Str(p) + L"\\VitaLink";
    CoTaskMemFree(p);
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        throw HRESULT_FROM_WIN32(GetLastError());
    return path;
}
inline Str reserve(const wchar_t *ext)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t date[64];
    swprintf_s(date, L"\\VitaLink-%04d%02d%02d-%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    Str base = folder() + date;
    for (int i = 0;; ++i)
    {
        Str path = base + (i ? L"-" + to_wstring(i) : L"") + ext;
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE)
        {
            CloseHandle(f);
            return path;
        }
        DWORD e = GetLastError();
        if (e != ERROR_FILE_EXISTS)
            throw HRESULT_FROM_WIN32(e);
    }
}
inline void png(const Str &path, Mode m, const Bytes &src)
{
    int n = m.w * m.h;
    if (src.size() != size_t(n * 3 / 2))
        throw E_INVALIDARG;
    Bytes rgba(size_t(n) * 4);
    auto channel = [](int v) { return BYTE(clamp((v + 128) >> 8, 0, 255)); };
    for (int i = 0; i < n; ++i)
    {
        int uv = n + (i / m.w / 2) * m.w + ((i % m.w) & ~1);
        int y = src[i] * 256, u = src[uv] - 128, v = src[uv + 1] - 128;
        rgba[i * 4] = channel(y + 454 * u);
        rgba[i * 4 + 1] = channel(y - 88 * u - 183 * v);
        rgba[i * 4 + 2] = channel(y + 359 * v);
        rgba[i * 4 + 3] = 255;
    }
    savePng(rgba, m.w, m.h, path.c_str());
}
struct Movie
{
    ComPtr<IMFSinkWriter> sink;
    DWORD video = 0, audio = 0;
    Mode mode;
    bool sound;
    Millis last = -1;
    LONGLONG samples = 0;
    Movie(const Str &path, Mode m, bool stereo) : mode(m), sound(stereo)
    {
        check(MFCreateSinkWriterFromURL(path.c_str(), nullptr, nullptr, &sink));
        auto picture = [m](GUID subtype) {
            ComPtr<IMFMediaType> t;
            check(MFCreateMediaType(&t));
            check(t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
            check(t->SetGUID(MF_MT_SUBTYPE, subtype));
            check(t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
            check(MFSetAttributeSize(t.Get(), MF_MT_FRAME_SIZE, m.w, m.h));
            check(MFSetAttributeRatio(t.Get(), MF_MT_FRAME_RATE, m.fps, 1));
            check(MFSetAttributeRatio(t.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1));
            return t;
        };
        auto h264 = picture(MFVideoFormat_H264);
        check(h264->SetUINT32(MF_MT_AVG_BITRATE, clamp(m.w * m.h * m.fps / 4, 2000000, 12000000)));
        check(sink->AddStream(h264.Get(), &video));
        auto pcm = [](bool aac) {
            ComPtr<IMFMediaType> t;
            check(MFCreateMediaType(&t));
            check(t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio));
            check(t->SetGUID(MF_MT_SUBTYPE, aac ? MFAudioFormat_AAC : MFAudioFormat_PCM));
            check(t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2));
            check(t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000));
            check(t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
            check(t->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, aac ? 20000 : 192000));
            if (!aac)
                check(t->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4));
            return t;
        };
        if (sound)
            check(sink->AddStream(pcm(true).Get(), &audio));
        check(sink->SetInputMediaType(video, picture(MFVideoFormat_NV12).Get(), nullptr));
        if (sound)
            check(sink->SetInputMediaType(audio, pcm(false).Get(), nullptr));
        check(sink->BeginWriting());
    }
    void write(DWORD track, const Bytes &data, LONGLONG time, LONGLONG duration)
    {
        ComPtr<IMFSample> s;
        ComPtr<IMFMediaBuffer> buffer;
        check(MFCreateSample(&s));
        check(MFCreateMemoryBuffer(DWORD(data.size()), &buffer));
        BYTE *dst;
        check(buffer->Lock(&dst, nullptr, nullptr));
        memcpy(dst, data.data(), data.size());
        check(buffer->Unlock());
        check(buffer->SetCurrentLength(DWORD(data.size())));
        check(s->AddBuffer(buffer.Get()));
        check(s->SetSampleTime(time));
        check(s->SetSampleDuration(duration));
        check(sink->WriteSample(track, s.Get()));
    }
    void frame(Bytes &b, Millis ms)
    {
        int n = mode.w * mode.h;
        if (b.size() != size_t(n * 3 / 2))
            throw E_INVALIDARG;
        // VitaStream supplies full-range NV12. H.264 playback expects studio range.
        for (int i = 0; i < n; ++i)
            b[i] = BYTE(16 + (219 * b[i] + 127) / 255);
        for (size_t i = n; i < b.size(); ++i)
            b[i] = BYTE(16 + (224 * b[i] + 127) / 255);
        last = max(last + 1, ms);
        write(video, b, last * 10000, 10000000 / mode.fps);
        if (sound && last * 48 > samples + 9600)
            silence(last * 48 - 2400);
    }
    void block(const Bytes &b)
    {
        LONGLONG next = samples + b.size() / 4;
        write(audio, b, samples * 10000000 / 48000, next * 10000000 / 48000 - samples * 10000000 / 48000);
        samples = next;
    }
    void silence(LONGLONG until)
    {
        while (samples < until)
            block(Bytes(size_t(min(4800LL, until - samples)) * 4));
    }
    void packet(Bytes &b, Millis ms)
    {
        // Anchor to the audio device clock. Ignore normal callback jitter.
        LONGLONG target = ms * 48;
        if (!samples || target > samples + 1920)
            silence(target);
        if (target + 1920 < samples)
            b.erase(b.begin(), b.begin() + min(b.size(), size_t(samples - target) * 4));
        if (!b.empty())
            block(b);
    }
    void finish()
    {
        if (last < 0)
            throw MF_E_NO_SAMPLE_TIMESTAMP;
        if (sound)
            silence(last * 48 + 48000 / mode.fps);
        check(sink->Finalize());
    }
};

struct Recorder
{
    struct Item
    {
        bool audio;
        Millis time;
        Bytes data;
    };
    mutex guard;
    condition_variable ready;
    deque<Item> queue;
    atomic_bool running = false;
    bool sound = false, overload = false;
    Millis start = 0;
    size_t queued = 0;
    future<HRESULT> job;
    void stop()
    {
        {
            lock_guard lock(guard);
            running = false;
        }
        ready.notify_one();
    }
    void push(bool audio, Millis time, const BYTE *data, size_t bytes)
    {
        if (!running)
            return;
        lock_guard lock(guard);
        if (!running || time < start || (audio && !sound))
            return;
        if (queued + bytes > 48 * 1024 * 1024 || queue.size() >= 400)
        {
            overload = true;
            running = false;
        }
        else
        {
            Bytes copy(bytes);
            if (data)
                memcpy(copy.data(), data, bytes);
            queue.push_back({audio, time - start, move(copy)});
            queued += bytes;
        }
        ready.notify_one();
    }
    void begin(const Str &path, Mode m, bool stereo)
    {
        if (job.valid())
            throw E_PENDING;
        {
            lock_guard lock(guard);
            start = clockMs();
            sound = stereo;
            overload = false;
            running = true;
        }
        try
        {
            job = async(launch::async, [this, path, m, stereo]() -> HRESULT {
                HRESULT result = S_OK;
                try
                {
                    Apartment apt;
                    Movie movie(path, m, stereo);
                    for (;;)
                    {
                        unique_lock lock(guard);
                        ready.wait(lock, [&] { return !queue.empty() || !running; });
                        if (queue.empty())
                            break;
                        auto item = move(queue.front());
                        queue.pop_front();
                        queued -= item.data.size();
                        lock.unlock();
                        if (item.audio)
                            movie.packet(item.data, item.time);
                        else
                            movie.frame(item.data, item.time);
                    }
                    movie.finish();
                    if (overload)
                        result = S_FALSE;
                }
                catch (HRESULT e)
                {
                    result = e;
                }
                catch (...)
                {
                    result = E_FAIL;
                }
                lock_guard lock(guard);
                running = false;
                queue.clear();
                queued = 0;
                return result;
            });
        }
        catch (...)
        {
            stop();
            throw E_FAIL;
        }
    }
    ~Recorder()
    {
        stop();
    }
};
inline Recorder recorder;
} // namespace media