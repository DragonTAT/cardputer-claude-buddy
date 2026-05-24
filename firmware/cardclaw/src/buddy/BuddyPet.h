// BuddyPet — 桌宠渲染器。
// 移植自 anthropics/claude-desktop-buddy src/buddy.{h,cpp}。
// API 删除了 peek/scale (Cardputer 横屏只用 1×) 和 buddyRenderTo (无 landscape clock)。

#pragma once
#include <stdint.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;

class Storage;

// boot 调一次:绑定 Storage(读/写物种 idx),初始化 tick 计时器。
void buddyPetBegin(Storage* storage);

// update 里查:tick 到点 (200ms) 或 persona/species 变 → true,scene 应 markDirty。
bool buddyShouldRedraw(uint8_t personaState);

// draw 里画:bind canvas,clearArea,调当前 species 的 state 函数。
void buddyRender(M5Canvas* canvas, uint8_t personaState);

// 强制下一次 buddyShouldRedraw 返回 true (state 不变也会重画)。
void buddyInvalidate();

// 物种切换:按 'p' 时调,自动 NVS 落盘 + buddyInvalidate。
void buddyNextSpecies();

uint8_t     buddySpeciesIdx();
uint8_t     buddySpeciesCount();
const char* buddySpeciesName();

// 每物种 cpp 文件 export 的状态函数签名 + Species 结构(跟官方一致)
typedef void (*StateFn)(uint32_t tick);

struct Species {
    const char* name;
    uint16_t    bodyColor;
    StateFn     states[7];   // 0=SLEEP 1=IDLE 2=BUSY 3=ATTENTION 4=CELEBRATE 5=DIZZY 6=HEART
};
