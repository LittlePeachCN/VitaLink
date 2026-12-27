#pragma once
namespace hot
{
inline bool edit(UINT key, UINT mods, bool repeat)
{
    if (capture < 0 || pane != Pane::shortcuts)
        return false;
    if (repeat || key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU)
        return true;
    if (key != VK_ESCAPE)
    {
        UINT code = key == VK_DELETE && !mods ? 0 : (key | mods);
        if (!valid(code))
        {
            media::tell(L"该组合键不可用，请换一个键");
            return true;
        }
        int other = findKey(code);
        if (other >= 0 && other != capture)
        {
            media::tell(Str(L"已用于「") + items[other].label + L"」，请先清空原绑定");
            return true;
        }
        codes[capture] = code;
        if (!save(prefs))
            media::tell(L"未能保存，快捷键仅本次生效");
    }
    capture = -1;
    hide();
    invalidate();
    return true;
}
inline bool dispatch(UINT k, UINT mods, bool repeat)
{
    if (edit(k, mods, repeat))
        return true;
    if (k == VK_ESCAPE)
    {
        if (!repeat)
        {
            if (pane != Pane::none)
                showPane(Pane::none);
            else if (fullscreen)
                toggleFullscreen();
        }
        return true;
    }
    auto &link = inputlink::link;
    if (link.keyboard() && (k == VK_CONTROL || k == VK_MENU))
    {
        releaseDevices();
        return true;
    }
    int action = findKey(k | mods);
    if (link.keyboard() && !(mods & (ctrl | alt)) && (!mods || action < 0))
    {
        if (gal::keyboard.event(k, true, repeat))
        {
            link.buttons(gal::keyboard.state());
            return true;
        }
        if (blocked(k))
            return true;
    }
    if (action < 0 && mods == ctrl && blocked(k))
        action = findKey(k);
    if (action < 0)
        return false;
    if (repeat && action != Louder && action != Quieter && action != Earlier && action != Later)
        return true;
    switch (action)
    {
    case Full:
    case AltFull:
        toggleFullscreen();
        break;
    case Home:
        if (dockui::live())
        {
            psKey = k;
            link.homeKey(true);
        }
        break;
    case Refresh:
        if (!active)
            refresh();
        break;
    case Louder:
    case Quieter:
        setVolume(stream.volume + (action == Louder ? 5 : -5));
        saveVolume();
        break;
    case Quality:
        changeQuality((enhancement + 1) % qualityCount);
        break;
    case Probe:
        checkQuality();
        break;
    case Compare:
        if (qualityGroup() == 2 || qualityGroup() == 4)
            click(40);
        else if (enhancement == clarityMode)
        {
            clarityCompare = !clarityCompare;
            changeQuality(clarityMode);
        }
        else
        {
            animeCompare = !animeCompare;
            changeQuality(enhancement < 5 || enhancement > 7 ? 5 : enhancement);
        }
        break;
    case Dark:
    case Awake:
        dockui::action(action == Dark ? 3 : 4);
        break;
    default:
        click(items[action].button);
        break;
    }
    return true;
}
} // namespace hot
