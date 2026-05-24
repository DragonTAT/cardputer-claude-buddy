// BuddyPetCommon — 几何/颜色常量 + canvas 绑定 + print helpers。
// 移植自 anthropics/claude-desktop-buddy src/buddy_common.h + buddy.cpp
// 中的 helper 函数,API 由 TFT_eSPI 翻译到 M5GFX (LovyanGFX)。

#pragma once
#include <stdint.h>
#include <stddef.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;

// 由 BuddyPet.cpp 在每次 buddyRender 前调用,把目标 canvas 绑定到 _tgt。
void buddyBindCanvas(M5Canvas* c);

// 几何 —— 跟官方原样,species 文件按 1× 坐标写
extern const int BUDDY_X_CENTER;
extern const int BUDDY_CANVAS_W;
extern const int BUDDY_Y_BASE;
extern const int BUDDY_Y_OVERLAY;
extern const int BUDDY_CHAR_W;
extern const int BUDDY_CHAR_H;

// 颜色 RGB565 —— 跟官方原样
extern const uint16_t BUDDY_BG;
extern const uint16_t BUDDY_HEART;
extern const uint16_t BUDDY_DIM;
extern const uint16_t BUDDY_YEL;
extern const uint16_t BUDDY_WHITE;
extern const uint16_t BUDDY_CYAN;
extern const uint16_t BUDDY_GREEN;
extern const uint16_t BUDDY_PURPLE;
extern const uint16_t BUDDY_RED;
extern const uint16_t BUDDY_BLUE;

// 居中打印一行(可加 xOff 偏移)
void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff = 0);

// 打印 N 行 sprite,yOffset 加到 BUDDY_Y_BASE
void buddyPrintSprite(const char* const* lines, uint8_t nLines, int yOffset, uint16_t color, int xOff = 0);

// 单独位置 + 颜色 + print(粒子用)
void buddySetCursor(int x, int y);
void buddySetColor(uint16_t fg);
void buddyPrint(const char* s);

// 渲染前把 canvas 整块涂 BG,canvas 高度 = (BUDDY_Y_BASE + 5*BUDDY_CHAR_H + 12) = 82
void buddyClearArea();
