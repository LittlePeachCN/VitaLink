#pragma once
#include <span>
inline void linkTests(ofstream &log)
{
    using namespace inputlink;
    if (!match(L"USB\\VID_054C&PID_1337&MI_04\\123") || match(L"USB\\VID_054C&PID_1337&MI_00\\123") ||
        match(L"USB\\VID_1234&PID_1337&MI_04\\123") || !portName(L"COM12") || portName(L"COM3:"))
        throw E_FAIL;
    log << "VitaStream interface filter OK. Present port count: " << ports().size() << endl;
    {
        // Exercise the Windows transport on a process-local pipe without touching serial hardware.
        Str name = L"\\\\.\\pipe\\VitaLink-selftest-" + to_wstring(GetCurrentProcessId());
        Serial peer, pc;
        peer.h = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                  PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1,
                                  4096, 4096, 500, nullptr);
        if (peer.h == INVALID_HANDLE_VALUE)
            throw E_FAIL;
        pc.h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pc.h == INVALID_HANDLE_VALUE)
            throw E_FAIL;
        auto command = vl_packet(VL_HELLO, 901, 1, 0);
        auto stale = vl_packet(VL_ACK | VL_HELLO, 900, 1, 0);
        auto expected = vl_packet(VL_ACK | VL_HELLO, 901, 1, 0);
        DWORD bytes = 0;
        if (!peer.writePacket(stale) || !WriteFile(peer.h, expected.raw, 5, &bytes, nullptr) || bytes != 5 ||
            !WriteFile(peer.h, expected.raw + 5, 11, &bytes, nullptr) || bytes != 11)
            throw E_FAIL;
        VLPacket got{}, wire{};
        if (!pc.exchange(command, got, stop_token{}) || memcmp(&expected, &got, VL_BYTES))
            throw E_FAIL;
        if (!ReadFile(peer.h, wire.raw, VL_BYTES, &bytes, nullptr) || bytes != VL_BYTES ||
            memcmp(&command, &wire, VL_BYTES))
            throw E_FAIL;
        auto ext = vl_ext(901, 2, 0x4100, 0x12345678, 1);
        auto extAck = vl_packet(VL_EXT | VL_ACK, 901, 2, 0);
        if (!peer.writePacket(extAck) || !pc.exchange(ext, got, stop_token{}) ||
            !ReadFile(peer.h, wire.raw, VL_LONG, &bytes, nullptr) || bytes != VL_LONG || memcmp(&ext, &wire, VL_LONG))
            throw E_FAIL;
        log << "Win32 I/O pipe test: request, stale ACK rejection and split response OK" << endl;
    }
    VLParser device{}, host{};
    VLState state{};
    static int presses = 0;
    presses = 0;
    auto push = []() -> int {
        ++presses;
        return 0;
    };
    VLPacket request{}, received{}, ack{}, reply{};
    auto exchange = [&](int op, unsigned session, unsigned seq, unsigned now) {
        request = vl_packet((uint8_t)op, session, seq, 0);
        int count = 0;
        for (auto ch : std::span(request.raw, VL_BYTES))
            count += vl_feed(&device, ch, &received);
        if (count != 1)
            throw E_FAIL;
        if (!vl_accept(&state, &received, now, push, &ack))
            return false;
        count = 0;
        for (auto ch : std::span(ack.raw, VL_BYTES))
            count += vl_feed(&host, ch, &reply);
        return count == 1 && vl_matches(&request, &reply);
    };
    auto corrupt = vl_packet(VL_DOWN, 40, 1, 0);
    corrupt.raw[9] ^= 0x20;
    for (auto ch : std::span(corrupt.raw, VL_BYTES))
        if (vl_feed(&device, ch, &received))
            throw E_FAIL;
    if (exchange(VL_DOWN, 1, 1, 0) || !exchange(VL_HELLO, 3, 1, 10) || !exchange(VL_PING, 3, 2, 110) || presses)
        throw E_FAIL;
    if (exchange(VL_DOWN, 4, 3, 115) || !exchange(VL_DOWN, 3, 3, 120) || exchange(VL_DOWN, 3, 3, 125) || presses != 1)
        throw E_FAIL;
    if (vl_expire(&state, 719) || !vl_expire(&state, 720) || exchange(VL_DOWN, 3, 4, 721))
        throw E_FAIL;
    if (!exchange(VL_HELLO, 7, 1, 0xfffffff0) || !exchange(VL_PING, 7, 2, 20) || !exchange(VL_BYE, 7, 3, 40) ||
        state.session)
        throw E_FAIL;
    for (unsigned i = 1; i <= 10000; i++)
        if (!exchange(i == 1 ? VL_HELLO : VL_PING, 10, i, i * 100))
            throw E_FAIL;
    if (presses != 1)
        throw E_FAIL;
    for (int outcome : {VL_API_ERROR, VL_SEEN, VL_UNSEEN, VL_NO_SAMPLE})
    {
        static int value = 0;
        value = outcome;
        auto diag = vl_packet(VL_DOWN_DIAG, 10, state.seq + 1, 0);
        if (!vl_accept(
                &state, &diag, state.last + 1, []() { return value; }, &ack) ||
            ack.raw[12] != outcome || !vl_matches(&diag, &ack))
            throw E_FAIL;
        if (vl_accept(&state, &diag, state.last + 1, push, &ack))
            throw E_FAIL;
    }
    auto query = vl_packet(VL_SAMPLE, 10, state.seq + 1, 0);
    if (!vl_accept(&state, &query, state.last + 1, nullptr, &ack))
        throw E_FAIL;
    for (int valid : {0, 1})
    {
        auto sample = vl_sample_reply(10, state.seq, uint8_t(valid), 0x808080ff, 0x80807dff);
        VLParser reader{};
        int replies = 0;
        for (auto c : sample.raw)
            replies += vl_feed(&reader, c, &reply);
        if (replies != 1 || !vl_matches(&query, &reply) || reply.raw[12] != valid ||
            vl_read(reply.raw + 14) != 0x808080ff || vl_read(reply.raw + 18) != 0x80807dff)
            throw E_FAIL;
        sample.raw[18] ^= 4;
        for (auto c : sample.raw)
            if (vl_feed(&reader, c, &reply))
                throw E_FAIL;
    }
    log << "Stick readback: command vs sample, missing sample and CRC rejection OK" << endl;
    log << "Diagnostic replies and duplicate rejection OK" << endl;
    if (presses != 1)
        throw E_FAIL;
    log << "10000 mock reply cycles, CRC resync, stale/replay rejection, one down pulse, heartbeat timeout, clock wrap "
           "and BYE OK"
        << endl;
}
inline void keyboardTests(ofstream &log)
{
    gal::Keyboard k;
    for (auto &binding : gal::defaults)
    {
        if (!k.event(binding.vk, true, false) || k.state() != binding.button)
            throw E_FAIL;
        k.clear();
    }
    k.event(VK_SPACE, true, false);
    k.event(VK_RETURN, true, false);
    k.event(VK_SPACE, false, false);
    k.event(VK_UP, true, false);
    if (k.state() != 0x2010)
        throw E_FAIL;
    k.event(VK_DOWN, true, false);
    if (k.state() != 0x2000)
        throw E_FAIL;
    k.clear();
    k.event(VK_RETURN, true, true);
    if (k.state())
        throw E_FAIL;
    k.layout.swapOX = true;
    if (!k.layout.assign(0, VK_DOWN) || k.layout.codes[1] != VK_UP || k.layout.assign(0, VK_F8) ||
        k.layout.map('Z') != 0x4000)
        throw E_FAIL;
    wchar_t dir[MAX_PATH]{}, file[MAX_PATH]{};
    if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"VLK", 0, file))
        throw E_FAIL;
    constexpr UINT remappable[] = {'M', 'C', 'V', 'Q', '0', VK_SHIFT, VK_DIVIDE, VK_OEM_PLUS, VK_F3, VK_F9, VK_F11};
    for (UINT key : remappable)
    {
        if (!k.layout.assign(0, key) || !k.event(key, true, false) || k.state() != 0x10 ||
            !k.event(key, false, false) || k.state())
            throw E_FAIL;
    }
    for (int key : {VK_CONTROL, VK_ESCAPE, VK_MENU, VK_LWIN, VK_F8})
        if (k.layout.assign(0, key))
            throw E_FAIL;
    k.layout.save(file);
    gal::Layout restored;
    restored.load(file);
    DeleteFileW(file);
    if (!restored.swapOX || restored.codes != k.layout.codes)
        throw E_FAIL;
    log << "Keyboard mappings, aliases, opposite directions, repeat, INI roundtrip OK" << endl;
    KeyQueue q;
    q.push(0x2000);
    q.push(0);
    q.push(0x10);
    if (q.take(100) != 0x2000 || q.take(120) != 0x2000 || q.take(140) || q.take(150) || q.take(160) != 0x10)
        throw E_FAIL;
    q.push(0x80);
    q.cancel();
    if (q.take(161) || !q.queue.empty())
        throw E_FAIL;
    VLState state{};
    VLParser parser{};
    VLPacket reply{}, wire{};
    auto hello = vl_packet(VL_HELLO, 44, 1, 0);
    if (!vl_accept(&state, &hello, 0, nullptr, &reply) || reply.raw[12] != VL_BETA2)
        throw E_FAIL;
    for (uint16_t mask : std::initializer_list<uint16_t>{0x50, 0xa0, 0x400, 0xa010, 0})
    {
        auto pkt = vl_keys(44, state.seq + 1, mask);
        int frames = 0;
        for (auto byte : std::span(pkt.raw, VL_BYTES))
            frames += vl_feed(&parser, byte, &wire);
        auto prev = state.seq;
        if (frames != 1 || vl_mask(&wire) != mask)
            throw E_FAIL;
        bool ok = vl_accept(&state, &wire, 1, nullptr, &reply) != 0;
        if (ok != (mask == 0xa010 || !mask) || state.seq != prev + ok || (ok && !vl_matches(&pkt, &reply)))
            throw E_FAIL;
    }
    log << "Keyboard tap queue, neutral, 16-bit packets and invalid mask rejection OK" << endl;
    auto beforeLayout = gal::keyboard.layout;
    galSettings();
    click(50);
    SendMessage(win, WM_KEYDOWN, 'B', 0);
    if (gal::draft.codes[0] != 'B')
        throw E_FAIL;
    click(65);
    if (gal::keyboard.layout.codes != beforeLayout.codes)
        throw E_FAIL;
    galSettings();
    click(50);
    SendMessage(win, WM_KEYDOWN, 'B', 0);
    click(66);
    if (gal::keyboard.layout.codes[0] != 'B')
        throw E_FAIL;
    gal::keyboard.layout = beforeLayout;
    click(18);
    log << "Keyboard panel and key capture OK" << endl;
}
inline void padTests(ofstream &log)
{
    XINPUT_GAMEPAD p{};
    gal::Layout defaults;
    for (unsigned side = 0; side < 2; side++)
    {
        p.wButtons = WORD(side ? XINPUT_GAMEPAD_RIGHT_SHOULDER : XINPUT_GAMEPAD_LEFT_SHOULDER);
        auto key = defaults.map(side ? VK_NEXT : VK_PRIOR);
        if (xbox::map(p, false).buttons != key || vl_emulated(key) != (side ? 0xa00 : 0x500))
            throw E_FAIL;
    }
    p = {};
    if (vl_emulated(0x4310) != 0x4f10 || vl_emulated(0x4010) != 0x4010)
        throw E_FAIL;
    inputlink::Info diag;
    diag.observe(VL_TOUCH_WRITTEN | VL_LEFT_SEEN, 0x300, true);
    if (diag.left != L"L 已采样" || diag.right.empty() || diag.touch != L"触点已写入采样")
        throw E_FAIL;
    diag.observe(VL_TOUCH_MISSING, 0, true);
    if (diag.touch != L"触屏接口不可用")
        throw E_FAIL;
    log << "Both shoulder encodings from keyboard and gamepad, readback flags OK" << endl;
    if (!xbox::map(p, false).neutral())
        throw E_FAIL;
    for (auto [from, to] : initializer_list<pair<int, int>>{{XINPUT_GAMEPAD_A, 0x4000},
                                                            {XINPUT_GAMEPAD_B, 0x2000},
                                                            {XINPUT_GAMEPAD_X, 0x8000},
                                                            {XINPUT_GAMEPAD_Y, 0x1000},
                                                            {XINPUT_GAMEPAD_START, 8},
                                                            {XINPUT_GAMEPAD_BACK, 1},
                                                            {XINPUT_GAMEPAD_LEFT_SHOULDER, 0x100},
                                                            {XINPUT_GAMEPAD_RIGHT_SHOULDER, 0x200},
                                                            {XINPUT_GAMEPAD_DPAD_LEFT, 0x80},
                                                            {XINPUT_GAMEPAD_DPAD_RIGHT, 0x20},
                                                            {XINPUT_GAMEPAD_DPAD_UP, 0x10},
                                                            {XINPUT_GAMEPAD_DPAD_DOWN, 0x40}})
    {
        p.wButtons = WORD(from);
        if (xbox::map(p, false).buttons != to)
            throw E_FAIL;
    }
    p.wButtons = XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_RIGHT;
    p.bLeftTrigger = 31;
    p.bRightTrigger = 30;
    if (xbox::map(p, true).buttons != 0x2120)
        throw E_FAIL;
    p.bRightTrigger = 255;
    p.sThumbLX = 7849;
    p.sThumbRY = 8689;
    if (xbox::map(p, false).axes != VL_CENTER || xbox::map(p, false).buttons != 0x4320)
        throw E_FAIL;
    p.sThumbLX = -32768;
    p.sThumbRY = 32767;
    if (xbox::map(p, false).axes != 0x00808000u)
        throw E_FAIL;
    p.sThumbLX = 32767;
    p.sThumbRY = -32768;
    if (xbox::map(p, false).axes != 0xff8080ffu)
        throw E_FAIL;
    xbox::squareRange = false;
    if (xbox::stick(32767, 32767, 7849) != 0x25da || xbox::stick(23170, -23170, 7849) != 0xdada)
        throw E_FAIL;
    xbox::squareRange = true;
    if (xbox::stick(32767, 32767, 7849) != 0x00ff || xbox::stick(-32768, -32768, 7849) != 0xff00 ||
        xbox::stick(-23170, 23170, 7849) != 0 || xbox::stick(23170, -23170, 7849) != 0xffff ||
        xbox::stick(5000, -5000, 7849) != 0x8080)
        throw E_FAIL;
    for (int dead : {7849, 8689})
    {
        for (int noise = -1250; noise <= 1250; noise += 5)
        {
            SHORT n = SHORT(noise);
            if (xbox::stick(32767, n, dead) != 0x80ff || xbox::stick(-32768, n, dead) != 0x8000 ||
                xbox::stick(n, 32767, dead) != 0x0080 || xbox::stick(n, -32768, dead) != 0xff80)
                throw E_FAIL;
        }
        if ((xbox::stick(32767, 6000, dead) >> 8) >= 120 || (xbox::stick(15000, 800, dead) >> 8) == 128)
            throw E_FAIL;
    }
    log << "Cardinal full travel 255,125 -> 255,128, all four axes, fine steering OK" << endl;
    int affected = 0;
    for (int dead : {7849, 8689})
        for (int x = 22000; x < 32768; x += 37)
            for (int y = 14500; y < 26000; y += 31)
            {
                double radius = min(1., (hypot(double(x), double(y)) - dead) / (32767. - dead));
                double scale = radius * (1. + .06 * clamp((radius - .8) * 5., 0., 1.)) / max(x, y);
                if (lround(127 * min(1., x * scale)) == 127 && lround(127 * min(1., y * scale)) == 96)
                {
                    if (xbox::stick(SHORT(x), SHORT(-y), dead) != 0xffff)
                        throw E_FAIL;
                    ++affected;
                }
            }
    if (!affected)
        throw E_FAIL;
    log << "Legacy (255,224) samples remapped to full diagonal: " << affected << endl;
    // At 26500,-19000 the previous outer-ring mapping delivered 255,224.
    for (int dead : {7849, 8689})
    {
        if (xbox::stick(26500, -19000, dead) != 0xffff || xbox::stick(19000, -26500, dead) != 0xffff ||
            xbox::stick(-26500, -19000, dead) != 0xff00 || xbox::stick(26500, 19000, dead) != 0x00ff ||
            xbox::stick(-26500, 19000, dead) != 0 || xbox::stick(32767, 0, dead) != 0x80ff ||
            (xbox::stick(15000, -11000, dead) & 255) >= 200 || (xbox::stick(31000, -8000, dead) >> 8) >= 180)
            throw E_FAIL;
        for (int x = 0; x < 32768; x += 127)
        {
            auto pair = xbox::stick(SHORT(x), SHORT(-x), dead);
            if ((pair & 255) != (pair >> 8) || (pair & 255) < 128)
                throw E_FAIL;
        }
    }
    log << "Off-angle sprint regression 255,224 -> 255,255, walking and cardinal control OK" << endl;
    p.sThumbLX = p.sThumbRX = 26500;
    p.sThumbLY = p.sThumbRY = -19000;
    auto axes = xbox::map(p, false).axes;
    auto packet = vl_ext(1, 2, 0, axes, 0);
    if (axes != 0xffffffffu || vl_read(packet.raw + 14) != axes)
        throw E_FAIL;
    int found = 0;
    for (DWORD i = 0; i < XUSER_MAX_COUNT; i++)
    {
        XINPUT_STATE state{};
        if (XInputGetState(i, &state) == ERROR_SUCCESS)
            ++found;
    }
    log << "Xbox mapping, A/B swap, triggers, dual sticks, radial dead zones OK. Live XInput slots: " << found << endl;
    D3D11_VIEWPORT view{100, 50, 1920, 1088, 0, 1};
    uint32_t corner = 1 + 1919 + (1087u << 11);
    if (xbox::project(view, 99, 50, false) || xbox::project(view, 100, 49, false) ||
        xbox::project(view, 2020, 100, false) || xbox::project(view, 100, 1138, false) ||
        xbox::project(view, 100, 50, false) != 1 || xbox::project(view, 2019, 1137, false) != corner ||
        xbox::project(view, 4000, 3000, true) != corner)
        throw E_FAIL;
    ContactQueue q;
    q.update(1);
    if (q.take(50) != 1)
        throw E_FAIL;
    q.update(123);
    q.update(corner);
    q.update(0);
    if (q.take(60) != corner || q.take(90) != 0)
        throw E_FAIL;
    q.update(1);
    q.update(0);
    if (q.take(110) != 1 || q.take(150) != 0)
        throw E_FAIL;
    log << "Touch viewport, black bars, edge drag, taps and release OK" << endl;
    VLState device{};
    VLParser parser{};
    VLPacket ack{}, received{};
    auto h = vl_packet(VL_HELLO, 2, 1, 0);
    if (!vl_accept(&device, &h, 1, nullptr, &ack))
        throw E_FAIL;
    for (int operation : {VL_EXT, VL_DIRECT})
        for (uint32_t t : {1921u, 1u + (1088u << 11), 0xffffffffu, corner, 0u})
        {
            VLPacket frame = vl_axes_packet(uint8_t(operation), 2, device.seq + 1, 0x4320, 0xff8080ff, t);
            auto corrupt = frame;
            corrupt.raw[18] ^= 2;
            for (auto c : corrupt.raw)
                if (vl_feed(&parser, c, &received))
                    throw E_FAIL;
            int n = 0;
            for (auto c : frame.raw)
                n += vl_feed(&parser, c, &received);
            if (n != 1 || vl_mask(&received) != 0x4320 || vl_read(received.raw + 14) != 0xff8080ff ||
                vl_read(received.raw + 18) != t)
                throw E_FAIL;
            bool ok = vl_accept(&device, &received, 2, nullptr, &ack) != 0;
            if (ok != (t == corner || !t) ||
                (ok && (!vl_matches(&frame, &ack) || vl_accept(&device, &received, 2, nullptr, &ack))))
                throw E_FAIL;
        }
    log << "24-byte pad/direct/touch frames, CRC resync, bounds and replay rejection OK" << endl;
}