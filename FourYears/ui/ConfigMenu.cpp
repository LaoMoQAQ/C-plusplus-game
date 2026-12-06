#include "ConfigMenu.h"



ConfigMenu::ConfigMenu()
{
    config = nullptr;
    choice = 0;

    items[0] = "BGM音量";
    items[1] = "SE音量";
    items[2] = "文字速度";
    items[3] = "全屏";
    items[4] = "自动播放";
    items[5] = "菜单动画";
    items[6] = "玻璃通透";
    items[7] = "玻璃投影";

    highlight.Snap((float)MENU_Y);
}





void ConfigMenu::SetConfig(Config* config)
{
    this->config = config;
    dirty = false;
    confirmSave = false;
}





void ConfigMenu::Update(float delta)
{
    highlight.MoveTo((float)(MENU_Y + choice * MENU_GAP));
    highlight.Update(delta);
}




void ConfigMenu::Render(Renderer& renderer)
{
    // ---- 玻璃面板背景 ----

    // 面板把五个设置项包住：上下各留 60，左右各留 30
    // 面板要包住标题（y≈100）+ 5 个设置项（180~400）+ 提示条（775~815）
    // 所以纵向 56 到 852，高度 796。
    DrawMenuBackdrop(
        renderer,
        (float)(MENU_X - 30),
        56.0f,
        (float)(ITEM_W + 60),
        796.0f
    );


    // ---- 标题 ----

    if(fontManager)
        DrawMenuTitle(renderer, *fontManager, "设置", 100);
    else
        renderer.DrawText("设置", 740, 100);


    if(config == nullptr)
    {
        renderer.DrawText(
            "返回 [ESC]",
            UILayout::BACK_X,
            UILayout::BACK_Y
        );
        return;
    }


    // ---- 高亮块 ----

    renderer.DrawFilledRoundRect(
        MENU_X - 20,
        (int)highlight.Get() - 6,
        ITEM_W + 40,
        ITEM_H - 4,
        UILayout::HL_RADIUS,
        UILayout::HL_R,
        UILayout::HL_G,
        UILayout::HL_B,
        UILayout::HL_A
    );


    // ---- 菜单项 ----

    for(int i = 0; i < ITEM_COUNT; i++)
    {
        int iy = MENU_Y + i * MENU_GAP;

        std::string value;

        if(i == 0)
            value = std::to_string(config->GetBGMVolume());
        else if(i == 1)
            value = std::to_string(config->GetSEVolume());
        else if(i == 2)
            value = std::to_string(config->GetTextSpeed()) + " 字/秒";
        else if(i == 3)
            value = config->IsFullscreen() ? "开启" : "关闭";
        else if(i == 4)
            value = config->IsAutoPlay() ? "开启" : "关闭";
        else if(i == 5)
            value = std::to_string(config->GetAnimMs()) + " ms";
        else if(i == 6)
            value = std::to_string(config->GetGlassTint()) + " %";
        else if(i == 7)
            value = std::to_string(config->GetGlassShadow()) + " %";


        std::string text;

        if(i == choice)
            text = "> ";

        text += items[i];

        if(!value.empty())
            text += " : " + value;


        renderer.DrawText(text, MENU_X, iy);
    }


    // ---- 底部提示 ----

    if(confirmSave)
    {
        renderer.DrawText("设置已修改，是否保存？", 480, 720);

        if(fontManager)
        {
            DrawKeyHints(
                renderer, *fontManager, 775,
                {
                    { "Y",     "保存并返回" },
                    { "N",     "不保存返回" },
                    { "ESC",   "取消" }
                }
            );
        }
    }
    else
    {
        if(fontManager)
        {
            DrawKeyHints(
                renderer, *fontManager, 775,
                {
                    { "←→",  "调整" },
                    { "S",   "保存" },
                    { "ESC", "返回" }
                }
            );
        }
    }
}





void ConfigMenu::HandleInput(int key)
{
    if(config == nullptr) return;
    if(confirmSave) return;


    if(key == 1)
    {
        choice--;
        if(choice < 0) choice = ITEM_COUNT - 1;
    }
    else if(key == 2)
    {
        choice++;
        if(choice >= ITEM_COUNT) choice = 0;
    }
    else if(key == 3)
    {
        switch(choice)
        {
        case 0:
        {
            int old = config->GetBGMVolume();
            int v = old - 5;
            if(v < 0) v = 0;
            if(v != old) { config->SetBGMVolume(v); dirty = true; }
        } break;

        case 1:
        {
            int old = config->GetSEVolume();
            int v = old - 5;
            if(v < 0) v = 0;
            if(v != old) { config->SetSEVolume(v); dirty = true; }
        } break;

        case 2:
        {
            int old = config->GetTextSpeed();
            int v = old - 5;
            if(v < 5) v = 5;
            if(v != old) { config->SetTextSpeed(v); dirty = true; }
        } break;

        case 3:
            if(config->IsFullscreen())
            { config->SetFullscreen(false); dirty = true; }
            break;

        case 4:
            if(config->IsAutoPlay())
            { config->SetAutoPlay(false); dirty = true; }
            break;

        case 5:
        {
            int old = config->GetAnimMs();
            int v = old - 20;
            if(v < 60) v = 60;
            if(v != old) { config->SetAnimMs(v); ApplyLook(); dirty = true; }
        } break;

        case 6:
        {
            int old = config->GetGlassTint();
            int v = old - 5;
            if(v < 0) v = 0;
            if(v != old) { config->SetGlassTint(v); ApplyLook(); dirty = true; }
        } break;

        case 7:
        {
            int old = config->GetGlassShadow();
            int v = old - 10;
            if(v < 0) v = 0;
            if(v != old) { config->SetGlassShadow(v); ApplyLook(); dirty = true; }
        } break;
        }
    }
    else if(key == 4)
    {
        switch(choice)
        {
        case 0:
        {
            int old = config->GetBGMVolume();
            int v = old + 5;
            if(v > 100) v = 100;
            if(v != old) { config->SetBGMVolume(v); dirty = true; }
        } break;

        case 1:
        {
            int old = config->GetSEVolume();
            int v = old + 5;
            if(v > 100) v = 100;
            if(v != old) { config->SetSEVolume(v); dirty = true; }
        } break;

        case 2:
        {
            int old = config->GetTextSpeed();
            int v = old + 5;
            if(v > 60) v = 60;
            if(v != old) { config->SetTextSpeed(v); dirty = true; }
        } break;

        case 3:
            if(!config->IsFullscreen())
            { config->SetFullscreen(true); dirty = true; }
            break;

        case 4:
            if(!config->IsAutoPlay())
            { config->SetAutoPlay(true); dirty = true; }
            break;

        case 5:
        {
            int old = config->GetAnimMs();
            int v = old + 20;
            if(v > 400) v = 400;
            if(v != old) { config->SetAnimMs(v); ApplyLook(); dirty = true; }
        } break;

        case 6:
        {
            int old = config->GetGlassTint();
            int v = old + 5;
            if(v > 90) v = 90;
            if(v != old) { config->SetGlassTint(v); ApplyLook(); dirty = true; }
        } break;

        case 7:
        {
            int old = config->GetGlassShadow();
            int v = old + 10;
            if(v > 100) v = 100;
            if(v != old) { config->SetGlassShadow(v); ApplyLook(); dirty = true; }
        } break;
        }
    }
}




// ==========================================================
// ApplyLook
// ==========================================================
//
// 把当前的三个外观参数写进 UIAppearance，
// 这样调滑条时菜单当场就能看到变化，不用先保存。

void ConfigMenu::ApplyLook()
{
    if(config == nullptr)
        return;

    UIAppearance::Apply(
        config->GetAnimMs(),
        config->GetGlassTint(),
        config->GetGlassShadow()
    );
}





void ConfigMenu::Save()
{
    if(config)
    {
        config->Save("config.ini");
        dirty = false;
    }
}





int ConfigMenu::GetChoice() const
{
    return choice;
}





void ConfigMenu::HandleMouseMove(int x, int y)
{
    if(confirmSave) return;

    for(int i = 0; i < ITEM_COUNT; i++)
    {
        int ix = MENU_X;
        int iy = MENU_Y + i * MENU_GAP;

        if(x >= ix && x < ix + ITEM_W &&
           y >= iy && y < iy + ITEM_H)
        {
            choice = i;
            return;
        }
    }
}




MenuMouseResult ConfigMenu::HandleMouseClick(int x, int y)
{
    // 返回统一用 ESC（底部有按键提示）。
    // 右下角原来那个 "返回 [ESC]" 文本已经去掉，
    // 点击热区一并移除，避免出现看不见的可点区域。

    if(confirmSave) return MenuMouseResult::NONE;

    for(int i = 0; i < ITEM_COUNT; i++)
    {
        int ix = MENU_X;
        int iy = MENU_Y + i * MENU_GAP;

        if(x >= ix && x < ix + ITEM_W &&
           y >= iy && y < iy + ITEM_H)
        {
            choice = i;
            return MenuMouseResult::ACTIVATE;
        }
    }

    return MenuMouseResult::NONE;
}





bool ConfigMenu::TryExit()
{
    if(!dirty) return true;
    confirmSave = true;
    return false;
}





bool ConfigMenu::IsConfirming() const
{
    return confirmSave;
}





int ConfigMenu::HandleConfirmKey(int sym)
{
    if(!confirmSave) return -1;

    if(sym == SDLK_y)
    {
        Save();
        confirmSave = false;
        return 1;
    }

    if(sym == SDLK_n)
    {
        confirmSave = false;
        return 0;
    }

    if(sym == SDLK_ESCAPE)
    {
        confirmSave = false;
        return -1;
    }

    return -1;
}