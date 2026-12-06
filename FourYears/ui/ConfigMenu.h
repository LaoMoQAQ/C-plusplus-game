#ifndef CONFIG_MENU_H
#define CONFIG_MENU_H


#include "../core/Renderer.h"
#include "../core/Config.h"

#include "MenuCommon.h"



class ConfigMenu
{

public:

    ConfigMenu();

    void SetConfig(Config* config);

    // 按键提示需要按字号取字体
    void SetFontManager(FontManager* fm) { fontManager = fm; }

    void Render(Renderer& renderer);

    void HandleInput(int key);

    int GetChoice() const;

    void HandleMouseMove(int x, int y);
    MenuMouseResult HandleMouseClick(int x, int y);

    void Save();

    // 把外观参数写进 UIAppearance（调滑条时即时生效）
    void ApplyLook();

    bool TryExit();
    bool IsConfirming() const;

    int HandleConfirmKey(int sym);

    // [新增] 每帧推进高亮块滑动
    void Update(float delta);



private:

    Config* config;

    // 按键提示按字号取字体，未设置时提示条不画（功能不受影响）
    FontManager* fontManager = nullptr;

    int choice;

    static constexpr int ITEM_COUNT = 8;

    std::string items[ITEM_COUNT];

    static constexpr int MENU_X   = 420;
    static constexpr int MENU_Y   = 180;
    static constexpr int MENU_GAP = 55;
    static constexpr int ITEM_W   = 700;
    static constexpr int ITEM_H   = 50;


    bool dirty = false;
    bool confirmSave = false;


    // 高亮块滑动（时间驱动补间）
    SlideAnim highlight;

    // [新增] 双速度


};


#endif