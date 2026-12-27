#pragma once
void loadInterface()
{
    if (prefs.empty())
        return;
    xbox::direct = GetPrivateProfileInt(L"UI", L"DirectAxes", 0, prefs.c_str()) != 0;
    xbox::squareRange = GetPrivateProfileInt(L"UI", L"SquareRange", 1, prefs.c_str()) != 0;
    showRecord = GetPrivateProfileInt(L"UI", L"RecordBadge", 1, prefs.c_str()) != 0;
    animatePanels = GetPrivateProfileInt(L"UI", L"Motion", 1, prefs.c_str()) != 0;
    showStats = GetPrivateProfileInt(L"UI", L"Statistics", 1, prefs.c_str()) != 0;
}
void option(bool &value, const wchar_t *name)
{
    value = !value;
    if (!prefs.empty() && !WritePrivateProfileString(L"UI", name, value ? L"1" : L"0", prefs.c_str()))
        media::tell(L"无法保存，设置仅本次生效");
}
void galSettings()
{
    releaseDevices();
    galWait = 0;
    gal::draft = gal::keyboard.layout;
    gal::capture = -1;
    showPane(Pane::keyboard);
}
void swapKeys()
{
    releaseDevices();
    auto &layout = gal::keyboard.layout;
    layout.swapOX = !layout.swapOX;
    layout.save(prefs);
    invalidate();
}
bool editorKey(UINT key, bool repeat)
{
    if (pane != Pane::keyboard)
        return false;
    if (repeat)
        return true;
    if (gal::capture >= 0)
    {
        if (key == VK_ESCAPE || gal::draft.assign(gal::capture, key))
            gal::capture = -1;
        else
            media::tell(key == VK_F8        ? L"F8 保留给客户端"
                        : key == VK_CONTROL ? L"Ctrl 用于组合快捷键"
                                            : L"不支持此键，请换键或按 Esc 取消");
    }
    else if (key == VK_ESCAPE || (key | hot::modifiers()) == hot::codes[hot::Bindings])
        showPane(Pane::controls);
    invalidate();
    return true;
}
void panelAction(int i)
{
    auto &link = inputlink::link;
    auto info = link.read();
    bool dockLive = dockui::live() && info.online && info.dock;
    auto toggle = [](Pane next) { showPane(pane == next ? Pane::none : next); };
    switch (i)
    {
    case 0:
    case 2:
        if (!active)
        {
            choosingAudio = i == 2;
            sourcePage = ((choosingAudio ? aud : vid) + 1) / 10;
            showPane(Pane::sources);
        }
        break;
    case 7:
        toggle(Pane::audio);
        break;
    case 10:
    case 49:
    case 75:
    case 88:
        if (!link.enabled() && i != 88)
            link.start();
        showPane(Pane::diagnostics);
        break;
    case 11:
        toggle(Pane::controls);
        break;
    case 12:
        toggle(Pane::dock);
        break;
    case 42:
        toggle(Pane::settings);
        break;
    case 43:
        galToggle(1);
        break;
    case 44:
        releaseDevices();
        xbox::swapAB = !xbox::swapAB;
        if (!prefs.empty())
            WritePrivateProfileString(L"Xbox", L"SwapAB", xbox::swapAB ? L"1" : L"0", prefs.c_str());
        break;
    case 45:
        galToggle();
        break;
    case 46:
        galSettings();
        break;
    case 47:
        swapKeys();
        break;
    case 48:
        galToggle(2);
        break;
    case 65:
        showPane(Pane::controls);
        break;
    case 66:
        gal::keyboard.layout = gal::draft;
        gal::keyboard.layout.save(prefs);
        showPane(Pane::controls);
        break;
    case 67:
        gal::draft = {};
        gal::capture = -1;
        break;
    case 68:
    case 69:
    case 70:
        if (dockLive)
            dockui::action(i - 67);
        break;
    case 71:
        dockui::action(4);
        break;
    case 72:
    case 73:
    case 74:
        dockui::action(i - 62);
        break;
    case 76:
    case 77:
        stream.synced = i == 77;
        saveVolume();
        break;
    case 78:
    case 79:
    case 80:
        stream.offset = i == 80 ? 0 : clamp(stream.offset.load() + (i == 78 ? -10 : 10), -150, 150);
        saveVolume();
        break;
    case 81:
    case 85:
        showPane(Pane::device);
        break;
    case 82:
        option(showRecord, L"RecordBadge");
        break;
    case 83:
        option(animatePanels, L"Motion");
        break;
    case 84:
        option(showStats, L"Statistics");
        break;
    case 86:
        showPane(Pane::audio);
        break;
    case 87:
        media::action(3);
        break;
    case 117:
    case 118:
        hot::capture = -1;
        hot::page = (hot::page + (i == 117 ? 2 : 1)) % 3;
        break;
    case 119:
        hot::capture = -1;
        hot::codes = hot::defaults();
        if (!hot::save(prefs))
            media::tell(L"未能保存快捷键");
        break;
    case 89:
        hot::page = 0;
        showPane(Pane::shortcuts);
        break;
    case 90:
        showPane(Pane::about);
        break;
    case 91:
        galWait = 0;
        releaseDevices();
        if (link.enabled())
            link.stop();
        else
            link.start();
        break;
    case 92:
        if (info.online && !reconnect::session.waiting() && !link.keyboard() && !link.gamepad() && !link.pointer())
            link.down();
        break;
    case 93:
        showPane(Pane::controls);
        break;
    case 94:
        showPane(pane == Pane::sources ? Pane::device : Pane::settings);
        break;
    case 105:
        if (sourcePage > 0)
            --sourcePage;
        break;
    case 120:
        if (!xbox::direct && !link.read().canSample)
            media::tell(L"请先连接 v0.9.3 输入插件");
        else
        {
            releaseDevices();
            option(xbox::direct, L"DirectAxes");
        }
        break;
    case 107:
        releaseDevices();
        option(xbox::squareRange, L"SquareRange");
        break;
    case 106:
        if ((sourcePage + 1) * 10 <= int(sources().size()))
            ++sourcePage;
        break;
    default:
        if (i >= 109 && i <= 116)
        {
            releaseDevices();
            hot::capture = hot::page * 8 + i - 109;
        }
        if (i >= 50 && i <= 64)
        {
            releaseDevices();
            gal::capture = i - 50;
        }
        if (i >= 95 && i <= 104 && !active)
        {
            int index = sourcePage * 10 + i - 96;
            if (index >= -1 && index < int(sources().size()))
            {
                (choosingAudio ? aud : vid) = index;
                const wchar_t *value = index < 0 ? (choosingAudio ? L"off" : nullptr) : sources()[index].id.c_str();
                if (!prefs.empty() &&
                    !WritePrivateProfileString(L"Sources", choosingAudio ? L"Audio" : L"Video", value, prefs.c_str()))
                    media::tell(L"未能保存设备选择");
            }
            message = vid < 0 ? L"请先选择视频设备" : L"设备就绪，点击连接";
            showPane(Pane::device);
        }
    }
    invalidate();
}