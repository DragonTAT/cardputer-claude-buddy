# Cardclaw Buddy 桌宠 (V2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在已 ship 的 Buddy V1 之上,移植官方 `buddy.{h,cpp}` + 18 ASCII 物种 + `stats.h`,让 BuddyScene 显示动起来的桌宠 + 等级/心情/能量系统,并加 NORMAL/PET/INFO 三视图。

**Architecture:** 移植官方 buddy 渲染器(API 翻译 TFT_eSPI → M5GFX, scale 固定 1×),18 species 是机械 patch(只改 include)。Stats 用 cardclaw Storage 取代官方 Preferences。BuddyScene 加 viewMode 状态机 + persona one-shot 跟踪。BleBridge/V1 BuddyProtocol 解析骨架 0 改动。

**Tech Stack:** arduino-cli + `m5stack:esp32` core 3.3.7 + M5Cardputer 1.1.1 + ArduinoJson 7.x(V1 已装)+ M5GFX(M5Cardputer 链上)。

**Spec:** [docs/superpowers/specs/2026-05-24-cardclaw-buddy-pet-design.md](../specs/2026-05-24-cardclaw-buddy-pet-design.md) —— 含完整数据流/键位/persona/验收/风险。

**前置**(已就绪):
- V1 已 ship,buddy/ + scenes/BuddyScene + Storage(appr/deny key) 都在。
- 编译命令 `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`(默认分区,V1 时 64% 占用,V2 估算 ~80% 仍够)。
- 烧录 `arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`。
- 串口 `./.venv/bin/python tools/serial_capture.py --reset --seconds N`。
- 工作目录 `/Users/chen/Desktop/claude/cardclaw`。
- 官方源(只读) `gh api repos/anthropics/claude-desktop-buddy/contents/src/<path>`。

**测试说明:** ESP32 + BLE + 渲染不做单元测试。每 task 验证 = `compile` + 偶尔 `upload` + `serial_capture` + 设备目视。Task 3、12 需要交互验收。

---

## File Structure

**新增 26 文件**(buddy 模块 8 + species 18):

```
firmware/cardclaw/src/buddy/
├── BuddyPet.h               接口
├── BuddyPet.cpp             buddy.cpp 移植 + 物种表
├── BuddyPetCommon.h         几何/颜色 + helper 声明
├── BuddyPetCommon.cpp       canvas 绑定 + print helpers (从 buddy.cpp 拆)
├── BuddyStats.h             stats.h 接口
├── BuddyStats.cpp           stats.h 实现,接 cardclaw Storage
├── BuddyPersona.h           PersonaState enum + persona API
├── BuddyPersona.cpp         derive + one-shot 实现
└── species/
    ├── capybara.cpp duck.cpp goose.cpp blob.cpp cat.cpp dragon.cpp
    ├── octopus.cpp owl.cpp penguin.cpp turtle.cpp snail.cpp ghost.cpp
    └── axolotl.cpp cactus.cpp robot.cpp rabbit.cpp mushroom.cpp chonk.cpp
```

**修改 6 文件**:

| 文件 | 改动 |
|---|---|
| `src/core/Storage.h` + `.cpp` | 11 个 `b_*` key + petName/owner 字符串 getter/setter |
| `src/buddy/BuddyState.h` | 加视图/边沿/one-shot 时间戳字段 |
| `src/buddy/BuddyProtocol.cpp` | 心跳分支接 stats + recentlyCompleted 边沿;cmd=owner 后落盘 |
| `src/scenes/BuddyScene.h` + `.cpp` | viewMode + 3 视图 + 新键位 + persona 计时 |

---

## Task 1: Storage 扩展(11 b_* key + 2 字符串)

**Files:**
- Modify: `firmware/cardclaw/src/core/Storage.h`
- Modify: `firmware/cardclaw/src/core/Storage.cpp`

BuddyStats 与 viewMode 都要新 NVS 字段。先把 Storage 撑起来,后续 task 都用它。

- [ ] **Step 1: 改 Storage.h**

当前 `firmware/cardclaw/src/core/Storage.h` 的 `public:` 段以 `incDenyCount();` 结尾。在 `incDenyCount();` **之后、`private:` 之前**插入新的 11 项 + 2 字符串接口:

```cpp
    // ---- Buddy V2 (pet/stats/settings) ----
    uint32_t getBuddyNap();                    void setBuddyNap(uint32_t s);
    void     getBuddyVel(uint16_t out[8]);     void setBuddyVel(const uint16_t v[8]);
    uint8_t  getBuddyVelIdx();                 void setBuddyVelIdx(uint8_t v);
    uint8_t  getBuddyVelCnt();                 void setBuddyVelCnt(uint8_t v);
    uint8_t  getBuddyLvl();                    void setBuddyLvl(uint8_t v);
    uint32_t getBuddyTok();                    void setBuddyTok(uint32_t v);
    uint8_t  getBuddySpecies();                void setBuddySpecies(uint8_t idx);
    bool     getBuddySound();                  void setBuddySound(bool v);
    uint8_t  getBuddyBri();                    void setBuddyBri(uint8_t v);

    // 字符串:cap 23 + 1 NUL。getter 写入调用方 buf,不返回 String 避免堆。
    void     getBuddyPetName(char* out, size_t cap);
    void     setBuddyPetName(const char* s);
    void     getBuddyOwner(char* out, size_t cap);
    void     setBuddyOwner(const char* s);
```

注意已经 include 了 `<stdint.h>`,**新增 include**:`#include <stddef.h>`(为 `size_t`)。如果文件顶部已有就跳过。

- [ ] **Step 2: 改 Storage.cpp 实现**

在 `firmware/cardclaw/src/core/Storage.cpp` **末尾**追加(`incDenyCount` 之后):

```cpp

// ---- Buddy V2 ----

uint32_t Storage::getBuddyNap()              { return prefs.getUInt("b_nap", 0); }
void     Storage::setBuddyNap(uint32_t s)    { prefs.putUInt("b_nap", s); }

void Storage::getBuddyVel(uint16_t out[8]) {
    size_t got = prefs.getBytes("b_vel", out, sizeof(uint16_t) * 8);
    if (got != sizeof(uint16_t) * 8) {
        for (int i = 0; i < 8; i++) out[i] = 0;
    }
}
void Storage::setBuddyVel(const uint16_t v[8]) {
    prefs.putBytes("b_vel", v, sizeof(uint16_t) * 8);
}

uint8_t  Storage::getBuddyVelIdx()           { return prefs.getUChar("b_vidx", 0); }
void     Storage::setBuddyVelIdx(uint8_t v)  { prefs.putUChar("b_vidx", v); }
uint8_t  Storage::getBuddyVelCnt()           { return prefs.getUChar("b_vcnt", 0); }
void     Storage::setBuddyVelCnt(uint8_t v)  { prefs.putUChar("b_vcnt", v); }
uint8_t  Storage::getBuddyLvl()              { return prefs.getUChar("b_lvl", 0); }
void     Storage::setBuddyLvl(uint8_t v)     { prefs.putUChar("b_lvl", v); }
uint32_t Storage::getBuddyTok()              { return prefs.getUInt("b_tok", 0); }
void     Storage::setBuddyTok(uint32_t v)    { prefs.putUInt("b_tok", v); }
uint8_t  Storage::getBuddySpecies()          { return prefs.getUChar("b_sp", 0); }
void     Storage::setBuddySpecies(uint8_t i) { prefs.putUChar("b_sp", i); }
bool     Storage::getBuddySound()            { return prefs.getBool("b_snd", false); }
void     Storage::setBuddySound(bool v)      { prefs.putBool("b_snd", v); }
uint8_t  Storage::getBuddyBri()              { return prefs.getUChar("b_bri", 2); }
void     Storage::setBuddyBri(uint8_t v)     { prefs.putUChar("b_bri", v > 4 ? 4 : v); }

void Storage::getBuddyPetName(char* out, size_t cap) {
    if (cap == 0) return;
    size_t n = prefs.getString("b_pname", out, cap);
    if (n == 0) { strncpy(out, "Buddy", cap - 1); out[cap - 1] = 0; }
}
void Storage::setBuddyPetName(const char* s) {
    prefs.putString("b_pname", s ? s : "");
}
void Storage::getBuddyOwner(char* out, size_t cap) {
    if (cap == 0) return;
    size_t n = prefs.getString("b_own", out, cap);
    if (n == 0) out[0] = 0;
}
void Storage::setBuddyOwner(const char* s) {
    prefs.putString("b_own", s ? s : "");
}
```

需要 include `<string.h>` (`strncpy`)。在 Storage.cpp 顶部已有的 include 区加 `#include <string.h>`。

`Preferences::begin` 的开闭策略:**当前 V1 Storage 的写法是构造时一次 `begin(NS, false)`,所有读写共用同一个 namespace 句柄**。读 Storage.cpp 的 `void Storage::begin()` 实现确认。我们的新方法只调 `prefs.getXxx/putXxx`,**不要自己 begin/end**。

- [ ] **Step 3: 编译验证**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
```

Expected: 编译通过。新代码未被引用,只验语法。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/core/Storage.h firmware/cardclaw/src/core/Storage.cpp
git commit -m "feat(Storage): add 11 buddy V2 NVS keys + petName/owner persistence"
```

---

## Task 2: BuddyState 字段扩展

**Files:**
- Modify: `firmware/cardclaw/src/buddy/BuddyState.h`

加视图状态 + one-shot 时间戳。所有新字段定长 + 默认值,跟 V1 风格一致。

- [ ] **Step 1: 改 BuddyState.h**

打开 `firmware/cardclaw/src/buddy/BuddyState.h`。当前末尾的字段是 `int64_t epochTime; int32_t tzOffset;` 之类。在 **struct 的最后一个字段后**(`};` 之前)插入:

```cpp

    // ---- V2 视图 ----
    enum ViewMode : uint8_t { V_NORMAL, V_PET, V_INFO };
    ViewMode viewMode = V_NORMAL;
    uint8_t  petPage  = 0;     // 0..1
    uint8_t  infoPage = 0;     // 0..5

    // ---- V2 边沿与 one-shot 时间戳(0 = 不激活) ----
    int      prevRunning      = 0;
    uint32_t recentlyCompletedUntil = 0;
    uint32_t heartUntil       = 0;
    uint32_t dizzyUntil       = 0;
    uint32_t celebrateUntil   = 0;
    uint32_t sleepingSince    = 0;
    uint32_t lastInputMs      = 0;
    uint32_t promptArrivedMs  = 0;
    bool     hadPromptLastTick = false;     // hasPrompt 边沿检测用

    // ---- V2 DIZZY ring(30s 内 3 deny) ----
    uint32_t denyTimes[3] = {0, 0, 0};
    uint8_t  denyHead     = 0;

    // ---- V2 stats 缓存(展示用,BuddyStats 反向同步) ----
    uint32_t level       = 0;
    uint32_t tokensTotal = 0;
```

- [ ] **Step 2: 编译验证**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -2
```

Expected: 编译通过。BuddyState 是 V1 已被 BuddyScene/Protocol 持有的结构,加字段不影响现有引用。

- [ ] **Step 3: 提交**

```bash
git add firmware/cardclaw/src/buddy/BuddyState.h
git commit -m "feat(BuddyState): add V2 view/one-shot/deny-ring fields"
```

---

## Task 3: BuddyPetCommon + BuddyPet 骨架 + capybara 端到端

**Files:**
- Create: `firmware/cardclaw/src/buddy/BuddyPetCommon.h`
- Create: `firmware/cardclaw/src/buddy/BuddyPetCommon.cpp`
- Create: `firmware/cardclaw/src/buddy/BuddyPet.h`
- Create: `firmware/cardclaw/src/buddy/BuddyPet.cpp`
- Create: `firmware/cardclaw/src/buddy/species/capybara.cpp`
- Modify: `firmware/cardclaw/src/scenes/BuddyScene.cpp`(临时:在 CONNECTED 空闲面板顶部调 buddyRender 验证渲染)

把 buddy 模块骨架立起来,1 个物种端到端能渲染。后续 task 4 批量加剩余 17 个。

- [ ] **Step 1: 写 BuddyPetCommon.h**

```bash
mkdir -p firmware/cardclaw/src/buddy/species
```

写入 `firmware/cardclaw/src/buddy/BuddyPetCommon.h`:

```cpp
// BuddyPetCommon — 几何/颜色常量 + canvas 绑定 + print helpers。
// 移植自 anthropics/claude-desktop-buddy src/buddy_common.h + buddy.cpp
// 中的 helper 函数,API 由 TFT_eSPI 翻译到 M5GFX (LovyanGFX)。

#pragma once
#include <stdint.h>
#include <stddef.h>

namespace m5gfx { class LGFXBase; }
using LGFXBase = m5gfx::LGFXBase;

// 由 BuddyPet.cpp 在每次 buddyRender 前调用,把目标 canvas 绑定到 _tgt。
void buddyBindCanvas(LGFXBase* c);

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
```

`LGFXBase` 是 M5GFX 的渲染基类,M5Canvas 和 M5.Display 都派生自它,绑定时灵活。

- [ ] **Step 2: 写 BuddyPetCommon.cpp**

写入 `firmware/cardclaw/src/buddy/BuddyPetCommon.cpp`:

```cpp
#include "BuddyPetCommon.h"
#include <M5GFX.h>
#include <string.h>

// 几何 —— 跟官方 buddy.cpp 一致
const int BUDDY_X_CENTER  = 67;
const int BUDDY_CANVAS_W  = 135;
const int BUDDY_Y_BASE    = 30;
const int BUDDY_Y_OVERLAY = 6;
const int BUDDY_CHAR_W    = 6;
const int BUDDY_CHAR_H    = 8;

// 颜色 —— 跟官方 buddy.cpp 一致 (RGB565)
const uint16_t BUDDY_BG     = 0x0000;
const uint16_t BUDDY_HEART  = 0xF810;
const uint16_t BUDDY_DIM    = 0x8410;
const uint16_t BUDDY_YEL    = 0xFFE0;
const uint16_t BUDDY_WHITE  = 0xFFFF;
const uint16_t BUDDY_CYAN   = 0x07FF;
const uint16_t BUDDY_GREEN  = 0x07E0;
const uint16_t BUDDY_PURPLE = 0xA01F;
const uint16_t BUDDY_RED    = 0xF800;
const uint16_t BUDDY_BLUE   = 0x041F;

static LGFXBase* _tgt = nullptr;

void buddyBindCanvas(LGFXBase* c) { _tgt = c; }

void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff) {
    if (!_tgt) return;
    int len = strlen(line);
    int w = len * BUDDY_CHAR_W;
    int x = BUDDY_X_CENTER - w / 2 + xOff;
    _tgt->setTextColor(color, BUDDY_BG);
    _tgt->setCursor(x, yPx);
    for (int i = 0; i < len; i++) _tgt->print(line[i]);
}

void buddyPrintSprite(const char* const* lines, uint8_t nLines, int yOffset, uint16_t color, int xOff) {
    if (!_tgt) return;
    _tgt->setTextSize(1);
    for (uint8_t i = 0; i < nLines; i++) {
        buddyPrintLine(lines[i], BUDDY_Y_BASE + yOffset + i * BUDDY_CHAR_H, color, xOff);
    }
}

void buddySetCursor(int x, int y) {
    if (!_tgt) return;
    _tgt->setCursor(x, y);
}

void buddySetColor(uint16_t fg) {
    if (!_tgt) return;
    _tgt->setTextColor(fg, BUDDY_BG);
}

void buddyPrint(const char* s) {
    if (!_tgt) return;
    _tgt->setTextSize(1);
    _tgt->print(s);
}

void buddyClearArea() {
    if (!_tgt) return;
    _tgt->fillRect(0, 0, BUDDY_CANVAS_W,
                   BUDDY_Y_BASE + 5 * BUDDY_CHAR_H + 12, BUDDY_BG);
}
```

- [ ] **Step 3: 写 BuddyPet.h**

写入 `firmware/cardclaw/src/buddy/BuddyPet.h`:

```cpp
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
```

- [ ] **Step 4: 写 BuddyPet.cpp**

写入 `firmware/cardclaw/src/buddy/BuddyPet.cpp`:

```cpp
// BuddyPet.cpp — 移植自 anthropics/claude-desktop-buddy src/buddy.cpp。
// 删除:_scale/peek (只用 1×)、buddyRenderTo (无 landscape clock)。
// 替换:Preferences 读写物种 idx → cardclaw Storage。

#include "BuddyPet.h"
#include "BuddyPetCommon.h"
#include "../core/Storage.h"
#include <M5GFX.h>
#include <Arduino.h>
#include <string.h>

// 物种 extern 声明 —— 每加一个 species 文件,这里加一行 + SPECIES_TABLE 加一个指针。
extern const Species CAPYBARA_SPECIES;
// (Task 4 加余下 17 个 extern)

static const Species* SPECIES_TABLE[] = {
    &CAPYBARA_SPECIES,
    // (Task 4 加余下 17 个)
};
static const uint8_t N_SPECIES = sizeof(SPECIES_TABLE) / sizeof(SPECIES_TABLE[0]);

static Storage* _storage     = nullptr;
static uint8_t  _currentIdx  = 0;
static uint32_t _tickCount   = 0;
static uint32_t _nextTickAt  = 0;
static const uint32_t TICK_MS = 200;

static uint8_t _lastDrawnState   = 0xFF;
static uint8_t _lastDrawnSpecies = 0xFF;

void buddyPetBegin(Storage* storage) {
    _storage = storage;
    _tickCount = 0;
    _nextTickAt = 0;
    _lastDrawnState = 0xFF;
    _lastDrawnSpecies = 0xFF;
    if (_storage) {
        uint8_t saved = _storage->getBuddySpecies();
        if (saved < N_SPECIES) _currentIdx = saved;
    }
}

void buddyInvalidate() {
    _lastDrawnState = 0xFF;
}

bool buddyShouldRedraw(uint8_t personaState) {
    if (personaState >= 7) personaState = 1;  // IDLE
    uint32_t now = millis();
    bool tickDue = (int32_t)(now - _nextTickAt) >= 0;
    bool stateChanged = personaState != _lastDrawnState || _currentIdx != _lastDrawnSpecies;
    return tickDue || stateChanged;
}

void buddyRender(M5Canvas* canvas, uint8_t personaState) {
    if (!canvas) return;
    if (personaState >= 7) personaState = 1;

    uint32_t now = millis();
    if ((int32_t)(now - _nextTickAt) >= 0) {
        _nextTickAt = now + TICK_MS;
        _tickCount++;
    }
    _lastDrawnState   = personaState;
    _lastDrawnSpecies = _currentIdx;

    buddyBindCanvas(canvas);
    buddyClearArea();

    const Species* sp = SPECIES_TABLE[_currentIdx];
    if (sp && sp->states[personaState]) {
        sp->states[personaState](_tickCount);
    }
}

void buddyNextSpecies() {
    _currentIdx = (_currentIdx + 1) % N_SPECIES;
    if (_storage) _storage->setBuddySpecies(_currentIdx);
    buddyInvalidate();
}

uint8_t buddySpeciesIdx()    { return _currentIdx; }
uint8_t buddySpeciesCount()  { return N_SPECIES; }
const char* buddySpeciesName() {
    return SPECIES_TABLE[_currentIdx]->name;
}
```

- [ ] **Step 5: 拉官方 capybara.cpp,生成 cardclaw 版本**

下载官方原文(看一眼,理解结构):

```bash
gh api repos/anthropics/claude-desktop-buddy/contents/src/buddies/capybara.cpp \
  | python3 -c "import json,sys,base64; print(base64.b64decode(json.load(sys.stdin)['content']).decode())" \
  > /tmp/capybara_official.cpp
```

把 `/tmp/capybara_official.cpp` 复制到 `firmware/cardclaw/src/buddy/species/capybara.cpp`:

```bash
cp /tmp/capybara_official.cpp firmware/cardclaw/src/buddy/species/capybara.cpp
```

然后做这 4 处编辑(精确替换,不要碰中间的 ASCII 数据 + tick 逻辑):

打开 `firmware/cardclaw/src/buddy/species/capybara.cpp`,在文件顶部:

替换:

```diff
-#include "../buddy.h"
-#include "../buddy_common.h"
-#include <M5StickCPlus.h>
+#include "../BuddyPet.h"
+#include "../BuddyPetCommon.h"
 #include <string.h>
-
-extern TFT_eSprite spr;
```

也就是:
- 第 1 行 `#include "../buddy.h"` → `#include "../BuddyPet.h"`
- 第 2 行 `#include "../buddy_common.h"` → `#include "../BuddyPetCommon.h"`
- 删 `#include <M5StickCPlus.h>` 那行
- 删 `extern TFT_eSprite spr;` 那行(可能跟空行连在一起,只删 extern 那行)

文件**底部**应该有 `const Species CAPYBARA_SPECIES = { "capybara", 0x..., { capybara::doSleep, capybara::doIdle, ... } };` 这一行 —— **不改**。

- [ ] **Step 6: 临时在 BuddyScene 调 buddyRender 验证**

打开 `firmware/cardclaw/src/scenes/BuddyScene.cpp`。在顶部 include 区**加**:

```cpp
#include "../buddy/BuddyPet.h"
```

在 `BuddyScene::onEnter()` 末尾(`markDirty();` 之前)**加**一行:

```cpp
    buddyPetBegin(&storage_);
```

然后改 `BuddyScene::draw()` 的 **CONNECTED 空闲分支**(`} else {` 之后,`c.setTextColor(WHITE, BLACK);` 之前)插入测试调用:

```cpp
        // V2 spike: 渲染 pet 到屏幕左半幅
        buddyRender(&c, 1);  // 1 = IDLE
```

注意 `c` 是 `M5Canvas&` 参数名(看 BuddyScene::draw 签名确认)。

- [ ] **Step 7: 编译 + 烧录**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -5
```

Expected: 编译通过,Sketch 体积涨到 ~880KB(因为加了 capybara 的 ~11KB 数据 + 桥接代码)。**记下体积百分比**;若超 95% 报警,此 plan 后续 task 都要换 huge_app 分区(见 V1 plan task 1)。

```bash
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```

Expected: `Hash of data verified.`

- [ ] **Step 8: 设备验收**

`./.venv/bin/python tools/serial_capture.py --reset --seconds 4`

Expected: 无 panic / backtrace。

**目视验证**:Cardputer 启动 → 主屏 → → 切到 AI → 选 Buddy → Enter → BuddyScene。屏幕左半幅(x=0..135 区)应该出现 capybara ASCII 动画(每 200ms 一帧,头/眼/身体在轻微动)。右半幅仍是 V1 的 DISCONNECTED 提示文字。

若画面空白或乱码 → 排查 `buddyBindCanvas` 调用顺序、`_tgt` 是否非 null、字体是否设过(M5GFX 默认字体 `&fonts::Font0` 应该跟 TFT_eSPI 一致 6×8 像素)。

- [ ] **Step 9: 提交**

```bash
git add firmware/cardclaw/src/buddy/BuddyPet.h \
        firmware/cardclaw/src/buddy/BuddyPet.cpp \
        firmware/cardclaw/src/buddy/BuddyPetCommon.h \
        firmware/cardclaw/src/buddy/BuddyPetCommon.cpp \
        firmware/cardclaw/src/buddy/species/capybara.cpp \
        firmware/cardclaw/src/scenes/BuddyScene.cpp
git commit -m "feat(buddy): port BuddyPet renderer + capybara species, render verified

Sketch <实际%>%. M5GFX/TFT_eSPI API translates 1:1 for text-only ASCII art.
buddyRender wired into BuddyScene draw as spike — proper layout comes
in Task 8 (NORMAL view)."
```

---

## Task 4: 移植余下 17 个 species

**Files:**
- Create: `firmware/cardclaw/src/buddy/species/{duck,goose,blob,cat,dragon,octopus,owl,penguin,turtle,snail,ghost,axolotl,cactus,robot,rabbit,mushroom,chonk}.cpp` (17 个)
- Modify: `firmware/cardclaw/src/buddy/BuddyPet.cpp`(加 extern + SPECIES_TABLE 项)

机械 patch,跟 Task 3 Step 5 完全同步骤。分 3 个 commit 按字母分组,每组烧录验证渲染。

### 4A. 6 个物种 (axolotl blob cactus cat chonk dragon)

- [ ] **Step 1: 批量下载 + patch**

```bash
for sp in axolotl blob cactus cat chonk dragon; do
  gh api repos/anthropics/claude-desktop-buddy/contents/src/buddies/$sp.cpp \
    | python3 -c "import json,sys,base64; print(base64.b64decode(json.load(sys.stdin)['content']).decode())" \
    > firmware/cardclaw/src/buddy/species/$sp.cpp
  # 4 处替换
  sed -i '' 's|^#include "../buddy.h"$|#include "../BuddyPet.h"|' firmware/cardclaw/src/buddy/species/$sp.cpp
  sed -i '' 's|^#include "../buddy_common.h"$|#include "../BuddyPetCommon.h"|' firmware/cardclaw/src/buddy/species/$sp.cpp
  sed -i '' '/^#include <M5StickCPlus.h>$/d'    firmware/cardclaw/src/buddy/species/$sp.cpp
  sed -i '' '/^extern TFT_eSprite spr;$/d'      firmware/cardclaw/src/buddy/species/$sp.cpp
done
```

Sanity check: 每个文件应该有且仅有一个 `const Species <NAME>_SPECIES = {` 行,且仍 include 了 `<string.h>`:

```bash
for sp in axolotl blob cactus cat chonk dragon; do
  echo "--- $sp ---"
  grep -c "const Species" firmware/cardclaw/src/buddy/species/$sp.cpp
  head -5 firmware/cardclaw/src/buddy/species/$sp.cpp
done
```

Expected: 每个输出 `1` + 头 5 行是 `#include "../BuddyPet.h"` `#include "../BuddyPetCommon.h"` `#include <string.h>` ... + namespace 行。

- [ ] **Step 2: 改 BuddyPet.cpp 加注册**

打开 `firmware/cardclaw/src/buddy/BuddyPet.cpp`。在 `extern const Species CAPYBARA_SPECIES;` **之后**加:

```cpp
extern const Species AXOLOTL_SPECIES;
extern const Species BLOB_SPECIES;
extern const Species CACTUS_SPECIES;
extern const Species CAT_SPECIES;
extern const Species CHONK_SPECIES;
extern const Species DRAGON_SPECIES;
```

在 `SPECIES_TABLE[]` 数组内,`&CAPYBARA_SPECIES,` 后**追加**:

```cpp
    &AXOLOTL_SPECIES,
    &BLOB_SPECIES,
    &CACTUS_SPECIES,
    &CAT_SPECIES,
    &CHONK_SPECIES,
    &DRAGON_SPECIES,
```

- [ ] **Step 3: 编译验证**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
```

Expected: 编译通过,Sketch 体积涨约 70KB(6 × ~11KB)。若编译报错:

- `'class X' has no member named ...` —— species cpp 用了 `TFT_eSprite` 类型,检查 sed 是否漏改某个 species
- 重复定义 `const Species X_SPECIES` —— 检查文件是否有重复行
- 找不到 `buddyPrintLine` 等 —— include 路径错,检查 sed 替换结果

- [ ] **Step 4: 烧录 + 目视验证物种循环**

```bash
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```

注意:Task 11 才接 `p` 切物种键,这里**用临时手段**验证。

临时改一下 `buddyPetBegin` 起始 idx(本 task 末尾还原)。在 `BuddyPet.cpp` 的 `buddyPetBegin` 末尾,临时把:

```cpp
    if (saved < N_SPECIES) _currentIdx = saved;
```

改为:

```cpp
    if (saved < N_SPECIES) _currentIdx = saved;
    _currentIdx = (millis() / 5000) % N_SPECIES;   // TEMP: 每 5s 自动循环验证
```

编译烧录,看屏幕每 5s 切一个物种(用 buddyInvalidate 实测可能没自动触发,可以临时再加 invalidate 周期调用;否则**重启**也能验证每次起始物种不同)。

最简的临时验证:每次 `arduino-cli upload` 后串口看到 boot 时,串口打印当前 species。临时在 buddyPetBegin 末尾加:

```cpp
    Serial.printf("[buddy] starting species: %u (%s)\n", _currentIdx, SPECIES_TABLE[_currentIdx]->name);
```

重启几次(或临时改 `_currentIdx = N` 手动测每个),目视确认每个物种的 IDLE 动画都能正常显示。

- [ ] **Step 5: 删临时验证代码**

把 `_currentIdx = (millis() / 5000) % N_SPECIES;` 和 `Serial.printf("[buddy] starting species: ...` 这两行删掉,恢复 buddyPetBegin 干净版本。

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -2
```

Expected: 编译通过,体积无变化。

- [ ] **Step 6: 提交**

```bash
git add firmware/cardclaw/src/buddy/species/axolotl.cpp \
        firmware/cardclaw/src/buddy/species/blob.cpp \
        firmware/cardclaw/src/buddy/species/cactus.cpp \
        firmware/cardclaw/src/buddy/species/cat.cpp \
        firmware/cardclaw/src/buddy/species/chonk.cpp \
        firmware/cardclaw/src/buddy/species/dragon.cpp \
        firmware/cardclaw/src/buddy/BuddyPet.cpp
git commit -m "feat(buddy): port species batch 1/3 (axolotl blob cactus cat chonk dragon)"
```

### 4B. 6 个物种 (duck ghost goose mushroom octopus owl)

跟 4A 完全相同步骤,只换名字:

- [ ] **Step 1**:`for sp in duck ghost goose mushroom octopus owl; do ... done`(同 4A Step 1 命令模板)
- [ ] **Step 2**:BuddyPet.cpp 加 6 个 extern + SPECIES_TABLE 6 项(按字母位置插入,顺序按官方表:`...CAT, DRAGON, OCTOPUS, OWL, PENGUIN...`)
- [ ] **Step 3**:编译验证 → 体积 +70KB
- [ ] **Step 4**:烧录 → 目视 6 个新物种 OK(同 4A 的临时验证手段)
- [ ] **Step 5**:删临时验证(若 4A 已删则跳过)
- [ ] **Step 6**:提交 `git commit -m "feat(buddy): port species batch 2/3 (duck ghost goose mushroom octopus owl)"`

**注意 BuddyPet.cpp 数组顺序**:跟官方 `SPECIES_TABLE` 完全一致 `capybara duck goose blob cat dragon octopus owl penguin turtle snail ghost axolotl cactus robot rabbit mushroom chonk`。但因为分批 commit 顺序不一样,允许暂时偏离 —— Task 4C 末尾一次性整理到官方顺序。

### 4C. 5 个物种 (penguin rabbit robot snail turtle) + 整理顺序

- [ ] **Step 1**:`for sp in penguin rabbit robot snail turtle; do ... done`
- [ ] **Step 2**:加 extern 5 个
- [ ] **Step 3**:整理 `SPECIES_TABLE[]` 到官方顺序:

把整个 SPECIES_TABLE 重写为:

```cpp
static const Species* SPECIES_TABLE[] = {
    &CAPYBARA_SPECIES, &DUCK_SPECIES, &GOOSE_SPECIES, &BLOB_SPECIES,
    &CAT_SPECIES, &DRAGON_SPECIES, &OCTOPUS_SPECIES, &OWL_SPECIES,
    &PENGUIN_SPECIES, &TURTLE_SPECIES, &SNAIL_SPECIES, &GHOST_SPECIES,
    &AXOLOTL_SPECIES, &CACTUS_SPECIES, &ROBOT_SPECIES, &RABBIT_SPECIES,
    &MUSHROOM_SPECIES, &CHONK_SPECIES,
};
```

extern 声明可以保持加入顺序(它们只是声明,顺序无所谓)。

- [ ] **Step 4**:编译,确认 `N_SPECIES = 18`(临时打印 `Serial.printf("[buddy] %u species\n", N_SPECIES);` 验证一次再删)
- [ ] **Step 5**:烧录,目视 5 个新物种
- [ ] **Step 6**:`git commit -m "feat(buddy): port species batch 3/3 (penguin rabbit robot snail turtle), full 18-species table"`

---

## Task 5: BuddyStats 移植

**Files:**
- Create: `firmware/cardclaw/src/buddy/BuddyStats.h`
- Create: `firmware/cardclaw/src/buddy/BuddyStats.cpp`

移植官方 `stats.h` (header-only) 为 .h/.cpp 双文件,把 `Preferences` 直接调用改成 `Storage` 接口。

- [ ] **Step 1: 写 BuddyStats.h**

写入 `firmware/cardclaw/src/buddy/BuddyStats.h`:

```cpp
// BuddyStats — 移植自 anthropics/claude-desktop-buddy src/stats.h。
// 行为同官方;落盘从 Preferences("buddy" namespace) 改成 cardclaw Storage 的 b_* keys。

#pragma once
#include <stdint.h>
#include <stddef.h>

class Storage;

static const uint32_t TOKENS_PER_LEVEL = 50000;

struct Stats {
    uint32_t napSeconds;
    uint32_t approvals;       // 用 32-bit 复用 V1 的 appr/deny key
    uint32_t denials;
    uint16_t velocity[8];
    uint8_t  velIdx;
    uint8_t  velCount;
    uint8_t  level;
    uint32_t tokens;
};

void statsBegin(Storage* storage);                 // boot:load NVS
const Stats& stats();

void statsOnApproval(uint32_t secondsToRespond);   // 写 NVS (approvals + velocity)
void statsOnDenial();                              // 写 NVS (denials)
void statsOnNapEnd(uint32_t seconds);              // 写 NVS (napSeconds)
void statsOnBridgeTokens(uint32_t bridgeTotal);    // 累加,跨级才写 NVS
bool statsPollLevelUp();                           // 消费 level-up 标志
void statsOnWake();                                // 退出 sleep 时调,刷 energy 基线

uint16_t statsMedianVelocity();
uint8_t  statsMoodTier();
uint8_t  statsFedProgress();
uint8_t  statsEnergyTier();

// Pet/owner 名 + 设置(走 Storage,封一层避免 BuddyScene 直接拿 Storage)
const char* petName();
void        petNameSet(const char* s);
const char* ownerName();
void        ownerSet(const char* s);
bool        buddySoundOn();      void buddySetSound(bool v);
uint8_t     buddyBrightness();   void buddySetBrightness(uint8_t v);  // 0..4
```

- [ ] **Step 2: 写 BuddyStats.cpp**

写入 `firmware/cardclaw/src/buddy/BuddyStats.cpp`:

```cpp
// BuddyStats.cpp — 跟官方 stats.h 逻辑一致,Preferences 调用换 Storage。

#include "BuddyStats.h"
#include "../core/Storage.h"
#include <Arduino.h>
#include <string.h>

static Storage* _storage = nullptr;
static Stats    _stats   = {};
static bool     _dirty   = false;

static char _petName[24] = "Buddy";
static char _ownerName[32] = {0};

static uint32_t _lastBridgeTokens = 0;
static bool     _tokensSynced     = false;
static bool     _levelUpPending   = false;

static uint32_t _lastNapEndMs = 0;
static uint8_t  _energyAtNap  = 3;

// V1 已有的 appr/deny 计数复用 storage 的 incApprCount/getApprCount
// (V1 用 incApprCount, V2 直接用 stats.approvals 写)。这里为统一,V2 用 set 直写。

static void saveAll() {
    if (!_storage || !_dirty) return;
    _storage->setBuddyNap(_stats.napSeconds);
    // V1 的 appr/deny key 沿用
    // (Storage::incApprCount 只 +1;V2 stats 已自己计数完,直接 putUInt)
    // 用底层 prefs 写需要 friend;为简化,V2 在 BuddyStats 自己持有计数,
    // 写 NVS 时通过新 set 方法。
    _storage->setBuddyVel(_stats.velocity);
    _storage->setBuddyVelIdx(_stats.velIdx);
    _storage->setBuddyVelCnt(_stats.velCount);
    _storage->setBuddyLvl(_stats.level);
    _storage->setBuddyTok(_stats.tokens);
    _dirty = false;
}

void statsBegin(Storage* storage) {
    _storage = storage;
    if (!_storage) return;
    _stats.napSeconds = _storage->getBuddyNap();
    _stats.approvals  = _storage->getApprCount();
    _stats.denials    = _storage->getDenyCount();
    _storage->getBuddyVel(_stats.velocity);
    _stats.velIdx     = _storage->getBuddyVelIdx();
    _stats.velCount   = _storage->getBuddyVelCnt();
    _stats.level      = _storage->getBuddyLvl();
    _stats.tokens     = _storage->getBuddyTok();
    if (_stats.tokens == 0 && _stats.level > 0) {
        _stats.tokens = (uint32_t)_stats.level * TOKENS_PER_LEVEL;
    }
    _storage->getBuddyPetName(_petName, sizeof(_petName));
    _storage->getBuddyOwner(_ownerName, sizeof(_ownerName));
}

const Stats& stats() { return _stats; }

void statsOnApproval(uint32_t secondsToRespond) {
    _stats.approvals++;
    if (_storage) _storage->incApprCount();      // 复用 V1 appr key
    _stats.velocity[_stats.velIdx] = (uint16_t)(secondsToRespond > 65535u ? 65535u : secondsToRespond);
    _stats.velIdx = (_stats.velIdx + 1) % 8;
    if (_stats.velCount < 8) _stats.velCount++;
    _dirty = true; saveAll();
}

void statsOnDenial() {
    _stats.denials++;
    if (_storage) _storage->incDenyCount();      // 复用 V1 deny key
    _dirty = true; saveAll();
}

void statsOnNapEnd(uint32_t seconds) {
    _stats.napSeconds += seconds;
    _dirty = true; saveAll();
}

void statsOnBridgeTokens(uint32_t bridgeTotal) {
    if (!_tokensSynced) {
        _lastBridgeTokens = bridgeTotal;
        _tokensSynced = true;
        return;
    }
    if (bridgeTotal < _lastBridgeTokens) {
        _lastBridgeTokens = bridgeTotal;
        return;
    }
    uint32_t delta = bridgeTotal - _lastBridgeTokens;
    _lastBridgeTokens = bridgeTotal;
    if (delta == 0) return;

    uint8_t lvlBefore = (uint8_t)(_stats.tokens / TOKENS_PER_LEVEL);
    _stats.tokens += delta;
    uint8_t lvlAfter = (uint8_t)(_stats.tokens / TOKENS_PER_LEVEL);

    if (lvlAfter > lvlBefore) {
        _stats.level = lvlAfter;
        _levelUpPending = true;
        _dirty = true; saveAll();
    }
}

bool statsPollLevelUp() {
    bool r = _levelUpPending;
    _levelUpPending = false;
    return r;
}

void statsOnWake() {
    _lastNapEndMs = millis();
    _energyAtNap = 5;
}

uint16_t statsMedianVelocity() {
    if (_stats.velCount == 0) return 0;
    uint16_t tmp[8];
    memcpy(tmp, _stats.velocity, sizeof(tmp));
    uint8_t n = _stats.velCount;
    for (uint8_t i = 1; i < n; i++) {
        uint16_t k = tmp[i]; int8_t j = i - 1;
        while (j >= 0 && tmp[j] > k) { tmp[j+1] = tmp[j]; j--; }
        tmp[j+1] = k;
    }
    return tmp[n / 2];
}

uint8_t statsMoodTier() {
    uint16_t vel = statsMedianVelocity();
    int8_t tier;
    if (vel == 0) tier = 2;
    else if (vel < 15) tier = 4;
    else if (vel < 30) tier = 3;
    else if (vel < 60) tier = 2;
    else if (vel < 120) tier = 1;
    else tier = 0;
    uint32_t a = _stats.approvals, d = _stats.denials;
    if (a + d >= 3) {
        if (d > a) tier -= 2;
        else if (d * 2 > a) tier -= 1;
    }
    if (tier < 0) tier = 0;
    return (uint8_t)tier;
}

uint8_t statsEnergyTier() {
    if (_lastNapEndMs == 0) return 3;             // boot 默认
    uint32_t hoursSince = (millis() - _lastNapEndMs) / 3600000;
    int8_t e = (int8_t)_energyAtNap - (int8_t)(hoursSince / 2);
    if (e < 0) e = 0; if (e > 5) e = 5;
    return (uint8_t)e;
}

uint8_t statsFedProgress() {
    return (uint8_t)((_stats.tokens % TOKENS_PER_LEVEL) / (TOKENS_PER_LEVEL / 10));
}

// 安全字符串拷贝:过滤 JSON 危险字符(同官方 _safeCopy)
static void safeCopy(char* dst, size_t dstLen, const char* src) {
    if (!src || dstLen == 0) { if (dstLen) dst[0] = 0; return; }
    size_t j = 0;
    for (size_t i = 0; src[i] && j < dstLen - 1; i++) {
        char c = src[i];
        if (c != '"' && c != '\\' && c >= 0x20) dst[j++] = c;
    }
    dst[j] = 0;
}

const char* petName() { return _petName; }
void petNameSet(const char* s) {
    safeCopy(_petName, sizeof(_petName), s);
    if (_storage) _storage->setBuddyPetName(_petName);
}

const char* ownerName() { return _ownerName; }
void ownerSet(const char* s) {
    safeCopy(_ownerName, sizeof(_ownerName), s);
    if (_storage) _storage->setBuddyOwner(_ownerName);
}

bool buddySoundOn() {
    return _storage ? _storage->getBuddySound() : false;
}
void buddySetSound(bool v) {
    if (_storage) _storage->setBuddySound(v);
}

uint8_t buddyBrightness() {
    return _storage ? _storage->getBuddyBri() : 2;
}
void buddySetBrightness(uint8_t v) {
    if (v > 4) v = 4;
    if (_storage) _storage->setBuddyBri(v);
}
```

- [ ] **Step 3: 编译验证**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
```

Expected: 编译通过。BuddyStats 未被引用,只验语法。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/buddy/BuddyStats.h firmware/cardclaw/src/buddy/BuddyStats.cpp
git commit -m "feat(buddy): port BuddyStats from official stats.h, backed by Storage"
```

---

## Task 6: BuddyPersona(derive + one-shot)

**Files:**
- Create: `firmware/cardclaw/src/buddy/BuddyPersona.h`
- Create: `firmware/cardclaw/src/buddy/BuddyPersona.cpp`

Persona 推导逻辑 + one-shot 状态管理。

- [ ] **Step 1: 写 BuddyPersona.h**

写入 `firmware/cardclaw/src/buddy/BuddyPersona.h`:

```cpp
// BuddyPersona — 桌宠 persona 推导 + one-shot 跟踪。
// 基础 persona 跟官方 derive() 一致;one-shot 覆盖(HEART/DIZZY/CELEBRATE/SLEEP)
// 通过 BuddyState 的时间戳字段表达,personaActive() 按优先级查。

#pragma once
#include <stdint.h>

enum PersonaState : uint8_t {
    P_SLEEP = 0, P_IDLE = 1, P_BUSY = 2, P_ATTENTION = 3,
    P_CELEBRATE = 4, P_DIZZY = 5, P_HEART = 6
};

struct BuddyState;

// 仅基础推导(忽略 one-shot)
PersonaState personaDerive(const BuddyState& s);

// 综合 one-shot 覆盖,返回当前应渲染的 state
PersonaState personaActive(const BuddyState& s);

// 任何键按下时调:刷新 lastInputMs;若在 SLEEP 则唤醒(写 napSeconds + 清 sleepingSince)
void personaOnInput(BuddyState& s);

// approve 触发:若 5s 内 → HEART 2s
void personaOnApprove(BuddyState& s, uint32_t respSec);

// deny 触发:推进 denyTimes ring;若 30s 内攒满 3 个 → DIZZY 2s
void personaOnDeny(BuddyState& s);

// level up 触发:CELEBRATE 5s
void personaOnLevelUp(BuddyState& s);

// update 里每帧调:检查 30s idle → 触发 SLEEP one-shot
void personaTickIdleSleep(BuddyState& s);

// update 里每帧调:running 边沿(>0 → 0)+ hasPrompt 边沿(false → true)
// 内部更新 BuddyState 的 prevRunning/hadPromptLastTick/recentlyCompletedUntil/promptArrivedMs
// 若 hasPrompt 边沿 → wakes from sleep
void personaTickEdges(BuddyState& s);
```

- [ ] **Step 2: 写 BuddyPersona.cpp**

写入 `firmware/cardclaw/src/buddy/BuddyPersona.cpp`:

```cpp
#include "BuddyPersona.h"
#include "BuddyState.h"
#include "BuddyStats.h"
#include <Arduino.h>

PersonaState personaDerive(const BuddyState& s) {
    if (s.conn != BuddyState::CONNECTED) return P_IDLE;
    if (s.hasPrompt || s.waiting > 0)    return P_ATTENTION;
    if (s.running >= 3)                  return P_BUSY;
    return P_IDLE;
}

PersonaState personaActive(const BuddyState& s) {
    uint32_t now = millis();
    if (s.dizzyUntil > now)              return P_DIZZY;
    if (s.heartUntil > now)              return P_HEART;
    if (s.celebrateUntil > now)          return P_CELEBRATE;
    if (s.recentlyCompletedUntil > now)  return P_CELEBRATE;
    if (s.sleepingSince != 0)            return P_SLEEP;
    return personaDerive(s);
}

void personaOnInput(BuddyState& s) {
    uint32_t now = millis();
    s.lastInputMs = now;
    if (s.sleepingSince != 0) {
        uint32_t napSec = (now - s.sleepingSince) / 1000;
        statsOnNapEnd(napSec);
        statsOnWake();
        s.sleepingSince = 0;
    }
}

void personaOnApprove(BuddyState& s, uint32_t respSec) {
    if (respSec < 5) {
        s.heartUntil = millis() + 2000;
    }
}

void personaOnDeny(BuddyState& s) {
    uint32_t now = millis();
    s.denyTimes[s.denyHead] = now;
    s.denyHead = (s.denyHead + 1) % 3;
    bool allRecent =
        s.denyTimes[0] != 0 && (now - s.denyTimes[0]) < 30000 &&
        s.denyTimes[1] != 0 && (now - s.denyTimes[1]) < 30000 &&
        s.denyTimes[2] != 0 && (now - s.denyTimes[2]) < 30000;
    if (allRecent) {
        s.dizzyUntil = now + 2000;
        // 清 ring 防止下一个 deny 立刻再触发
        s.denyTimes[0] = s.denyTimes[1] = s.denyTimes[2] = 0;
    }
}

void personaOnLevelUp(BuddyState& s) {
    s.celebrateUntil = millis() + 5000;
}

void personaTickIdleSleep(BuddyState& s) {
    uint32_t now = millis();
    if (s.sleepingSince != 0) return;                    // 已在 sleep
    if (s.lastInputMs == 0) { s.lastInputMs = now; return; }  // 首次:基线
    if (s.hasPrompt) return;
    if (s.running > 0 || s.waiting > 0) return;
    if ((now - s.lastInputMs) > 30000) {
        s.sleepingSince = now;
    }
}

void personaTickEdges(BuddyState& s) {
    uint32_t now = millis();

    // running 边沿:>0 掉到 0 → CELEBRATE 2s
    if (s.prevRunning > 0 && s.running == 0) {
        s.recentlyCompletedUntil = now + 2000;
    }
    s.prevRunning = s.running;

    // hasPrompt 边沿 false → true:记 promptArrivedMs(approve 速度用) + 唤醒 sleep
    if (s.hasPrompt && !s.hadPromptLastTick) {
        s.promptArrivedMs = now;
        if (s.sleepingSince != 0) {
            uint32_t napSec = (now - s.sleepingSince) / 1000;
            statsOnNapEnd(napSec);
            statsOnWake();
            s.sleepingSince = 0;
        }
    }
    s.hadPromptLastTick = s.hasPrompt;

    // running 涨 0→>0 也唤醒 sleep(避免 sleep 时连不上一刻 claude 在跑)
    if (s.sleepingSince != 0 && (s.running > 0 || s.waiting > 0)) {
        uint32_t napSec = (now - s.sleepingSince) / 1000;
        statsOnNapEnd(napSec);
        statsOnWake();
        s.sleepingSince = 0;
    }
}
```

- [ ] **Step 3: 编译验证**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
```

Expected: 编译通过,未被引用。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/buddy/BuddyPersona.h firmware/cardclaw/src/buddy/BuddyPersona.cpp
git commit -m "feat(buddy): add BuddyPersona derive + one-shot tracking"
```

---

## Task 7: BuddyProtocol 接入 stats + 边沿 + owner 落盘

**Files:**
- Modify: `firmware/cardclaw/src/buddy/BuddyProtocol.cpp`

V1 的 BuddyProtocol::handleLine 已经把 `cmd=owner` 写到 `state->owner`(只 RAM),把 `tokens/tokens_today` 写到 state 字段。这里在心跳分支末尾追加:`statsOnBridgeTokens(tokens)` + `personaTickEdges` 触发标记(由 BuddyScene::update 真正调用,这里只确保 state 字段就绪);在 `cmd=owner` 分支追加 `ownerSet`(NVS 持久化)。

- [ ] **Step 1: 改 BuddyProtocol.cpp include**

打开 `firmware/cardclaw/src/buddy/BuddyProtocol.cpp`。顶部 include 区(`#include <ArduinoJson.h>` 那附近)**加**:

```cpp
#include "BuddyStats.h"
```

- [ ] **Step 2: 改 owner cmd 分支**

找到 `handleLine` 内的:

```cpp
        } else if (strcmp(cmd, "owner") == 0) {
            copyStr(state_->owner, sizeof(state_->owner), doc["name"] | "");
            sendAck("owner", true, nullptr);
        }
```

改为(在 `copyStr` 之后、`sendAck` 之前加 `ownerSet`):

```cpp
        } else if (strcmp(cmd, "owner") == 0) {
            copyStr(state_->owner, sizeof(state_->owner), doc["name"] | "");
            ownerSet(state_->owner);    // V2: NVS 持久化
            sendAck("owner", true, nullptr);
        }
```

- [ ] **Step 3: 改心跳快照分支**

找到 `handleLine` 内的心跳快照分支(条件 `if (doc["total"].is<int>() || ...`)。在该分支**结尾**(`state_->lastSnapshotMs = millis();` **之后**、`return;` **之前**)加一行:

```cpp
        statsOnBridgeTokens(state_->tokens);   // V2: token delta 累加 + level up 检测
```

注意 `state_->tokens` 已被本分支前面赋值过(`state_->tokens = doc["tokens"] | 0u;`)。

(`prevRunning` / `hadPromptLastTick` 等边沿在 BuddyScene::update 里通过 `personaTickEdges` 处理,BuddyProtocol 不动这些。)

- [ ] **Step 4: 编译验证**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
```

Expected: 编译通过。

- [ ] **Step 5: 提交**

```bash
git add firmware/cardclaw/src/buddy/BuddyProtocol.cpp
git commit -m "feat(BuddyProtocol): hook BuddyStats token tracking + persist owner name"
```

---

## Task 8: BuddyScene NORMAL view(pet 左 + HUD 右)

**Files:**
- Modify: `firmware/cardclaw/src/scenes/BuddyScene.h`
- Modify: `firmware/cardclaw/src/scenes/BuddyScene.cpp`

把 V1 的 CONNECTED 面板换成 V2 NORMAL 视图(pet + 右半幅 HUD)。Task 3 的 spike 调用换成正式接入。Stats/Persona 启动 + 每帧推进。

- [ ] **Step 1: 改 BuddyScene.h**

打开 `firmware/cardclaw/src/scenes/BuddyScene.h`。顶部 include 区**加**:

```cpp
#include "../buddy/BuddyPet.h"
#include "../buddy/BuddyPersona.h"
#include "../buddy/BuddyStats.h"
```

在 `private:` 区,V1 已有的成员后**加**(以拆分各 view 的绘制函数):

```cpp
    void drawNormal(M5Canvas& c);
    void drawPet(M5Canvas& c);
    void drawInfo(M5Canvas& c);
    void drawNormalHud(M5Canvas& c);     // NORMAL 视图右半幅
    void drawPromptPanel(M5Canvas& c);   // 替换 NORMAL/PET HUD 区为 prompt
    void drawHeader(M5Canvas& c);        // 顶栏(所有 view 共享)
    void drawFooter(M5Canvas& c, const char* hint);  // 底栏键位提示
```

- [ ] **Step 2: 改 BuddyScene.cpp —— onEnter 接入 stats/persona/pet**

打开 `firmware/cardclaw/src/scenes/BuddyScene.cpp`。

找 `BuddyScene::onEnter()`。当前(V1)大致是:

```cpp
void BuddyScene::onEnter() {
    protocol_.begin(&state_);
    state_.apprCount = storage_.getApprCount();
    state_.denyCount = storage_.getDenyCount();
    if (!g_bleStarted) { ... bleInit ... }
    markDirty();
}
```

在 `protocol_.begin(&state_);` **之后**、`if (!g_bleStarted)` **之前**插入:

```cpp
    statsBegin(&storage_);
    buddyPetBegin(&storage_);
    state_.level       = stats().level;
    state_.tokensTotal = stats().tokens;
    state_.lastInputMs = millis();      // 别让首次进 scene 立刻判定 30s idle
```

`storage_.getApprCount/getDenyCount` 那两行可以删(stats 已经从 NVS load 同 key)—— 但 V1 的 `state_.apprCount/denyCount` 字段还在用,删可能影响别处。**保守起见保留 V1 那两行不动**。

- [ ] **Step 3: 改 BuddyScene.cpp —— update 接入 persona**

找 `BuddyScene::update(uint32_t dt_ms)`。当前(V1)大致:

```cpp
void BuddyScene::update(uint32_t dt_ms) {
    int beforePrompt = state_.hasPrompt ? 1 : 0;
    uint32_t beforeSnap = state_.lastSnapshotMs;
    protocol_.poll();
    deriveConn();
    if (state_.lastSnapshotMs != beforeSnap) markDirty();
    if ((state_.hasPrompt ? 1 : 0) != beforePrompt) markDirty();
    if (state_.conn == BuddyState::PAIRING) markDirty();
}
```

**完整替换**为:

```cpp
void BuddyScene::update(uint32_t dt_ms) {
    (void)dt_ms;
    int beforePrompt = state_.hasPrompt ? 1 : 0;
    uint32_t beforeSnap = state_.lastSnapshotMs;

    protocol_.poll();
    deriveConn();

    // V2: 边沿处理 + idle sleep + level up
    personaTickEdges(state_);
    personaTickIdleSleep(state_);
    if (statsPollLevelUp()) {
        personaOnLevelUp(state_);
        state_.level = stats().level;
    }
    state_.tokensTotal = stats().tokens;

    PersonaState persona = personaActive(state_);

    if (state_.lastSnapshotMs != beforeSnap) markDirty();
    if ((state_.hasPrompt ? 1 : 0) != beforePrompt) markDirty();
    if (state_.conn == BuddyState::PAIRING) markDirty();
    if (buddyShouldRedraw((uint8_t)persona)) markDirty();
}
```

- [ ] **Step 4: 改 BuddyScene.cpp —— draw 顶层分发**

找 `BuddyScene::draw(M5Canvas& c)`。当前 V1 是一大段 if/else 直接画。**完整替换函数体**为:

```cpp
void BuddyScene::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    // 优先级:PASSKEY > DISCONNECTED > viewMode
    if (state_.conn == BuddyState::PAIRING) {
        // V1 PAIRING 面板(原样)
        c.setTextSize(2);
        c.setTextColor(CYAN, BLACK);
        c.setCursor(8, 6); c.print("Buddy");
        c.drawLine(0, 26, 240, 26, 0x4208);
        c.setTextSize(1);
        c.setTextColor(WHITE, BLACK);
        c.setCursor(8, 40); c.println("pairing...");
        c.setTextSize(3);
        c.setTextColor(CYAN, BLACK);
        char pk[8];
        snprintf(pk, sizeof(pk), "%06lu", (unsigned long)state_.passkey);
        c.setCursor(40, 62); c.print(pk);
        c.setTextSize(1);
        c.setTextColor(0x7BEF, BLACK);
        c.setCursor(8, 108); c.print("enter this on desktop");
        clearDirty();
        return;
    }

    if (state_.conn == BuddyState::DISCONNECTED) {
        // V1 DISCONNECTED 面板(原样)
        c.setTextSize(2);
        c.setTextColor(CYAN, BLACK);
        c.setCursor(8, 6); c.print("Buddy");
        c.drawLine(0, 26, 240, 26, 0x4208);
        c.setTextSize(1);
        c.setTextColor(WHITE, BLACK);
        c.setCursor(8, 38); c.print("advertising as");
        c.setTextColor(CYAN, BLACK);
        c.setCursor(8, 52); c.print(state_.deviceName);
        c.setTextColor(0x7BEF, BLACK);
        c.setCursor(8, 78); c.println("open Claude Desktop:");
        c.setCursor(8, 90); c.println("Developer > Hardware Buddy");
        c.setCursor(8, 112); c.print("Esc to leave");
        clearDirty();
        return;
    }

    // CONNECTED — viewMode 分发
    switch (state_.viewMode) {
        case BuddyState::V_NORMAL: drawNormal(c); break;
        case BuddyState::V_PET:    drawPet(c);    break;
        case BuddyState::V_INFO:   drawInfo(c);   break;
    }
    clearDirty();
}
```

- [ ] **Step 5: 加 drawHeader / drawFooter / drawNormal / drawNormalHud / drawPromptPanel**

在 `BuddyScene.cpp` **末尾**追加:

```cpp

// ---- V2 视图绘制 ----

static const uint16_t COL_DIM   = 0x7BEF;
static const uint16_t COL_BODY  = 0xBDF7;
static const uint16_t HOT       = 0xFA20;

void BuddyScene::drawHeader(M5Canvas& c) {
    c.setTextSize(1);
    c.setTextColor(WHITE, BLACK);
    c.setCursor(4, 4); c.print("Buddy");
    if (ownerName()[0]) {
        c.setTextColor(COL_DIM, BLACK);
        c.setCursor(60, 4); c.print(ownerName());
    }
    c.setTextColor(GREEN, BLACK);
    c.setCursor(160, 4); c.print("* conn");
    if (state_.secure) {
        c.setTextColor(COL_DIM, BLACK);
        c.setCursor(200, 4); c.print("[sec]");
    }
    c.drawLine(0, 14, 240, 14, 0x2945);
}

void BuddyScene::drawFooter(M5Canvas& c, const char* hint) {
    c.drawLine(0, 124, 240, 124, 0x2945);
    c.setTextSize(1);
    c.setTextColor(COL_DIM, BLACK);
    c.setCursor(4, 127);
    c.print(hint);
}

void BuddyScene::drawPromptPanel(M5Canvas& c) {
    int x0 = 140;
    c.setTextSize(1);
    c.setTextColor(HOT, BLACK);
    c.setCursor(x0, 20); c.print("! PERMISSION");
    c.setTextColor(WHITE, BLACK);
    c.setCursor(x0, 36); c.print("tool:");
    c.setCursor(x0, 48); c.print(state_.promptTool);
    c.setTextColor(COL_BODY, BLACK);
    char hint[20];
    strncpy(hint, state_.promptHint, sizeof(hint) - 1);
    hint[sizeof(hint) - 1] = 0;
    c.setCursor(x0, 64); c.print(hint);
    c.setTextColor(GREEN, BLACK);
    c.setCursor(x0, 96); c.print("[y] approve");
    c.setTextColor(HOT, BLACK);
    c.setCursor(x0, 108); c.print("[n] deny");
}

void BuddyScene::drawNormalHud(M5Canvas& c) {
    int x0 = 140;
    c.setTextSize(1);
    c.setTextColor(WHITE, BLACK);
    c.setCursor(x0, 20); c.printf("sessions %d", state_.total);
    c.setCursor(x0, 32); c.printf("run %d", state_.running);
    c.setCursor(x0, 44); c.printf("wait %d", state_.waiting);
    c.drawLine(x0 - 4, 56, 236, 56, 0x2945);
    c.setTextColor(COL_DIM, BLACK);
    c.setCursor(x0, 60); c.printf("tokens %lu", (unsigned long)state_.tokens);
    c.setCursor(x0, 72); c.printf("today %lu",  (unsigned long)state_.tokensToday);
    c.drawLine(x0 - 4, 84, 236, 84, 0x2945);
    c.setTextColor(COL_BODY, BLACK);
    int nLines = state_.entryCount > 3 ? 3 : state_.entryCount;
    for (int i = 0; i < nLines; i++) {
        c.setCursor(x0, 88 + i * 12);
        char line[18];
        strncpy(line, state_.entries[i], sizeof(line) - 1);
        line[sizeof(line) - 1] = 0;
        c.print(line);
    }
}

void BuddyScene::drawNormal(M5Canvas& c) {
    drawHeader(c);
    // 左半幅:pet,canvas 坐标系 (0..135, 16..125) 区间。
    // BuddyPet 内部坐标基于 BUDDY_Y_BASE=30,正好落在头/脚之间。
    PersonaState persona = personaActive(state_);
    buddyRender(&c, (uint8_t)persona);
    // 右半幅:HUD or prompt
    if (state_.hasPrompt) drawPromptPanel(c);
    else                  drawNormalHud(c);
    drawFooter(c, "Tab view  p pet  Esc exit");
}

// 占位(Task 9/10 真填)
void BuddyScene::drawPet(M5Canvas& c)  { drawNormal(c); }
void BuddyScene::drawInfo(M5Canvas& c) { drawNormal(c); }
```

(占位让 drawPet/drawInfo 暂时也走 NORMAL,Task 9/10 实现真正内容。)

- [ ] **Step 6: 删 Task 3 的 spike 调用**

找 BuddyScene::draw 里 Task 3 加的 `buddyRender(&c, 1);` 那行(也可能在 V1 的 CONNECTED 空闲分支)—— Step 4 完整替换了 draw 函数体,这一行应该已经没了。Sanity check:

```bash
grep -n "V2 spike" firmware/cardclaw/src/scenes/BuddyScene.cpp || echo "spike code removed"
```

Expected: `spike code removed`(或无输出)。

- [ ] **Step 7: 编译 + 烧录 + 验收**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -5
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
./.venv/bin/python tools/serial_capture.py --reset --seconds 6
```

Expected: 启动无 panic。

**目视验收**:进 BuddyScene →
- 未连接时仍是 V1 DISCONNECTED 面板(不变)
- 配对时仍是 V1 PAIRING 面板(不变)
- **连上 Claude Desktop 后**:屏幕左半幅 pet 在动,右半幅显示 `sessions/run/wait/tokens/today/entries`(替代 V1 的纯文本)。
- 来 prompt 时右半幅切到 `! PERMISSION + tool + hint + y/n`,pet 切到 ATTENTION(头/眼睛动作变化)。

(viewMode 切换还没接键 —— Task 11 才接 Tab。这里 viewMode 默认 NORMAL 看不到 PET/INFO 也正常。)

- [ ] **Step 8: 提交**

```bash
git add firmware/cardclaw/src/scenes/BuddyScene.h firmware/cardclaw/src/scenes/BuddyScene.cpp
git commit -m "feat(BuddyScene): wire V2 NORMAL view (pet left + HUD right)

Stats + persona + pet rendering all hooked. PET/INFO views stub to NORMAL
until Task 9/10 fill them in. Key bindings (Tab/Space/p/...) come in Task 11."
```

---

## Task 9: BuddyScene PET view(2 页 stats + howto)

**Files:**
- Modify: `firmware/cardclaw/src/scenes/BuddyScene.cpp`

实现 drawPet:左半幅 pet 继续动,右半幅按 petPage 显示 stats(0) 或 howto(1)。

- [ ] **Step 1: 替换 drawPet 占位实现**

找到 Task 8 加的:

```cpp
void BuddyScene::drawPet(M5Canvas& c)  { drawNormal(c); }
```

**完整替换**为:

```cpp
static void tinyHeart(M5Canvas& c, int x, int y, bool filled, uint16_t col) {
    if (filled) {
        c.fillRect(x, y, 2, 2, col);
        c.fillRect(x + 3, y, 2, 2, col);
        c.fillRect(x, y + 2, 5, 2, col);
        c.fillRect(x + 1, y + 4, 3, 1, col);
        c.fillRect(x + 2, y + 5, 1, 1, col);
    } else {
        c.drawRect(x, y, 5, 5, col);
    }
}

static void drawPetStatsPage(M5Canvas& c, const BuddyState& s) {
    int x0 = 140;
    c.setTextSize(1);

    // mood
    c.setTextColor(COL_DIM, BLACK);
    c.setCursor(x0, 20); c.print("mood");
    uint8_t mood = statsMoodTier();
    uint16_t moodCol = (mood >= 3) ? RED : (mood >= 2) ? HOT : COL_DIM;
    for (int i = 0; i < 4; i++) tinyHeart(c, x0 + 30 + i * 14, 22, i < mood, moodCol);

    // fed
    c.setCursor(x0, 36); c.print("fed");
    uint8_t fed = statsFedProgress();
    for (int i = 0; i < 10; i++) {
        int px = x0 + 30 + i * 7;
        if (i < fed) c.fillCircle(px, 39, 2, COL_BODY);
        else         c.drawCircle(px, 39, 2, COL_DIM);
    }

    // energy
    c.setCursor(x0, 52); c.print("energy");
    uint8_t en = statsEnergyTier();
    uint16_t enCol = (en >= 4) ? CYAN : (en >= 2) ? YELLOW : HOT;
    for (int i = 0; i < 5; i++) {
        int px = x0 + 44 + i * 11;
        if (i < en) c.fillRect(px, 52, 8, 6, enCol);
        else        c.drawRect(px, 52, 8, 6, COL_DIM);
    }

    // Lv badge
    c.fillRoundRect(x0, 66, 36, 12, 3, COL_BODY);
    c.setTextColor(BLACK, COL_BODY);
    c.setCursor(x0 + 4, 68); c.printf("Lv %u", stats().level);

    // counters
    c.setTextColor(COL_DIM, BLACK);
    c.setCursor(x0, 84);  c.printf("appr %lu", (unsigned long)stats().approvals);
    c.setCursor(x0, 96);  c.printf("deny %lu", (unsigned long)stats().denials);
    uint32_t nap = stats().napSeconds;
    c.setCursor(x0, 108); c.printf("nap %luh%02lum", (unsigned long)(nap/3600), (unsigned long)((nap/60)%60));
}

static void drawPetHowtoPage(M5Canvas& c) {
    int x0 = 140;
    c.setTextSize(1);
    auto line = [&](int y, uint16_t col, const char* s) {
        c.setTextColor(col, BLACK);
        c.setCursor(x0, y);
        c.print(s);
    };
    line(20, COL_BODY, "MOOD");
    line(30, COL_DIM,  " approve fast=up");
    line(40, COL_DIM,  " deny lots=down");

    line(54, COL_BODY, "FED");
    line(64, COL_DIM,  " 50K tok = level");

    line(78, COL_BODY, "ENERGY");
    line(88, COL_DIM,  " idle 30s = nap");
    line(98, COL_DIM,  " refill on wake");

    line(112, COL_DIM, "Tab/Space/p/Esc");
}

void BuddyScene::drawPet(M5Canvas& c) {
    // 顶栏:owner's petName + page counter
    c.setTextSize(1);
    c.setTextColor(WHITE, BLACK);
    c.setCursor(4, 4);
    if (ownerName()[0]) c.printf("%s's %s", ownerName(), petName());
    else                c.print(petName());
    c.setTextColor(COL_DIM, BLACK);
    c.setCursor(196, 4); c.printf("PET %u/2", state_.petPage + 1);
    c.drawLine(0, 14, 240, 14, 0x2945);

    // 左半幅:pet 仍动
    PersonaState persona = personaActive(state_);
    buddyRender(&c, (uint8_t)persona);

    // 右半幅:按 petPage 内容(prompt 时仍优先 prompt 面板)
    if (state_.hasPrompt) drawPromptPanel(c);
    else if (state_.petPage == 0) drawPetStatsPage(c, state_);
    else                          drawPetHowtoPage(c);

    drawFooter(c, "Tab view  Space page  p pet");
}
```

注意:`COL_DIM/COL_BODY/HOT` 是 Task 8 加的文件级 static 常量,这里复用。如果 sub-function `drawPetStatsPage`/`drawPetHowtoPage` 是 file-static 的 free function,看不到 class private 成员或 static const 但能看到文件级 static —— 没问题。

- [ ] **Step 2: 编译 + 烧录**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```

Expected: 编译通过。

- [ ] **Step 3: 临时验证(viewMode=PET)**

Task 11 才接 Tab 键。临时改 `BuddyScene::onEnter` 末尾加 `state_.viewMode = BuddyState::V_PET;`,编译烧录看 PET 页。验证完恢复(删那行 或 设回 V_NORMAL)。

Expected 目视:屏幕左半幅 pet 在动,右半幅 stats 0/2 显示 mood(心形)+ fed(10 圆点)+ energy(5 方块)+ Lv 0 badge + appr/deny/nap 三行。

- [ ] **Step 4: 还原 viewMode 默认值**

确认 `BuddyScene::onEnter` 没有 `state_.viewMode = V_PET;` 临时行。`state_.viewMode` 默认值在 BuddyState struct 里就是 V_NORMAL,不用显式设。

- [ ] **Step 5: 提交**

```bash
git add firmware/cardclaw/src/scenes/BuddyScene.cpp
git commit -m "feat(BuddyScene): implement PET view (stats + howto pages)"
```

---

## Task 10: BuddyScene INFO view(6 页)

**Files:**
- Modify: `firmware/cardclaw/src/scenes/BuddyScene.cpp`

实现 drawInfo:满屏文字,按 infoPage 切 6 个内容页。

- [ ] **Step 1: 替换 drawInfo 占位实现**

找到 Task 8 加的 `void BuddyScene::drawInfo(M5Canvas& c) { drawNormal(c); }`,**完整替换**为下面这一段。中间用 6 个 file-static 函数。

```cpp
static void infoHeader(M5Canvas& c, const char* section, uint8_t page) {
    c.setTextSize(1);
    c.setTextColor(WHITE, BLACK);
    c.setCursor(4, 4);  c.print("Info");
    c.setTextColor(COL_DIM, BLACK);
    c.setCursor(196, 4); c.printf("%u/6", page + 1);
    c.setTextColor(COL_BODY, BLACK);
    c.setCursor(4, 16); c.print(section);
    c.drawLine(0, 26, 240, 26, 0x2945);
}

static void drawInfoAbout(M5Canvas& c) {
    infoHeader(c, "ABOUT", 0);
    c.setTextSize(1);
    c.setTextColor(COL_DIM, BLACK);
    int y = 32;
    auto ln = [&](const char* s) { c.setCursor(4, y); c.print(s); y += 10; };
    ln("I watch your Claude");
    ln("desktop sessions.");
    y += 4;
    ln("Sleep when idle,");
    ln("wake on activity,");
    ln("attention on prompts.");
    y += 4;
    c.setTextColor(WHITE, BLACK);
    ln("Press y on a prompt");
    ln("to approve from here.");
}

static void drawInfoKeys(M5Canvas& c) {
    infoHeader(c, "KEYS", 1);
    c.setTextSize(1);
    int y = 32;
    auto row = [&](const char* k, const char* v) {
        c.setTextColor(WHITE, BLACK); c.setCursor(4, y);  c.print(k);
        c.setTextColor(COL_DIM, BLACK); c.setCursor(80, y); c.print(v);
        y += 10;
    };
    row("Tab",   "cycle view");
    row("Space", "next page");
    row("p",     "next species");
    row("[ ]",   "brightness");
    row("m",     "mute toggle");
    row("y/Ent", "approve");
    row("n",     "deny");
    row("Esc",   "exit");
    y += 2;
    c.setTextColor(COL_BODY, BLACK);
    c.setCursor(4, y); c.printf("species: %s", buddySpeciesName());
}

static void drawInfoClaude(M5Canvas& c, const BuddyState& s) {
    infoHeader(c, "CLAUDE", 2);
    c.setTextSize(1);
    c.setTextColor(COL_DIM, BLACK);
    int y = 32;
    auto ln = [&](const char* fmt, auto... args) {
        char b[32]; snprintf(b, sizeof(b), fmt, args...);
        c.setCursor(4, y); c.print(b); y += 10;
    };
    ln("sessions %u", s.total);
    ln("running  %u", s.running);
    ln("waiting  %u", s.waiting);
    y += 4;
    ln("tokens   %lu", (unsigned long)s.tokens);
    ln("today    %lu", (unsigned long)s.tokensToday);
    y += 4;
    uint32_t age = (millis() - s.lastSnapshotMs) / 1000;
    ln("last     %lus", (unsigned long)age);
}

static void drawInfoDevice(M5Canvas& c) {
    infoHeader(c, "DEVICE", 3);
    c.setTextSize(1);
    c.setTextColor(WHITE, BLACK);
    int y = 32;
    auto ln = [&](const char* fmt, auto... args) {
        char b[32]; snprintf(b, sizeof(b), fmt, args...);
        c.setCursor(4, y); c.print(b); y += 10;
    };
    c.setTextColor(COL_DIM, BLACK);
    ln("bat   %d%%", M5.Power.getBatteryLevel());
    ln("mV    %d",   M5.Power.getBatteryVoltage());
    uint32_t up = millis() / 1000;
    ln("up    %luh%02lum", (unsigned long)(up/3600), (unsigned long)((up/60)%60));
    ln("heap  %luKB", (unsigned long)(ESP.getFreeHeap() / 1024));
    ln("bri   %u/4",  buddyBrightness());
    ln("snd   %s",    buddySoundOn() ? "on" : "off");
    if (ownerName()[0]) ln("owner %s", ownerName());
}

static void drawInfoBluetooth(M5Canvas& c, const BuddyState& s) {
    infoHeader(c, "BLUETOOTH", 4);
    c.setTextSize(1);
    c.setTextColor(COL_DIM, BLACK);
    int y = 32;
    auto ln = [&](const char* fmt, auto... args) {
        char b[64]; snprintf(b, sizeof(b), fmt, args...);
        c.setCursor(4, y); c.print(b); y += 10;
    };
    ln("name   %s", s.deviceName);
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_BT);
    char macbuf[20];
    snprintf(macbuf, sizeof(macbuf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    ln("mac    %s", macbuf);
    y += 4;
    if (s.conn == BuddyState::CONNECTED) {
        c.setTextColor(GREEN, BLACK);
        ln("link   %s", s.secure ? "secure" : "open");
    } else {
        c.setTextColor(HOT, BLACK);
        ln("link   off");
        c.setTextColor(COL_DIM, BLACK);
        y += 4;
        ln(" Claude Desktop:");
        ln(" Dev > Hardware");
        ln(" Buddy > Connect");
    }
}

static void drawInfoCredits(M5Canvas& c) {
    infoHeader(c, "CREDITS", 5);
    c.setTextSize(1);
    c.setTextColor(COL_DIM, BLACK);
    int y = 32;
    auto ln = [&](uint16_t col, const char* s) {
        c.setTextColor(col, BLACK);
        c.setCursor(4, y); c.print(s); y += 10;
    };
    ln(COL_DIM,  "pet renderer");
    ln(WHITE,    "anthropics/");
    ln(WHITE,    "claude-desktop-buddy");
    y += 4;
    ln(COL_DIM,  "hardware");
    ln(WHITE,    "M5Cardputer");
    y += 4;
    ln(COL_DIM,  "port");
    ln(WHITE,    "cardclaw");
}

void BuddyScene::drawInfo(M5Canvas& c) {
    switch (state_.infoPage) {
        case 0: drawInfoAbout(c); break;
        case 1: drawInfoKeys(c); break;
        case 2: drawInfoClaude(c, state_); break;
        case 3: drawInfoDevice(c); break;
        case 4: drawInfoBluetooth(c, state_); break;
        case 5: drawInfoCredits(c); break;
        default: drawInfoAbout(c); break;
    }
    drawFooter(c, "Tab view  Space page  Esc");
}
```

注意 `drawInfoClaude/Device/Bluetooth` 用了 C++17 fold expression(`auto... args`)— arduino-cli 默认 C++17,如果编译报错则展开为多个具名 `ln(uint32_t v)`/`ln(int v)` 重载,或直接用 `snprintf` 内联。

也加了 `#include <esp_mac.h>` 风险:`esp_read_mac` 已被 V1 的 BuddyScene 用过,这里不用再 include。

- [ ] **Step 2: 编译 + 烧录 + 临时验证**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
```

若 fold expression 报错,把 `drawInfoClaude/Device/Bluetooth` 内的 lambda `ln(fmt, args...)` 改成直接展开,例如:

```cpp
    c.setCursor(4, y); c.printf("bat   %d%%", M5.Power.getBatteryLevel()); y += 10;
```

(去掉 lambda,直接 printf 到 canvas。)

烧录后临时改 `BuddyScene::onEnter` 加 `state_.viewMode = BuddyState::V_INFO; state_.infoPage = 0;`,目视 6 页内容(按某方法切 infoPage:临时改成 `state_.infoPage = (millis() / 3000) % 6;` 在 update 头部一次性循环看一遍)。验证后还原。

- [ ] **Step 3: 还原**

确保 onEnter 无 V_INFO 设置,update 无 infoPage 循环临时代码。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/scenes/BuddyScene.cpp
git commit -m "feat(BuddyScene): implement INFO view (6 pages: about/keys/claude/device/bt/credits)"
```

---

## Task 11: 键位 + idle nap 计时(完整接入)

**Files:**
- Modify: `firmware/cardclaw/src/scenes/BuddyScene.cpp`
- Modify: `firmware/cardclaw/src/scenes/BuddyScene.h`(若需要)

接入 Tab/Space/p/[/]/m,personaOnInput 在所有键按下时刷,亮度通过 `M5.Display.setBrightness` 应用。

- [ ] **Step 1: 改 BuddyScene::onInput**

找到 V1 的 `BuddyScene::onInput`。当前大致:

```cpp
void BuddyScene::onInput(const InputEvent& e) {
    if (!state_.hasPrompt) return;
    bool approve;
    if (e.key == Key::CHAR && e.ch == 'y') approve = true;
    else if (e.key == Key::ENTER)          approve = true;
    else if (e.key == Key::CHAR && e.ch == 'n') approve = false;
    else return;
    protocol_.sendPermission(approve);
    if (approve) { storage_.incApprCount(); state_.apprCount++; }
    else         { storage_.incDenyCount(); state_.denyCount++; }
    markDirty();
}
```

**完整替换**为:

```cpp
void BuddyScene::onInput(const InputEvent& e) {
    personaOnInput(state_);   // 任何键都唤醒/刷 lastInputMs

    // 1) 有 prompt:y/Enter approve, n deny;其它键不处理(防误触)
    if (state_.hasPrompt) {
        bool approve;
        if (e.key == Key::CHAR && e.ch == 'y') approve = true;
        else if (e.key == Key::ENTER)          approve = true;
        else if (e.key == Key::CHAR && e.ch == 'n') approve = false;
        else { markDirty(); return; }

        protocol_.sendPermission(approve);
        if (approve) {
            uint32_t respSec = (millis() - state_.promptArrivedMs) / 1000;
            statsOnApproval(respSec);
            personaOnApprove(state_, respSec);
        } else {
            statsOnDenial();
            personaOnDeny(state_);
        }
        // V1 字段同步(其它地方还在引用)
        state_.apprCount = stats().approvals;
        state_.denyCount = stats().denials;
        markDirty();
        return;
    }

    // 2) 无 prompt:导航 + 设置键
    if (e.key == Key::CHAR) {
        switch (e.ch) {
            case 'p':
                buddyNextSpecies();
                markDirty();
                break;
            case '[': {
                uint8_t b = buddyBrightness();
                if (b > 0) { buddySetBrightness(b - 1); M5.Display.setBrightness(20 + (b - 1) * 20); }
                markDirty();
                break;
            }
            case ']': {
                uint8_t b = buddyBrightness();
                if (b < 4) { buddySetBrightness(b + 1); M5.Display.setBrightness(20 + (b + 1) * 20); }
                markDirty();
                break;
            }
            case 'm':
                buddySetSound(!buddySoundOn());
                markDirty();
                break;
            case ' ':   // Space:翻页
                if (state_.viewMode == BuddyState::V_PET)  state_.petPage = (state_.petPage + 1) % 2;
                else if (state_.viewMode == BuddyState::V_INFO) state_.infoPage = (state_.infoPage + 1) % 6;
                markDirty();
                break;
        }
        return;
    }
    if (e.key == Key::TAB) {
        state_.viewMode = (BuddyState::ViewMode)((state_.viewMode + 1) % 3);
        markDirty();
        return;
    }
}
```

注意:Cardputer 的 Tab 键在 V1 Input 里映射为 `Key::TAB`(看 `firmware/cardclaw/src/core/Input.h` 确认 enum 是否含 `TAB`)。若没有,**先 grep 看**:

```bash
grep -E "TAB|tab" firmware/cardclaw/src/core/Input.h
```

若不含 `TAB`,在 `Key` enum 加 `TAB,` 一项,在 `Input.cpp` 的 keystate poll 里增加 `if (state.tab) { ... emit Key::TAB }`(参考已有的 ENTER 处理)。这是 V1 输入层的小补丁。

- [ ] **Step 2: onEnter 应用 NVS 亮度**

在 `BuddyScene::onEnter` 末尾(`markDirty();` 之前)加:

```cpp
    M5.Display.setBrightness(20 + buddyBrightness() * 20);
```

(NVS 默认 2 → 60/100 中等亮度)

- [ ] **Step 3: 编译 + 烧录**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```

- [ ] **Step 4: 设备验收(键位 + idle nap)**

进 BuddyScene 验证:

- [按 `Tab`] 循环 NORMAL → PET → INFO → NORMAL,footer 状态条对应变化
- [PET 视图按 `Space`] 在 stats(1/2)和 howto(2/2)切换
- [INFO 视图按 `Space`] 6 页循环,每页内容不同
- [按 `p`] pet 立即换物种;再按多次循环 18 个;reboot 后保留(关电源拔插再插)
- [按 `[` `]`] 屏幕亮度可见变化;reboot 后保留
- [按 `m`] 串口可能没明显输出(无 beep),但下次按 INFO DEVICE 页看 `snd off/on` 切换
- [无操作 30s+] pet 切到 SLEEP 状态(z 粒子飘);按任意键唤醒,PET 页 nap 字段秒数增长(若秒数足够则分钟显示变化)

- [ ] **Step 5: 提交**

```bash
git add firmware/cardclaw/src/scenes/BuddyScene.cpp firmware/cardclaw/src/scenes/BuddyScene.h \
        firmware/cardclaw/src/core/Input.h firmware/cardclaw/src/core/Input.cpp
git commit -m "feat(BuddyScene): wire all V2 key bindings + idle nap + brightness/sound persistence"
```

(后两个 Input 文件若没改可省略 add。)

---

## Task 12: 全链路设备验收 + README 更新

**Files:** README.md;无代码改动。

按 spec §9 的 12 + 12 = 23 条验收点全跑一遍。

- [ ] **Step 1: 编译 + 烧录最终镜像**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -5
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
./.venv/bin/python tools/serial_capture.py --reset --seconds 6
```

Expected: 编译通过,记录最终体积百分比。无 panic / `[E]` / backtrace。

- [ ] **Step 2: V1 11 条回归(spec §9 1-11)**

逐项过 V1 验收(BLE 广播/配对/会话状态/权限批准/status/断连恢复/串口洁净/不影响骨架),确认 V2 未破坏 V1。重点关注:

- AISelectPage 仍能 Buddy/Chat 选择
- 进 BuddyScene 仍能配对(passkey 流程)
- 权限 prompt 仍能 y/n 决定
- BLE 后台连接(Esc 出后再进)

- [ ] **Step 3: V2 验收(spec §9 12-23,12 条)**

按 spec §9 的 12-23 项目视验证:

12. 桌宠默认 NORMAL 视图渲染
13. Persona 切换(IDLE/BUSY/ATTENTION 由会话驱动)
14. HEART(5s 内 approve)
15. DIZZY(30s 内 3 deny)
16. CELEBRATE(50K token 跨级 — 可能需要几小时 token 累计,可临时 mock 验证:在 BuddyProtocol 心跳 token 强加 60000 让一次到位,验证后还原)
17. SLEEP(30s idle,目视 z 粒子;按键唤醒)
18. Tab 循环视图
19. Space 翻页
20. p 切物种 + reboot 保留
21. [/] 亮度 + reboot 保留
22. owner 持久化(Claude Desktop 设 owner 后 reboot 仍显示)
23. m 静音切换 NVS

任何未通过项:记录现象 → 排查 → 修 → 重测。修复 commit 信息形如 `fix(BuddyXxx): <issue> in Task 12 verify`。

- [ ] **Step 4: 更新 README**

打开 `README.md`。在 V1 加的 "Buddy 模式" 一节**末尾**追加(或改写整节)V2 行为:

```markdown
### Buddy 桌宠视图

进 Buddy 后 Cardputer 显示 3 个视图,Tab 循环:

- **NORMAL**:左半幅 ASCII 桌宠跟会话状态动(idle/busy/attention/...),右半幅 sessions/tokens/最近 transcript
- **PET**:左 pet + 右 stats(mood/fed/energy/Lv)+ how-to,Space 翻 2 页
- **INFO**:6 页(about/keys/claude/device/bluetooth/credits),Space 翻

| 键 | 行为 |
|---|---|
| Tab | 切视图 |
| Space | 翻页 / 滚 entries |
| p | 下一个桌宠物种(18 个) |
| [ ] | 屏幕亮度 -/+ |
| m | 静音切换 |
| y / Enter | 权限 prompt 批准 |
| n | 权限 prompt 拒绝 |
| Esc | 退出 |

无输入 30s + 无 claude 活动 → 桌宠进入睡眠;任何键唤醒。
```

- [ ] **Step 5: 提交**

```bash
git add README.md
git commit -m "docs: document Buddy V2 pet/views/keys in README"
```

- [ ] **Step 6: 最终确认**

```bash
git log --oneline | head -20
```

Expected: 看到 Task 1-12 大约 14 个 commit(Task 4 有 3 个,余下各 1 个,Task 12 README 1 个)。

---

## Self-Review

### Spec coverage(spec 各节 → task 映射)

| Spec 章节 | 由哪个 Task 实现 |
|---|---|
| §3.1 26 新文件 | Task 3(4 个 + 1 species)+ Task 4(17 species)+ Task 5(2 BuddyStats)+ Task 6(2 BuddyPersona) |
| §3.1 6 改文件 | Task 1(Storage × 2)+ Task 2(BuddyState.h)+ Task 7(BuddyProtocol.cpp)+ Task 8-11(BuddyScene × 2) |
| §3.2 API 翻译 | Task 3 Step 5 的 species patch 模板;Task 4 批量 sed |
| §3.3 API 表 | Task 3(BuddyPet.h, BuddyPetCommon.h);Task 5(BuddyStats.h);Task 6(BuddyPersona.h) |
| §3.4 BuddyState 追加 | Task 2 |
| §3.5 Storage 扩展 | Task 1 |
| §4 4 视图布局 | Task 8(NORMAL)+ Task 9(PET)+ Task 10(INFO);DISCONNECTED/PAIRING 保留(Task 8 draw 顶层分发) |
| §5 键位表 | Task 11 |
| §6 Persona one-shot | Task 6(实现)+ Task 8(update 接入)+ Task 11(input 接入) |
| §7 数据流 | 跨 Task 6/7/8 |
| §8 错误处理 | 各 Task 内分散处理(safeCopy/canvas null guard/storage null guard/clamp) |
| §9 验收 23 条 | Task 12 |
| §10 风险 | Flash 体积:Task 3 Step 7 + Task 12 Step 1 监控;API 翻译:Task 3 Step 5 模板 + Task 4 sed;tick 速率:Task 6 buddyShouldRedraw + Task 8 update 调用 |

### Placeholder scan

- 无 `TBD/TODO/...`
- Task 3 Step 7 "记下体积百分比" + Task 12 Step 1 同上 —— 实际验证步骤,非 placeholder
- Task 4A Step 4 "目视 6 个新物种 OK" —— 提供了具体的临时验证手段(随机 idx + 重启串口打印)
- Task 11 Step 1 提到 "若没有 TAB enum 则补一个" —— 是真实的 V1 输入层检查 + 已知怎么补的步骤,非 placeholder
- Task 10 Step 1 fold expression "若编译报错则展开" —— 给了明确的回退做法
- Task 12 Step 3 第 16 项 "可能需要几小时 token 累计,可临时 mock" —— 给了临时验证手段

### Type consistency

- `Storage::getBuddyXxx/setBuddyXxx` 11 套 + `getBuddyPetName/Owner` (4 个 char* 版):Task 1 定义,Task 5 BuddyStats 使用,Task 11 brightness/sound 使用,签名一致。
- `BuddyState::ViewMode { V_NORMAL, V_PET, V_INFO }` + 字段 viewMode/petPage/infoPage/...:Task 2 定义,Task 6 personaTickEdges 读 prevRunning/hadPromptLastTick,Task 8 draw 读 viewMode,Task 11 onInput 写 viewMode/petPage/infoPage,一致。
- `PersonaState` enum:Task 6 定义,Task 8 update/draw、Task 11 onInput(间接)使用,一致。
- `buddyPetBegin/buddyShouldRedraw/buddyRender/buddyInvalidate/buddyNextSpecies/buddySpeciesIdx/buddySpeciesCount/buddySpeciesName`:Task 3 定义,Task 8/9/10/11 使用,一致。
- `statsBegin/stats/statsOnApproval/statsOnDenial/statsOnNapEnd/statsOnBridgeTokens/statsPollLevelUp/statsOnWake/statsMedianVelocity/statsMoodTier/statsFedProgress/statsEnergyTier`:Task 5 定义,Task 6 PersonaOnInput 用 statsOnNapEnd/Wake,Task 7 用 statsOnBridgeTokens,Task 8 用 stats()/statsPollLevelUp,Task 9 用 statsMoodTier/Fed/Energy,Task 11 用 statsOnApproval/Denial,签名一致。
- `petName/petNameSet/ownerName/ownerSet/buddySoundOn/buddySetSound/buddyBrightness/buddySetBrightness`:Task 5 定义,Task 7 ownerSet 调用,Task 8 drawHeader 用 ownerName,Task 9 drawPet 用 ownerName/petName,Task 10 drawInfoDevice 用 buddyBrightness/SoundOn,Task 11 onInput 用 buddySetSound/SetBrightness,一致。
- `personaDerive/personaActive/personaOnInput/personaOnApprove/personaOnDeny/personaOnLevelUp/personaTickIdleSleep/personaTickEdges`:Task 6 定义,Task 8 update 调 personaActive/personaTickEdges/personaTickIdleSleep/personaOnLevelUp,Task 11 onInput 调 personaOnInput/personaOnApprove/personaOnDeny,签名一致。
- `Species` 结构 + `StateFn`:Task 3 定义,Task 3 Step 5 + Task 4 的 species 文件使用,一致。
- `BUDDY_X_CENTER/CANVAS_W/Y_BASE/Y_OVERLAY/CHAR_W/CHAR_H` 常量:Task 3 BuddyPetCommon 定义,species 文件原样引用(从官方 buddy_common.h 一致),一致。
- `BUDDY_BG/HEART/DIM/YEL/WHITE/CYAN/GREEN/PURPLE/RED/BLUE`:Task 3 定义,species 引用,一致。

无类型/签名不一致。
