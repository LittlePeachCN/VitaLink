#pragma once
namespace inputlink
{
inline bool verifyDisarm()
{
    Client c;
    c.status.online = c.status.extended = c.status.gal = true;
    c.toggleDevice(false);
    c.toggleDevice(true);
    c.padState(0x510, 0xffffffffu);
    c.contact(5);
    if (c.keys.take(1) != 0x510 || c.touch.take(1) != 5)
        return false;
    c.padState(0x20, 0x12345678);
    c.contact(29);
    c.disarm();
    if (c.gamepad() || c.pointer() || c.keyboard() || c.axes != VL_CENTER || c.keys.take(2) || c.touch.take(2) ||
        !c.keys.queue.empty() || !c.touch.queue.empty())
        return false;
    c.toggleGal();
    c.buttons(0x10);
    c.disarm();
    return !c.keyboard() && !c.keys.take(500);
}
} // namespace inputlink
void recoveryTests(ofstream &log)
{
    using namespace reconnect;
    Device camera{L"VitaStream", L"v1"}, mic{L"Line (VitaStream)", L"a1"};
    Device other{L"Webcam", L"v0"}, otherAudio{L"Microphone", L"a0"};
    Device second{L"VitaStream", L"v2"}, newMic{L"Line (VitaStream)", L"a2"};
    if (match(camera, {other}) != -1 || match(mic, {otherAudio}) != -1 || match(camera, {other, second}) != 1 ||
        match(camera, {second, {L"VitaStream", L"v3"}}) != -1 || match(camera, {second, camera}) != 1 ||
        match(other, {camera}) != -1 || match(Device{}, {mic}) != -1)
        throw E_FAIL;
    if (!inputlink::verifyDisarm())
        throw E_FAIL;
    auto probe = async(launch::async, scan, generation, true, true);
    auto discovered = probe.get();
    if (!discovered.video || discovered.generation != generation || (!videoList.empty() && discovered.videos.empty()) ||
        (!audioList.empty() && discovered.audios.empty()))
        throw E_FAIL;
    log << "Recovery: background enumeration, pad/keyboard/touch release and queued input cancellation OK" << endl;
    Retry retry;
    for (ULONGLONG d : {500ULL, 1000ULL, 2000ULL, 4000ULL, 4000ULL})
    {
        retry.schedule(100);
        if (retry.ready(99 + d) || !retry.ready(100 + d))
            throw E_FAIL;
    }
    log << "Recovery: ID priority, unique Vita fallback, no unrelated devices, capped backoff OK" << endl;
    auto oldVideo = videoList, oldAudio = audioList;
    int videoIndex = vid, audioIndex = aud;
    auto originalMode = mode;
    int level = stream.volume.load(), quality = enhancement;
    connectDevice(true);
    tick();
    if (!visible)
        throw E_FAIL;
    demo = false;
    session.begin(camera, mic);
    session.firstFrame();
    for (unsigned i = 0; i < 25; i++)
    {
        stream.status(L"USB removed");
        tick();
        if (!active || visible || !session.waiting() || stream.packets || stream.count)
            throw E_FAIL;
        resumeScan({generation, true, {other}, {otherAudio}}, 1000);
        if (!session.picture.due)
            throw E_FAIL;
        resumeScan({generation, true, {other, second}, {otherAudio}}, 2000);
        if (session.picture.due || !session.sound.due || vid != 1 || !session.waiting())
            throw E_FAIL;
        Bytes frame = testPattern(modes[mode], 1);
        stream.frame(frame, clockMs() - 500);
        tick();
        if (!visible || session.waiting() || !session.sound.due)
            throw E_FAIL;
        resumeScan({generation, false, {}, {otherAudio, newMic}}, 3000);
        stream.packets = 1;
        tick();
        if (session.sound.attempts || !errAudio.empty() || aud != 1)
            throw E_FAIL;
        stream.status(L"Audio removed", true);
        tick();
        if (!visible || !session.sound.due || stream.packets != 0)
            throw E_FAIL;
    }
    if (originalMode != mode || stream.volume != level || quality != enhancement)
        throw E_FAIL;
    log << "Recovery: 25 simulated loss/restore cycles with rendered frames, late audio, audio-only loss and settings "
           "OK"
        << endl;
    stream.status(L"USB removed");
    tick();
    Scan stale{generation, true, {camera}, {mic}};
    SendMessage(win, WM_KEYDOWN, VK_ESCAPE, 0);
    if (!active || !session.waiting() || generation != stale.generation)
        throw E_FAIL;
    click(108);
    if (active || session.waiting() || generation == stale.generation)
        throw E_FAIL;
    connectDevice(true);
    tick();
    demo = false;
    session.begin(camera, {});
    session.firstFrame();
    resumeScan(stale, 0);
    if (vid != 1)
        throw E_FAIL;
    stream.status(L"USB removed");
    tick();
    resumeScan({generation, true, {camera}, {mic}}, 0);
    if (!session.audio.id.empty() || session.sound.attempts)
        throw E_FAIL;
    stream.status(L"Unsupported", false, true);
    tick();
    if (active || session.waiting())
        throw E_FAIL;
    videoList = move(oldVideo);
    audioList = move(oldAudio);
    vid = videoIndex;
    aud = audioIndex;
    log << "Recovery: cancel, stale scan rejection, video-only mode and fatal error stop OK" << endl;
}