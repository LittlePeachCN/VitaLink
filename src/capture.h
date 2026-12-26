class Callback final : public IMFSourceReaderCallback
{
    LONG refs = 1;

  public:
    HANDLE ready = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    Millis arrival = 0;
    HRESULT result = S_OK;
    ComPtr<IMFSample> sample;
    ~Callback()
    {
        if (ready)
            CloseHandle(ready);
    }
    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return InterlockedIncrement(&refs);
    }
    ULONG STDMETHODCALLTYPE Release() override
    {
        auto n = InterlockedDecrement(&refs);
        if (!n)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **pp) override
    {
        if (!pp)
            return E_POINTER;
        *pp = nullptr;
        if (id != IID_IUnknown && id != __uuidof(IMFSourceReaderCallback))
            return E_NOINTERFACE;
        *pp = static_cast<IMFSourceReaderCallback *>(this);
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnReadSample(HRESULT hr, DWORD, DWORD flags, LONGLONG, IMFSample *s) override
    {
        result = (flags &
                  (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED))
                     ? E_FAIL
                     : hr;
        arrival = clockMs();
        sample = s;
        SetEvent(ready);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnEvent(DWORD, IMFMediaEvent *) override
    {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnFlush(DWORD) override
    {
        return S_OK;
    }
};
ComPtr<IMFMediaType> selectMode(IMFSourceReader *r, Mode m)
{
    ComPtr<IMFMediaType> best;
    double distance = 1000;
    for (DWORD i = 0;; i++)
    {
        ComPtr<IMFMediaType> t;
        HRESULT hr = r->GetNativeMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), i, &t);
        if (hr == MF_E_NO_MORE_TYPES)
            break;
        check(hr);
        UINT32 w, h, n, d;
        GUID g;
        if (FAILED(t->GetGUID(MF_MT_SUBTYPE, &g)) || g != MFVideoFormat_NV12 ||
            FAILED(MFGetAttributeSize(t.Get(), MF_MT_FRAME_SIZE, &w, &h)) || int(w) != m.w || int(h) != m.h ||
            FAILED(MFGetAttributeRatio(t.Get(), MF_MT_FRAME_RATE, &n, &d)) || !d)
            continue;
        double diff = abs(double(n) / d - m.fps);
        if (diff < distance)
        {
            best = t;
            distance = diff;
        }
    }
    if (!best)
        throw MF_E_INVALIDMEDIATYPE;
    return best;
}
Bytes unpack(IMFSample *s, Mode m, int pitch)
{
    ComPtr<IMFMediaBuffer> b;
    check(s->ConvertToContiguousBuffer(&b));
    Bytes frame(size_t(m.w) * m.h * 3 / 2);
    ComPtr<IMF2DBuffer> two;
    if (SUCCEEDED(b.As(&two)) && SUCCEEDED(two->ContiguousCopyTo(frame.data(), (DWORD)frame.size())))
        return frame;
    BYTE *p = nullptr;
    DWORD len;
    check(b->Lock(&p, nullptr, &len));
    if (len == frame.size())
        pitch = m.w;
    bool valid = pitch >= m.w && size_t(pitch) * m.h * 3 / 2 <= len;
    if (valid && pitch == m.w)
        memcpy(frame.data(), p, frame.size());
    else if (valid)
        for (int y = 0; y < m.h * 3 / 2; y++)
            memcpy(frame.data() + y * m.w, p + y * pitch, m.w);
    b->Unlock();
    if (!valid)
        throw MF_E_BUFFERTOOSMALL;
    return frame;
}
void capture(stop_token stop, Str id, Mode m)
{
    try
    {
        Apartment apt;
        struct Source
        {
            ComPtr<IMFMediaSource> obj;
            ~Source()
            {
                if (obj)
                    obj->Shutdown();
            }
        } source;
        auto a = videoAttributes();
        check(a->SetString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, id.c_str()));
        check(MFCreateDeviceSource(a.Get(), &source.obj));
        ComPtr<Callback> cb;
        cb.Attach(new Callback);
        if (!cb->ready)
            throw E_FAIL;
        ComPtr<IMFAttributes> opts;
        check(MFCreateAttributes(&opts, 3));
        opts->SetUINT32(MF_LOW_LATENCY, TRUE);
        check(opts->SetUnknown(MF_SOURCE_READER_ASYNC_CALLBACK, cb.Get()));
        check(opts->SetUINT32(MF_READWRITE_DISABLE_CONVERTERS, TRUE));
        ComPtr<IMFSourceReader> r;
        check(MFCreateSourceReaderFromMediaSource(source.obj.Get(), opts.Get(), &r));
        auto t = selectMode(r.Get(), m);
        constexpr DWORD video = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
        check(r->SetCurrentMediaType(video, nullptr, t.Get()));
        int pitch = (int)MFGetAttributeUINT32(t.Get(), MF_MT_DEFAULT_STRIDE, m.w);
        auto last = GetTickCount64();
        while (!stop.stop_requested())
        {
            check(r->ReadSample(video, 0, nullptr, nullptr, nullptr, nullptr));
            while (WaitForSingleObject(cb->ready, 40) != WAIT_OBJECT_0)
            {
                if (stop.stop_requested())
                {
                    r->Flush(video);
                    return;
                }
                if (GetTickCount64() - last > 5000)
                    throw HRESULT_FROM_WIN32(ERROR_TIMEOUT);
            }
            check(cb->result);
            if (!cb->sample)
            {
                if (GetTickCount64() - last > 5000)
                    throw E_FAIL;
                continue;
            }
            auto frame = unpack(cb->sample.Get(), m, pitch);
            cb->sample.Reset();
            stream.frame(frame, cb->arrival);
            last = GetTickCount64();
        }
    }
    catch (HRESULT h)
    {
        stream.status(h == MF_E_INVALIDMEDIATYPE ? L"设备不支持该 NV12 规格，请切换分辨率"
                                                 : L"视频连接失败或已中断  " + errorCode(h),
                      false, h == MF_E_INVALIDMEDIATYPE || h == E_ACCESSDENIED);
    }
}
ComPtr<IAudioClient> audioClient(IMMDevice *d)
{
    ComPtr<IAudioClient> c;
    check(d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &c));
    WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
    check(c->Initialize(AUDCLNT_SHAREMODE_SHARED,
                        AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 600000, 0, &fmt,
                        nullptr));
    return c;
}
struct PlaybackGain
{
    int current = 0;
    // Q0..24000. Ramp over 240 stereo frames (5 ms at 48 kHz).
    bool apply(BYTE *dst, const BYTE *src, UINT32 frames, int percent, bool muted)
    {
        const int target = muted ? 0 : percent * 240;
        if (!target)
        {
            current = 0;
            return false;
        }
        if (current == 24000 && target == current)
        {
            if (dst != src)
                memcpy(dst, src, frames * 4);
            return true;
        }
        for (UINT32 f = 0; f < frames; ++f)
        {
            current += clamp(target - current, -100, 100);
            short pair[2];
            memcpy(pair, src + 4 * f, 4);
            for (auto &s : pair)
                s = static_cast<short>(int(s) * current / 24000);
            memcpy(dst + 4 * f, pair, 4);
        }
        return true;
    }
};
void monitorAudio(stop_token stop, Str id)
{
    try
    {
        Apartment apt;
        auto e = enumerator();
        ComPtr<IMMDevice> mic, speaker;
        check(e->GetDevice(id.c_str(), &mic));
        check(e->GetDefaultAudioEndpoint(eRender, eConsole, &speaker));
        auto input = audioClient(mic.Get()), output = audioClient(speaker.Get());
        ComPtr<IAudioCaptureClient> in;
        ComPtr<IAudioRenderClient> out;
        check(input->GetService(IID_PPV_ARGS(&in)));
        check(output->GetService(IID_PPV_ARGS(&out)));
        UINT32 capacity;
        check(output->GetBufferSize(&capacity));
        check(input->Start());
        PlaybackGain gain;
        auto record = [](BYTE *p, UINT32 frames, DWORD flags, UINT64 stamp) {
            auto now = clockMs(), at = Millis(stamp / 10000);
            if (!stamp || (flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) || at > now || now-at > 150)
                at = now - frames / 48;
            media::recorder.push(true, at, flags & AUDCLNT_BUFFERFLAGS_SILENT ? nullptr : p, frames*4);
        };
        AudioTiming timing;
        AudioDelay delay;
        bool running = false;
        auto last = GetTickCount64();
        while (!stop.stop_requested())
        {
            UINT32 frames = 0;
            check(in->GetNextPacketSize(&frames));
            if (!frames)
            {
                if (GetTickCount64() - last > 5000)
                    throw HRESULT_FROM_WIN32(ERROR_TIMEOUT);
                Sleep(2);
                continue;
            }
            UINT32 used;
            check(output->GetCurrentPadding(&used));
            if (frames > capacity)
                throw E_FAIL;
            if (running && used > 1440 && frames <= 960)
            {
                // Bound backlog after an input burst. Leave larger driver packets intact.
                BYTE *stale;
                DWORD packetFlags;
                UINT64 staleStamp = 0;
                check(in->GetBuffer(&stale, &frames, &packetFlags, nullptr, &staleStamp));
                record(stale, frames, packetFlags, staleStamp);
                check(in->ReleaseBuffer(frames));
                last = GetTickCount64();
                continue;
            }
            if (frames > capacity - used)
            {
                Sleep(2);
                continue;
            }
            BYTE *src, *dst;
            DWORD flags;
            UINT64 stamp = 0;
            check(in->GetBuffer(&src, &frames, &flags, nullptr, &stamp));
            if (flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)
                stamp = 0;
            record(src, frames, flags, stamp);
            stream.audioMs = timing.estimate(clockMs(), stamp, used);
            check(out->GetBuffer(frames, &dst));
            int volume = stream.volume.load(), ms = max(0, stream.offset.load());
            bool silent = stream.mute.load() || volume == 0;
            if (silent || !ms)
                delay.reset();
            if (silent)
                gain.current = 0;
            else if (ms)
            {
                bool empty = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
                if (!empty)
                    memcpy(dst, src, frames * 4);
                delay.process(dst, frames, ms, empty);
                gain.apply(dst, dst, frames, volume, false);
            }
            else
            {
                silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
                if (!silent)
                    gain.apply(dst, src, frames, volume, false);
            }
            check(out->ReleaseBuffer(frames, silent ? AUDCLNT_BUFFERFLAGS_SILENT : 0));
            check(in->ReleaseBuffer(frames));
            if (!running)
            {
                check(output->Start());
                running = true;
            }
            ++stream.packets;
            last = GetTickCount64();
        }
        input->Stop();
        output->Stop();
    }
    catch (HRESULT h)
    {
        stream.audioMs = 0;
        stream.status(L"音频失败  " + errorCode(h), true);
    }
}
