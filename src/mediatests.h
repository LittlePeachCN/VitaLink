#pragma once
void mediaTests(ofstream &log)
{
    Mode m = modes[2];
    media::png(L"capture-test.png", m, testPattern(m, 0));
    media::Recorder r;
    r.begin(L"capture-test.mp4", m, true);
    short tone[960];
    for (int n = 0; n < 200; ++n)
    {
        for (int j = 0; j < 480; ++j)
            tone[2 * j] = tone[2 * j + 1] = short(8000 * sin(j * 6.283185307179586 / 48));
        r.push(true, r.start + n * 10, reinterpret_cast<BYTE *>(tone), sizeof(tone));
        for (int f = n * 60 / 100; f < (n + 1) * 60 / 100; ++f)
        {
            auto b = testPattern(m, f);
            r.push(false, r.start + f * 1000 / 60, b.data(), b.size());
        }
        Sleep(10);
    }
    r.stop();
    if (r.job.get() != S_OK)
        throw E_FAIL;
    r.begin(L"silent-test.mp4", modes[0], false);
    for (int i = 0; i < 15; ++i)
    {
        auto b = testPattern(modes[0], i);
        r.push(false, r.start + i * 1000 / 30, b.data(), b.size());
    }
    r.stop();
    if (r.job.get() != S_OK)
        throw E_FAIL;
    for (auto spec : modes)
    {
        Str path = L"stop-test-" + to_wstring(spec.w) + L"-" + to_wstring(spec.fps) + L".mp4";
        auto &session = media::recorder;
        session.begin(path, spec, true);
        for (int i = 0; i < 12; ++i)
        {
            auto frame = testPattern(spec, i);
            session.push(false, session.start + i * 1000 / spec.fps, frame.data(), frame.size());
        }
        stopSession();
        if (session.job.get() != S_OK)
            throw E_FAIL;
    }
    log << "Session stop with audio gaps, 6 modes finalized OK" << endl;
    log << "PNG, MP4 896x504/60 stereo, restart 960x544/30 video only OK" << endl;
}