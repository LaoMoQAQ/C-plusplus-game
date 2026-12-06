#ifndef MENU_COMMON_H
#define MENU_COMMON_H


#include <cmath>
#include <initializer_list>

#include "../core/Renderer.h"
#include "../core/FontManager.h"


// ==========================================================
// 帧率无关的平滑系数
// ==========================================================
//
// 各菜单的高亮块用指数逼近：
//   display += (target - display) * factor
//
// 直接写死 factor 会让手感随帧率变化。这里把
// "每帧 1/60 秒收敛 perFrame" 换算成当前 delta 下的等效系数，
// 60 FPS 时结果和原来完全一致，其他帧率下手感不变。
//
// perFrame 取 (0, 1]，delta 单位为秒。

inline float SmoothFactor(float perFrame, float delta)
{
    if(perFrame >= 1.0f)
        return 1.0f;

    if(perFrame <= 0.0f || delta <= 0.0f)
        return 0.0f;

    return 1.0f - std::pow(1.0f - perFrame, delta * 60.0f);
}



// ==========================================================
// 全局外观参数
// ==========================================================
//
// 这些值由 Config 加载后一次性写进来，菜单渲染时直接读。
//
// 为什么不每个菜单都持有一个 Config*：
//   菜单数量多，逐个传指针要改一堆构造函数和绑定代码；
//   而且这几个值全局统一，没有「不同菜单不同参数」的需求。
//
// Game::Init 里调一次 ApplyAppearance 即可。

namespace UIAppearance
{
    // 高亮块滑动时长（秒）
    inline float g_animSeconds = 0.16f;

    // 玻璃通透度（对应 DrawGlassPanel 的 tintAlpha）
    inline float g_glassTint = 0.52f;

    // 玻璃投影强度（对应 DrawGlassPanel 的 shadow）
    inline float g_glassShadow = 24.0f;


    inline void Apply(int animMs, int glassTint, int glassShadow)
    {
        // 时长：60~400ms
        if(animMs < 60)  animMs = 60;
        if(animMs > 400) animMs = 400;

        g_animSeconds = (float)animMs / 1000.0f;

        // 通透度：0~90 映射到 0.00~0.90
        if(glassTint < 0)  glassTint = 0;
        if(glassTint > 90) glassTint = 90;

        g_glassTint = (float)glassTint / 100.0f;

        // 投影：0~100 映射到 0~60
        if(glassShadow < 0)   glassShadow = 0;
        if(glassShadow > 100) glassShadow = 100;

        g_glassShadow = (float)glassShadow * 0.6f;
    }


    inline float AnimSeconds()  { return g_animSeconds; }
    inline float GlassTint()    { return g_glassTint; }
    inline float GlassShadow()  { return g_glassShadow; }
}



// ==========================================================
// 高亮块滑动（时间驱动补间）
// ==========================================================
//
// 原来各处都用指数逼近：
//     display += (target - display) * SmoothFactor(speed, delta)
//
// 两个问题：
//   1. 指数逼近没有「起停」感——一开始就冲，然后越来越慢，
//      松手时尾巴拖得很长，看起来不够利落。
//   2. 连续快按时，每次都从当前位置重新逼近，
//      速度会叠加得忽快忽慢。
//
// 这里改成时间驱动的补间：
//   记录起点、终点和已播放时间，每帧按进度算缓动值。
//   优点：时长固定、曲线可控、连按时起点接得上。
//
// 用 EaseOutCubic 起步快、收尾稳，接近常见 UI 的手感。

class SlideAnim
{
public:

    // duration：一次完整滑动耗时（秒）
    //
    // 默认 -1 表示「跟随 UIAppearance 的全局设置」，
    // 每次 Update 时重新取，这样调滑条能立刻生效，
    // 不需要重建菜单对象。
    explicit SlideAnim(float duration = -1.0f)
        : duration(duration)
    {
    }


    // 立即定位（初始化 / 重置时用）
    void Snap(float value)
    {
        from = value;
        to = value;
        current = value;

        // 直接标记为「已完成」，用一个大值避免和时长比较
        elapsed = 1e9f;
    }


    // 改变目标位置，从当前位置重新起跳
    void MoveTo(float target)
    {
        if(std::fabs(target - to) < 0.01f)
            return;

        // 从当前显示位置出发，避免连按时跳变
        from = current;
        to = target;
        elapsed = 0.0f;
    }


    void Update(float delta)
    {
        // 每帧重新取时长：滑条调整后立刻生效
        float dur = (duration > 0.0f) ? duration : UIAppearance::AnimSeconds();

        if(dur < 0.01f)
            dur = 0.01f;

        if(elapsed >= dur)
        {
            current = to;
            return;
        }

        elapsed += delta;

        if(elapsed >= dur)
        {
            current = to;
            return;
        }

        float t = elapsed / dur;

        // EaseOutCubic：起步快、收尾平滑
        float u = 1.0f - t;
        float eased = 1.0f - u * u * u;

        current = from + (to - from) * eased;
    }


    float Get() const { return current; }

    float Target() const { return to; }

    bool Settled() const
    {
        float dur = (duration > 0.0f) ? duration : UIAppearance::AnimSeconds();
        return elapsed >= dur;
    }


private:

    float duration = -1.0f;   // -1 = 跟随全局设置

    float from = 0.0f;
    float to = 0.0f;
    float current = 0.0f;

    float elapsed = 0.0f;   // 已播放时长（秒）
};



// ==========================================================
// 二维高亮块滑动（存档格用）
// ==========================================================
//
// 存档页是 2 列 x 5 行的网格，高亮块要在两个方向上同时滑动。
// 内部就是两个 SlideAnim，共享同一套缓动。

class SlideAnim2D
{
public:

    explicit SlideAnim2D(float duration = 0.16f)
        : animX(duration), animY(duration) {}

    void Snap(float x, float y)
    {
        animX.Snap(x);
        animY.Snap(y);
    }

    void MoveTo(float x, float y)
    {
        animX.MoveTo(x);
        animY.MoveTo(y);
    }

    void Update(float delta)
    {
        animX.Update(delta);
        animY.Update(delta);
    }

    float X() const { return animX.Get(); }
    float Y() const { return animY.Get(); }


private:

    SlideAnim animX;
    SlideAnim animY;
};


// ==========================================================
// 所有菜单共用的布局、颜色与枚举
// ==========================================================

namespace UILayout
{
    // ---- 屏幕尺寸（和 config.ini 保持一致） ----

    constexpr int SCREEN_W = 1600;
    constexpr int SCREEN_H = 900;


    // ---- 返回按钮 ----

    constexpr int BACK_X = 1420;
    constexpr int BACK_Y = 830;
    constexpr int BACK_W = 160;
    constexpr int BACK_H = 50;



    // ---- 二级菜单：全屏暗色遮罩 ----
    //
    // 让菜单文字在复杂背景上也能看清。
    // 120 大约 47% 不透明。

    constexpr unsigned char OVERLAY_R = 0;
    constexpr unsigned char OVERLAY_G = 0;
    constexpr unsigned char OVERLAY_B = 0;
    constexpr unsigned char OVERLAY_A = 120;



    // ---- 菜单项选中高亮 ----

    constexpr unsigned char HL_R = 90;
    constexpr unsigned char HL_G = 140;
    constexpr unsigned char HL_B = 210;
    constexpr unsigned char HL_A = 180;

    constexpr int HL_RADIUS = 10;    // 圆角半径



    // ---- 菜单面板（主菜单右侧承托） ----

    constexpr unsigned char PANEL_R = 20;
    constexpr unsigned char PANEL_G = 20;
    constexpr unsigned char PANEL_B = 30;
    constexpr unsigned char PANEL_A = 140;

    constexpr int PANEL_RADIUS = 16;



    // ---- 标题装饰横线 ----

    constexpr unsigned char LINE_R = 220;
    constexpr unsigned char LINE_G = 220;
    constexpr unsigned char LINE_B = 220;
    constexpr unsigned char LINE_A = 180;



    // ---- 按键提示（底部操作条） ----
    //
    // 键帽是带浅色底、略微提亮的圆角块，标签是中性灰小字。
    // 比原来直接写 "[ESC]" 这种纯文本清晰得多。
    //
    // 对比度调过两轮：透明度 46 在浅色背景上几乎看不见，
    // 提到 92 之后键帽轮廓在任何背景上都能分辨。

    constexpr unsigned char KEYCAP_R = 250;
    constexpr unsigned char KEYCAP_G = 250;
    constexpr unsigned char KEYCAP_B = 252;
    constexpr unsigned char KEYCAP_A = 92;

    constexpr unsigned char KEYTEXT_R = 255;
    constexpr unsigned char KEYTEXT_G = 255;
    constexpr unsigned char KEYTEXT_B = 255;
    constexpr unsigned char KEYTEXT_A = 250;

    constexpr unsigned char HINT_R = 198;
    constexpr unsigned char HINT_G = 202;
    constexpr unsigned char HINT_B = 212;
    constexpr unsigned char HINT_A = 240;

    constexpr int KEYCAP_H      = 38;           // 键帽高度
    constexpr int KEYCAP_PAD_X  = 14;           // 键帽左右内边距
    constexpr int KEYCAP_RADIUS = 8;
    constexpr int KEYCAP_GAP    = 9;            // 键帽与说明文字的间距
    constexpr int HINT_GAP      = 38;           // 不同提示之间的间距
    constexpr int HINT_SIZE     = 24;           // 说明文字字号
    constexpr int KEY_SIZE      = 20;           // 键帽文字字号


    // 按键提示条背后的压暗条。
    // 底部是画面最亮的地方，不加这个提示文字会和背景糊在一起。

    constexpr unsigned char HINTBAR_R = 0;
    constexpr unsigned char HINTBAR_G = 0;
    constexpr unsigned char HINTBAR_B = 0;
    constexpr unsigned char HINTBAR_A = 110;
}


// ==========================================================
// 按键提示绘制
// ==========================================================
//
// 用法：
//     DrawKeyHints(renderer, fontMgr, y,
//                  { {"←→", "调整"}, {"S", "保存"}, {"ESC", "返回"} });
//
// 整条提示水平居中。每个提示 = 圆角键帽 + 右侧说明文字。

struct KeyHint
{
    const char* key;    // 键帽上显示的字，如 "ESC"、"←→"
    const char* desc;   // 说明，如 "返回"
};


inline void DrawKeyHints(
    Renderer& renderer,
    FontManager& fontMgr,
    int y,
    std::initializer_list<KeyHint> hints,
    int centerX = UILayout::SCREEN_W / 2
){
    TTF_Font* keyFont  = fontMgr.GetFont(UILayout::KEY_SIZE);
    TTF_Font* descFont = fontMgr.GetFont(UILayout::HINT_SIZE);

    if(!keyFont || !descFont)
        return;


    // ---- 先量总宽度，才能整体居中 ----

    int totalW = 0;
    int n = 0;

    for(const auto& h : hints)
    {
        int kw = 0, kh = 0;
        TTF_SizeUTF8(keyFont, h.key, &kw, &kh);

        int dw = 0, dh = 0;
        TTF_SizeUTF8(descFont, h.desc, &dw, &dh);

        totalW += kw + UILayout::KEYCAP_PAD_X * 2;   // 键帽
        totalW += UILayout::KEYCAP_GAP;              // 键帽与说明之间
        totalW += dw;                                // 说明文字

        n++;
    }

    if(n > 1)
        totalW += UILayout::HINT_GAP * (n - 1);

    if(totalW <= 0)
        return;


    int x = centerX - totalW / 2;


    // ---- 背衬 ----
    //
    // 底部是画面最亮的区域，纯文字容易和背景糊在一起。
    // 先铺一条半透明暗色圆角条，把提示文字托起来。

    {
        int barPadX = 34;
        int barPadY = 11;

        renderer.DrawFilledRoundRect(
            x - barPadX,
            y - barPadY,
            totalW + barPadX * 2,
            UILayout::KEYCAP_H + barPadY * 2,
            UILayout::KEYCAP_RADIUS + 6,
            UILayout::HINTBAR_R,
            UILayout::HINTBAR_G,
            UILayout::HINTBAR_B,
            UILayout::HINTBAR_A
        );
    }


    // ---- 逐个画 ----

    SDL_Color keyColor = {
        UILayout::KEYTEXT_R,
        UILayout::KEYTEXT_G,
        UILayout::KEYTEXT_B,
        UILayout::KEYTEXT_A
    };

    SDL_Color descColor = {
        UILayout::HINT_R,
        UILayout::HINT_G,
        UILayout::HINT_B,
        UILayout::HINT_A
    };


    for(const auto& h : hints)
    {
        int kw = 0, kh = 0;
        TTF_SizeUTF8(keyFont, h.key, &kw, &kh);

        int dw = 0, dh = 0;
        TTF_SizeUTF8(descFont, h.desc, &dw, &dh);


        // 键帽
        int capW = kw + UILayout::KEYCAP_PAD_X * 2;

        renderer.DrawFilledRoundRect(
            x,
            y,
            capW,
            UILayout::KEYCAP_H,
            UILayout::KEYCAP_RADIUS,
            UILayout::KEYCAP_R,
            UILayout::KEYCAP_G,
            UILayout::KEYCAP_B,
            UILayout::KEYCAP_A
        );


        // 键帽文字（在键帽内水平居中、垂直居中）
        renderer.DrawText(
            h.key,
            x + (capW - kw) / 2,
            y + (UILayout::KEYCAP_H - kh) / 2,
            keyFont,
            keyColor
        );


        x += capW + UILayout::KEYCAP_GAP;


        // 说明文字（和键帽垂直居中对齐）
        renderer.DrawText(
            h.desc,
            x,
            y + (UILayout::KEYCAP_H - dh) / 2,
            descFont,
            descColor
        );


        x += dw + UILayout::HINT_GAP;
    }
}



// ==========================================================
// 菜单标题（居中标题 + 下方短横线）
// ==========================================================
//
// 原来各菜单都写死 DrawText("设置", 740, 100)，
// 但 740 对 2 字/3 字/4 字标题都不居中——
// 字越少偏得越明显（截图里「存档管理」明显偏左）。
//
// 这里按实际文字宽度算居中位置，横线也跟着居中。

inline void DrawMenuTitle(
    Renderer& renderer,
    FontManager& fontMgr,
    const char* title,
    int y,
    int lineGap = 14,       // 标题底部到横线的距离
    int lineW   = 200,      // 横线宽度（保持各菜单一致）
    int titleSize = 32
)
{
    TTF_Font* font = fontMgr.GetFont(titleSize);

    if(!font)
        return;

    int tw = 0, th = 0;
    TTF_SizeUTF8(font, title, &tw, &th);

    if(tw <= 0)
        return;

    int cx = UILayout::SCREEN_W / 2;

    // 标题水平居中
    renderer.DrawText(
        title,
        cx - tw / 2,
        y,
        font,
        SDL_Color{ 255, 255, 255, 255 }
    );

    // 横线也居中，并且和标题同宽（不够 lineW 时用 lineW，避免太短）
    int w = (tw > lineW) ? tw : lineW;

    renderer.DrawFilledRect(
        cx - w / 2,
        y + th + lineGap,
        w,
        2,
        UILayout::LINE_R,
        UILayout::LINE_G,
        UILayout::LINE_B,
        UILayout::LINE_A
    );
}





// ==========================================================
// 菜单玻璃背景
// ==========================================================
//
// 各二级菜单统一的"压暗 + 玻璃面板"组合。
//
// 用法：在 Render 最开头调用一次，之后所有内容直接画，
// 面板会自然成为背景。

inline void DrawMenuBackdrop(
    Renderer& renderer,
    float panelX, float panelY,
    float panelW, float panelH,
    float radius = 22.0f
)
{
    // 全屏压暗。背景已经是 EndScene 生成的强模糊，
    // 这里只补一点点，避免面板外太亮抢戏。
    renderer.DrawFilledRect(
        0, 0,
        UILayout::SCREEN_W, UILayout::SCREEN_H,
        0, 0, 0,
        70
    );

    // 玻璃面板
    //
    // 通透度和投影从 UIAppearance 读，可在设置里用滑条调。
    renderer.DrawGlassPanel(
        panelX, panelY, panelW, panelH,
        radius,
        0.04f, 0.045f, 0.06f,
        UIAppearance::GlassTint(),
        0.96f,
        UIAppearance::GlassShadow()
    );
}



// ==========================================================
// 右对齐文字
// ==========================================================
//
// 量出文字宽度，从 right 往左推。
// 没有字体信息时退化成左对齐（至少不会画丢）。

inline void DrawRightAlignedText(
    Renderer& renderer,
    const std::string& text,
    int right,
    int y,
    TTF_Font* font = nullptr,
    SDL_Color color = SDL_Color{ 255, 255, 255, 255 }
)
{
    if(text.empty())
        return;

    int w = 0, h = 0;

    if(font && renderer.MeasureText(text, font, w, h))
    {
        renderer.DrawText(text, right - w, y, font, color);
        return;
    }

    if(renderer.MeasureText(text, w, h))
    {
        renderer.DrawText(text, right - w, y);
        return;
    }

    renderer.DrawText(text, right, y);
}

// ==========================================================
// MenuMouseResult
// ==========================================================

enum class MenuMouseResult
{
    NONE,
    ACTIVATE,
    BACK
};


#endif