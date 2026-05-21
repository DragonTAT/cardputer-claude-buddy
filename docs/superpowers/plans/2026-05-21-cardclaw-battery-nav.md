# Cardclaw 电量图标 + 免-Fn 方向键 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 屏幕右上角常驻一个电量图标(所有页面可见);非文本输入场景下方向键免 Fn,`; . , /` 单按即上下左右。

**Architecture:** 新增自包含 `BatteryWidget` 组件,主循环在每个 scene 画完后把图标叠到 canvas 最上层 —— 不动任何 scene 的 `draw()`。方向键模式靠 `Scene::wantsTextInput()` 标记 + `Input::bareArrows_` 开关,主循环每帧按栈顶 scene 自动切换。

**Tech Stack:** arduino-cli 1.4.1 + `m5stack:esp32` core 3.3.7 + M5Cardputer 1.1.1(M5Unified/M5GFX)。

**Spec:** [docs/superpowers/specs/2026-05-21-cardclaw-battery-nav-design.md](../specs/2026-05-21-cardclaw-battery-nav-design.md)

**前置条件**(已就绪):
- cardclaw 骨架 + Buddy 集成已 ship,git head `2709790`。
- Cardputer 接在 `/dev/cu.usbmodem1101`(端口可能变,执行前用 `ls /dev/cu.usbmodem*` 确认)。
- 分区方案:默认(Buddy 集成时已验证默认分区够用,compile/upload 命令不带 `PartitionScheme`)。
- 编译:`arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
- 烧录:`arduino-cli upload -p /dev/cu.usbmodem1101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
- 串口:`./.venv/bin/python tools/serial_capture.py --reset --seconds N`
- 工作目录(cwd)始终是 repo root `/Users/chen/Desktop/claude/cardclaw`。

**测试说明:** ESP32 不做单元测试。每个 task 的验证 = `compile`(+ Task 2/3 加 `upload` + `serial_capture` + 设备观察)。Task 2、3 需要 controller 跟用户交互(看屏幕、插拔 USB、按键)。`arduino-cli` 会编译 `firmware/cardclaw/src/` 下所有 `.cpp`,所以新文件即使还没人 `#include` 也会被编译检查。

---

## File Structure

**新增 2 文件:**

```
firmware/cardclaw/src/core/
├── BatteryWidget.h      电量图标组件接口
└── BatteryWidget.cpp    节流读 M5.Power + 右上角绘制
```

**改动 8 文件:**

| 文件 | 改动 | Task |
|---|---|---|
| `cardclaw.ino` | include + 全局 `battery` 实例 + `loop()` 绘制段全局叠加 | 2 |
| `cardclaw.ino` | `loop()` 加 `input.setBareArrows(...)` | 3 |
| `src/core/Scene.h` | 加虚函数 `wantsTextInput()` | 3 |
| `src/core/Input.h` | 加 `bareArrows_` 成员 + `setBareArrows()` | 3 |
| `src/core/Input.cpp` | 方向键判断 `if (fn)` → `if (fn || bareArrows_)` + 头注释 | 3 |
| `src/core/SceneManager.h` | 加 `topWantsTextInput()` 声明 | 3 |
| `src/core/SceneManager.cpp` | 实现 `topWantsTextInput()` | 3 |
| `src/scenes/AIChatScene.h` | override `wantsTextInput()` → `true` | 3 |
| `README.md` | 更新「操作约定」表(Fn → 免 Fn)+ 电量图标说明 | 3 |

**命名约定**(全 plan 一致):

| 概念 | 名称 |
|---|---|
| 组件类 | `class BatteryWidget`,方法 `poll()` / `draw(M5Canvas&)` |
| 全局实例 | `cardclaw.ino` 里 `static BatteryWidget battery;` |
| 场景标记 | `virtual bool Scene::wantsTextInput() const`(默认 `false`) |
| 输入开关 | `Input::bareArrows_`(bool,默认 `true`)+ `Input::setBareArrows(bool)` |
| 栈顶查询 | `bool SceneManager::topWantsTextInput() const` |

---

## Task 1: BatteryWidget 组件

新增自包含组件,不依赖任何 scene。本 task 只到「编译通过」—— 还没人用它,设备上看不到效果(Task 2 才接进主循环)。

**Files:**
- Create: `firmware/cardclaw/src/core/BatteryWidget.h`
- Create: `firmware/cardclaw/src/core/BatteryWidget.cpp`

- [ ] **Step 1: 写 BatteryWidget.h**

创建 `firmware/cardclaw/src/core/BatteryWidget.h`:

```cpp
// BatteryWidget — 屏幕右上角常驻电量图标
//
// 主循环在每个 scene 画完后调 draw(),把图标叠在 canvas 最上层。
// poll() 节流读 M5.Power(约 2.5s 一次),电量/充电状态变化时返回 true,
// 让主循环知道"scene 没 dirty 但图标需要重画"。
//
// 纯图标样式:电池外框 + 按电量比例的填充条,不显示数字。
// 颜色 >60% 绿 / 20-60% 黄 / <20% 红;充电时青色填充 + 小闪电。
// 电量读不到(负值)时画灰色空框。

#pragma once
#include <stdint.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;

class BatteryWidget {
public:
    bool poll();                  // 每帧调用;需重画时返回 true
    void draw(M5Canvas& c);       // 在右上角固定区域绘制

private:
    // 图标几何(240x135 屏的右上角)
    static constexpr int X      = 213;   // 电池外框左上角 x
    static constexpr int Y      = 3;     // 电池外框左上角 y
    static constexpr int BODY_W = 21;    // 外框宽
    static constexpr int BODY_H = 11;    // 外框高
    static constexpr int NUB_W  = 2;     // 正极凸起宽
    static constexpr int NUB_H  = 5;     // 正极凸起高

    static constexpr uint32_t READ_INTERVAL_MS = 2500;

    int      level_      = -1;    // 电量 0..100,-1 = 未知
    bool     charging_   = false;
    uint32_t lastReadMs_ = 0;
    bool     firstPoll_  = true;

    int  fillPx() const;          // 当前 level_ 对应的填充条像素宽
    void drawBolt(M5Canvas& c);   // 充电小闪电
};
```

- [ ] **Step 2: 写 BatteryWidget.cpp**

创建 `firmware/cardclaw/src/core/BatteryWidget.cpp`:

```cpp
#include "BatteryWidget.h"
#include <M5Cardputer.h>
#include <M5GFX.h>

// 颜色:基础色用 M5GFX 具名常量,其余用 RGB565 十六进制(与项目其它处一致)
static constexpr uint16_t COL_GREEN  = GREEN;
static constexpr uint16_t COL_YELLOW = 0xFFE0;
static constexpr uint16_t COL_RED    = 0xF800;
static constexpr uint16_t COL_CYAN   = CYAN;
static constexpr uint16_t COL_GRAY   = 0x7BEF;

bool BatteryWidget::poll() {
    uint32_t now = millis();
    if (!firstPoll_ && now - lastReadMs_ < READ_INTERVAL_MS) return false;
    firstPoll_  = false;
    lastReadMs_ = now;

    int level = M5.Power.getBatteryLevel();
    if (level > 100)     level = 100;
    else if (level < 0)  level = -1;          // 读不到 → 未知
    bool charging = (M5.Power.isCharging() == m5::Power_Class::is_charging);

    if (level == level_ && charging == charging_) return false;
    level_    = level;
    charging_ = charging;
    Serial.printf("[batt] level=%d charging=%d\n", level_, charging_ ? 1 : 0);
    return true;
}

int BatteryWidget::fillPx() const {
    if (level_ < 0) return 0;
    int innerW = BODY_W - 4;                  // 外框 1px + 内边距 1px,两侧共 4px
    int px = (level_ * innerW + 50) / 100;    // 四舍五入
    if (px > innerW) px = innerW;
    if (px < 0)      px = 0;
    return px;
}

void BatteryWidget::drawBolt(M5Canvas& c) {
    int cx = X + BODY_W / 2;                  // 电池体中心 x
    c.fillTriangle(cx + 2, Y + 2, cx - 3, Y + 6, cx + 1, Y + 5, WHITE);
    c.fillTriangle(cx - 2, Y + 9, cx + 3, Y + 5, cx - 1, Y + 6, WHITE);
}

void BatteryWidget::draw(M5Canvas& c) {
    // 先清自己的包围盒(含正极凸起),防 scene 未重画时独立叠加产生残影
    c.fillRect(X, Y - 1, BODY_W + NUB_W, BODY_H + 2, BLACK);

    uint16_t outline = (level_ < 0) ? COL_GRAY : WHITE;
    c.drawRect(X, Y, BODY_W, BODY_H, outline);
    int nubY = Y + (BODY_H - NUB_H) / 2;
    c.fillRect(X + BODY_W, nubY, NUB_W, NUB_H, outline);

    if (level_ < 0) return;                   // 未知:只画空框

    int fp = fillPx();
    if (fp > 0) {
        uint16_t fill = charging_      ? COL_CYAN
                      : (level_ > 60)  ? COL_GREEN
                      : (level_ >= 20) ? COL_YELLOW
                      :                  COL_RED;
        c.fillRect(X + 2, Y + 2, fp, BODY_H - 4, fill);
    }
    if (charging_) drawBolt(c);
}
```

- [ ] **Step 3: 编译验证新文件**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -5`
Expected: 编译通过,输出 `Sketch uses N bytes`(`BatteryWidget.cpp` 被编译,但还没人 `#include`,体积几乎不变)。无 error。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/core/BatteryWidget.h firmware/cardclaw/src/core/BatteryWidget.cpp
git commit -m "feat: add BatteryWidget battery indicator component"
```

---

## Task 2: 电量图标接入主循环

把 `BatteryWidget` 接进 `cardclaw.ino` 主循环,做全局叠加。本 task 后图标在所有页面可见。

**Files:**
- Modify: `firmware/cardclaw/cardclaw.ino`

- [ ] **Step 1: 加 include**

`cardclaw.ino` 顶部,把:

```cpp
#include "src/core/SceneManager.h"
#include "src/pages/HomeShell.h"
```

改成:

```cpp
#include "src/core/SceneManager.h"
#include "src/core/BatteryWidget.h"
#include "src/pages/HomeShell.h"
```

- [ ] **Step 2: 加全局实例**

把:

```cpp
static SceneManager manager;
static uint32_t     lastTick = 0;
```

改成:

```cpp
static SceneManager  manager;
static BatteryWidget battery;
static uint32_t      lastTick = 0;
```

- [ ] **Step 3: 改 loop() 绘制段为全局叠加**

把 `loop()` 末尾的:

```cpp
    if (manager.dirty()) {
        manager.draw(canvas);
        canvas.pushSprite(0, 0);
    }
}
```

改成:

```cpp
    bool sceneDirty = manager.dirty();
    bool battDirty  = battery.poll();
    if (sceneDirty) manager.draw(canvas);
    if (sceneDirty || battDirty) {
        battery.draw(canvas);          // 叠在 scene 之上
        canvas.pushSprite(0, 0);
    }
}
```

- [ ] **Step 4: 编译**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -5`
Expected: 编译通过,无 error。

- [ ] **Step 5: 烧录**

Run: `arduino-cli upload -p /dev/cu.usbmodem1101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3`
Expected: 输出 `Hash of data verified.` / 烧录成功。

- [ ] **Step 6: 串口 + 设备验证**(需 controller 跟用户交互)

1. Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 8`
   Expected: 出现 `=== cardclaw boot ===` banner,以及至少一行 `[batt] level=NN charging=N`(USB 连着,`charging` 多为 1)。
2. 让用户看屏幕:Game 选择页右上角有电池图标(USB 连着 → 青色 + 闪电)。按 `Fn`+`/` 切到 AI 页,再 Enter 进 Buddy —— 每个页面右上角都有图标。
3. 让用户**拔掉 USB**:约 3 秒内图标从青色变成电量色(绿/黄/红,取决于实际电量),闪电消失。
4. 让用户**重新插上 USB**:约 3 秒内图标变回青色 + 闪电。
5. 用户确认以上现象 → 通过。

- [ ] **Step 7: 提交**

```bash
git add firmware/cardclaw/cardclaw.ino
git commit -m "feat: overlay battery indicator on all scenes"
```

---

## Task 3: 免-Fn 方向键

给 `Scene` 加 `wantsTextInput()` 标记,`Input` 加 `bareArrows_` 开关,主循环按栈顶 scene 自动切换。导航场景下 `; . , /` 单按即方向键。

**Files:**
- Modify: `firmware/cardclaw/src/core/Scene.h`
- Modify: `firmware/cardclaw/src/core/Input.h`
- Modify: `firmware/cardclaw/src/core/Input.cpp`
- Modify: `firmware/cardclaw/src/core/SceneManager.h`
- Modify: `firmware/cardclaw/src/core/SceneManager.cpp`
- Modify: `firmware/cardclaw/src/scenes/AIChatScene.h`
- Modify: `firmware/cardclaw/cardclaw.ino`
- Modify: `README.md`

- [ ] **Step 1: Scene.h 加 wantsTextInput()**

`src/core/Scene.h`,把:

```cpp
    virtual void update(uint32_t dt_ms) { (void)dt_ms; }
    virtual void draw(M5Canvas& canvas) = 0;
    virtual void onInput(const InputEvent& e) { (void)e; }

    bool dirty() const  { return dirty_; }
```

改成:

```cpp
    virtual void update(uint32_t dt_ms) { (void)dt_ms; }
    virtual void draw(M5Canvas& canvas) = 0;
    virtual void onInput(const InputEvent& e) { (void)e; }

    // true = 文本输入场景(方向键需配合 Fn,; . , / 单按是字符)
    virtual bool wantsTextInput() const { return false; }

    bool dirty() const  { return dirty_; }
```

- [ ] **Step 2: Input.h 加 bareArrows_ 开关**

`src/core/Input.h`,把:

```cpp
class Input {
public:
    void begin();
    void poll();                          // 在每个 loop 头调用一次
    bool next(InputEvent& out);           // 出队,无事件返回 false

private:
```

改成:

```cpp
class Input {
public:
    void begin();
    void poll();                          // 在每个 loop 头调用一次
    bool next(InputEvent& out);           // 出队,无事件返回 false

    // true = 导航场景,; . , / 单按即方向键;false = 文本场景需配合 Fn
    void setBareArrows(bool b) { bareArrows_ = b; }

private:
```

再把:

```cpp
    InputEvent queue[QUEUE_SIZE];
    int head = 0;
    int tail = 0;
```

改成:

```cpp
    InputEvent queue[QUEUE_SIZE];
    int head = 0;
    int tail = 0;

    bool bareArrows_ = true;               // 方向键是否免 Fn(默认导航场景)
```

- [ ] **Step 3: Input.cpp 改方向键判断 + 头注释**

`src/core/Input.cpp`,把头注释里的键盘映射段:

```cpp
// Cardputer 键盘映射 (controller 跟用户交互验证后定稿):
//   - 方向键:  Fn + ;  →  UP
//             Fn + .  →  DOWN
//             Fn + ,  →  LEFT
//             Fn + /  →  RIGHT
//   - ESC:    backtick `  (键盘左上角,无专门 ESC 键)
```

改成:

```cpp
// Cardputer 键盘映射 (controller 跟用户交互验证后定稿):
//   - 方向键:  ; . , /  →  UP / DOWN / LEFT / RIGHT
//             导航场景 (bareArrows_=true,默认): 单按即方向键
//             文本输入场景 (bareArrows_=false): 单按是字符,需配合 Fn
//             Fn + 方向键 在两种场景下都有效
//   - ESC:    backtick `  (键盘左上角,无专门 ESC 键)
```

再把 `poll()` 里的方向键判断:

```cpp
        // Fn + 方向
        if (fn) {
            switch (c) {
                case ';': push({Key::UP,    0, mods}); continue;
                case '.': push({Key::DOWN,  0, mods}); continue;
                case ',': push({Key::LEFT,  0, mods}); continue;
                case '/': push({Key::RIGHT, 0, mods}); continue;
                default:  break;        // 落到下面的 CHAR emit
            }
        }
```

改成:

```cpp
        // 方向键: 导航场景 (bareArrows_) 单按即方向; 文本场景需 Fn
        if (fn || bareArrows_) {
            switch (c) {
                case ';': push({Key::UP,    0, mods}); continue;
                case '.': push({Key::DOWN,  0, mods}); continue;
                case ',': push({Key::LEFT,  0, mods}); continue;
                case '/': push({Key::RIGHT, 0, mods}); continue;
                default:  break;        // 落到下面的 CHAR emit
            }
        }
```

- [ ] **Step 4: SceneManager.h 加 topWantsTextInput() 声明**

`src/core/SceneManager.h`,把:

```cpp
    bool dirty();
    bool empty() const { return stack.empty(); }
    void setStorage(Storage* s) { storage_ = s; }
```

改成:

```cpp
    bool dirty();
    bool empty() const { return stack.empty(); }
    void setStorage(Storage* s) { storage_ = s; }
    bool topWantsTextInput() const;          // 栈顶 scene 是否需要文本输入
```

- [ ] **Step 5: SceneManager.cpp 实现 topWantsTextInput()**

`src/core/SceneManager.cpp`,把:

```cpp
bool SceneManager::dirty() {
    return !stack.empty() && stack.back()->dirty();
}
```

改成:

```cpp
bool SceneManager::dirty() {
    return !stack.empty() && stack.back()->dirty();
}

bool SceneManager::topWantsTextInput() const {
    return !stack.empty() && stack.back()->wantsTextInput();
}
```

- [ ] **Step 6: AIChatScene.h override wantsTextInput()**

`src/scenes/AIChatScene.h`,把:

```cpp
class AIChatScene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
};
```

改成:

```cpp
class AIChatScene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
    bool wantsTextInput() const override { return true; }   // 聊天要打字
};
```

- [ ] **Step 7: cardclaw.ino 每帧切换 bareArrows**

`cardclaw.ino` 的 `loop()`,把开头:

```cpp
void loop() {
    M5Cardputer.update();
    input.poll();
```

改成:

```cpp
void loop() {
    M5Cardputer.update();
    input.setBareArrows(!manager.topWantsTextInput());
    input.poll();
```

- [ ] **Step 8: 编译**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -5`
Expected: 编译通过,无 error。

- [ ] **Step 9: 烧录**

Run: `arduino-cli upload -p /dev/cu.usbmodem1101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3`
Expected: 烧录成功。

- [ ] **Step 10: 设备验证**(需 controller 跟用户交互)

让用户操作并确认:

1. **免-Fn 导航**:Game 选择页,**不按 Fn** 直接按 `;` / `.` → 光标在 Dino/Snake/2048 间上下移动。
2. **免-Fn 切页**:不按 Fn 按 `,` 或 `/` → Game ⇄ AI 页切换。
3. **Fn 仍有效**:按 `Fn`+`;` / `Fn`+`.` → 光标照样移动(回归)。
4. **Buddy 不受影响**:AI 页选 Buddy → Enter 进入,BuddyScene 正常渲染,按 `` ` ``(ESC)能退回;方向键不会让它崩。
5. **回归 NVS**:切到 AI 页,断电重开 → 开机停在 AI 页(上次 page 记忆仍正常)。
6. **回归 电量图标**:以上每个页面右上角电量图标仍在。

用户确认全部通过。

- [ ] **Step 11: 更新 README**

`README.md`,把整个「操作约定」段:

```
## 操作约定

| 键 | Home (Level 1) | 游戏内 (Level 2) |
|---|---|---|
| Fn + `,` / `/` | 切 Game ⇄ AI | 各游戏自己用 |
| Fn + `;` / `.` | Game 屏选游戏 | 各游戏自己用 |
| Enter | 进入选中项 | 各游戏自己用 |
| `` ` `` (ESC) | 不响应 | 退回 Home |
```

改成:

```
## 操作约定

导航场景(菜单 / Buddy 等)下方向键 `; . , /` 单按即可,无需 Fn;`Fn + 方向键` 仍有效。文本输入场景(AI Chat)下 `; . , /` 是字符,需配合 Fn 才作方向键。

| 键 | Home (Level 1) | 游戏内 (Level 2) |
|---|---|---|
| `,` / `/` | 切 Game ⇄ AI | 各游戏自己用 |
| `;` / `.` | Game 屏选游戏 | 各游戏自己用 |
| Enter | 进入选中项 | 各游戏自己用 |
| `` ` `` (ESC) | 不响应 | 退回 Home |

屏幕右上角常驻电量图标:电池外框按电量比例填充并变色(>60% 绿 / 20-60% 黄 / <20% 红),充电时变青色 + 闪电符号。
```

- [ ] **Step 12: 提交**

```bash
git add firmware/cardclaw/src/core/Scene.h firmware/cardclaw/src/core/Input.h firmware/cardclaw/src/core/Input.cpp firmware/cardclaw/src/core/SceneManager.h firmware/cardclaw/src/core/SceneManager.cpp firmware/cardclaw/src/scenes/AIChatScene.h firmware/cardclaw/cardclaw.ino README.md
git commit -m "feat: bare arrow keys in navigation scenes"
```

---

## 验收对照(spec §6)

| spec §6 条目 | 对应 Task / Step |
|---|---|
| 1. 编译 0 error | Task 1 S3 / Task 2 S4 / Task 3 S8 |
| 2. 烧录成功 | Task 2 S5 / Task 3 S9 |
| 3. 图标常驻各页面 | Task 2 S6.2 / Task 3 S10.6 |
| 4. 电量反映 | Task 2 S6.3(电量色)|
| 5. 充电指示 | Task 2 S6.3–6.4 |
| 6. 免-Fn 导航 | Task 3 S10.1–10.2 |
| 7. Buddy 不受影响 | Task 3 S10.4 |
| 8. 回归(导航 / NVS / Buddy) | Task 3 S10.3–10.6 |
| 9. 串口干净 | Task 2 S6.1(boot banner,无 panic)|
