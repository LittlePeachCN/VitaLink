#pragma once
bool shellAction(int i)
{
    if (i < 0)
        return true;
    if (i == 14 || i == 9 || i == 18 || i == 1 || i == 17)
    {
        Pane requested = i == 9 ? Pane::quality : Pane::device;
        showPane(i == 18 || pane == requested ? Pane::none : requested);
        return true;
    }
    if (i == 19)
    {
        MessageBox(win,
                   L"安装 VitaStream Webcam 版并重启掌机，退出 USB "
                   L"文件传输模式。\n用数据线连接电脑，在「设备」中刷新并选择采集规格。\n\n远程控制另需 "
                   L"VitaLinkInput.skprx。详细步骤见安装包内 GUIDE.zh-CN.md。",
                   L"连接 PS Vita", MB_ICONINFORMATION);
        return true;
    }
    if (i == 15 || i == 16 || i == 13)
    {
        media::action(i == 15 ? 1 : i == 16 ? 2 : 3);
        invalidate();
        return true;
    }
    if (i == 108)
    {
        if (active)
        {
            stopSession();
            showPane(Pane::none);
        }
        return true;
    }
    if (i == 3 || i == 26 || i == 6)
    {
        if (active)
        {
            stopSession();
            showPane(Pane::device);
        }
        else
        {
            if (i != 6 && vid < 0)
                refresh();
            if (i != 6 && vid < 0)
            {
                showPane(Pane::device);
                return true;
            }
            showPane(Pane::none);
            connectDevice(i == 6);
        }
        return true;
    }
    if (i >= 20 && i <= 25)
    {
        if (active)
            media::tell(L"请先断开投屏再更改采集规格");
        else
            message = selectCaptureMode(i - 20) ? L"采集规格已保存，下次启动自动恢复" : L"保存失败，规格仅本次生效";
        invalidate();
        return true;
    }
    if (i >= 27 && i <= 32)
    {
        constexpr int presets[] = {0, clarityMode, 3, 5, 1, 8};
        if (qualityGroup() != i - 27)
            changeQuality(presets[i - 27]);
        return true;
    }
    if (i >= 33 && i <= 35)
    {
        changeQuality(5 + i - 33);
        return true;
    }
    if (i >= 36 && i <= 39)
    {
        (enhancement == clarityMode ? clarityStrength : animeStrength) = (i - 35) * 25;
        changeQuality(enhancement);
        return true;
    }
    if (i == 40)
    {
        switch (qualityGroup())
        {
        case 1:
            clarityCompare = !clarityCompare;
            break;
        case 2:
            changeQuality(enhancement == 3 ? 4 : 3);
            return true;
        case 3:
            animeCompare = !animeCompare;
            break;
        case 4:
            changeQuality(enhancement == 1 ? 2 : 1);
            return true;
        default:
            return true;
        }
        changeQuality(enhancement);
        return true;
    }
    if (i == 41)
    {
        checkQuality();
        return true;
    }
    return false;
}