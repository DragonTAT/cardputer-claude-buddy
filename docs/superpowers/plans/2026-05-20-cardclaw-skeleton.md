# Cardclaw 应用骨架 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在 Cardputer 上跑一个可用的应用骨架 —— 主屏 ←/→ 切 Game 选择 / AI 入口两 page，Enter 进入 4 个 stub scene（Dino/Snake/2048/AIChat），Esc 退回，主屏 page 状态在 NVS 中持久化。

**Architecture:** 固定时间步主循环 + 双缓冲 canvas + Scene 栈 + 事件抽象 + ESP32 内置 NVS 持久化。HomeShell 是栈底永驻 Scene，内部托管两个 Page 对象；其它 scene 通过 push/pop 进出。

**Tech Stack:** arduino-cli 1.4.1 + `m5stack:esp32` core 3.3.7 + M5Cardputer 1.1.1（M5Unified + M5GFX 同包） + ESP32 `Preferences`（NVS） + 现有 `tools/serial_capture.py`。

**前置条件**（已在本机准备好）：

- arduino-cli + 板支持包 + M5Cardputer 库已装
- `/Users/chen/Desktop/claude/cardclaw/firmware/hello/hello.ino` 已验证编译/烧录/串口/SD 卡链路全通
- `.venv` 含 pyserial，`tools/serial_capture.py` 可用
- Cardputer 用 USB 接在 `/dev/cu.usbmodem101`，32GB MBR+FAT32 SD 卡已插入
- 网络代理已配在 `~/Library/Arduino15/arduino-cli.yaml`（`network.proxy: http://127.0.0.1:1082`）

**Spec:** [docs/superpowers/specs/2026-05-20-cardclaw-skeleton-design.md](../specs/2026-05-20-cardclaw-skeleton-design.md)

**关于"测试"**：ESP32 单元测试不实用（spec §6 明确）。本计划每个任务的"测试"步骤都是 `arduino-cli compile` + `arduino-cli upload` + `serial_capture.py` 抓串口比对，外加肉眼看屏幕。

---

## File Structure

新建 22 个文件 + 1 个 git 初始化：

```
cardclaw/                                ← repo root,所有命令默认 cwd
├── .git/                                Task 0 创建
├── .gitignore                           Task 0
├── README.md                            Task 11
├── firmware/
│   ├── hello/                           已存在,不动
│   └── cardclaw/                        本计划主体
│       ├── cardclaw.ino                 Task 1 创建,逐步演进到 Task 10
│       └── src/
│           ├── core/
│           │   ├── Scene.h              Task 3
│           │   ├── Input.h              Task 4
│           │   ├── Input.cpp            Task 4
│           │   ├── Storage.h            Task 5
│           │   ├── Storage.cpp          Task 5
│           │   ├── SceneManager.h       Task 7
│           │   └── SceneManager.cpp     Task 7
│           ├── scenes/
│           │   ├── DinoScene.h          Task 6
│           │   ├── DinoScene.cpp        Task 6
│           │   ├── SnakeScene.h         Task 6
│           │   ├── SnakeScene.cpp       Task 6
│           │   ├── Game2048Scene.h      Task 6
│           │   ├── Game2048Scene.cpp    Task 6
│           │   ├── AIChatScene.h        Task 6
│           │   └── AIChatScene.cpp      Task 6
│           └── pages/
│               ├── GameSelectPage.h     Task 8
│               ├── GameSelectPage.cpp   Task 8
│               ├── AIEntryPage.h        Task 8
│               ├── AIEntryPage.cpp      Task 8
│               ├── HomeShell.h          Task 9 (class HomeShellScene)
│               └── HomeShell.cpp        Task 9
├── tools/                               已存在,不动
├── .venv/                               已存在,不动 (.gitignore 排除)
└── docs/                                已存在 spec,Task 11 加 README 顶层引用
```

每个文件职责见 spec §4.2。每个文件目标 < 150 行（HomeShell 略大，~200 行）。

**Naming 一致性约定**（贯穿全 plan，重要）：

| 概念 | 名称 |
|---|---|
| Scene 基类 | `Scene` |
| Scene 切换 ID 枚举 | `SceneId { HOME_SHELL, DINO, SNAKE, G2048, AI_CHAT }` |
| HomeShell 文件名 | `HomeShell.h` / `HomeShell.cpp` |
| HomeShell 类名 | `HomeShellScene`（派生自 `Scene`） |
| Input 事件类型 | `InputEvent { Key key; char ch; uint8_t mods; }` |
| Key 枚举 | `Key { NONE, LEFT, RIGHT, UP, DOWN, ENTER, ESC, DEL, CHAR, OTHER }` |
| Modifier 位掩码 | bit 0 = Shift，bit 1 = Fn，bit 2 = Ctrl |
| Storage NVS namespace | `"cardclaw"`（小写） |
| NVS key | `"last_page"`（整数，0 = Game，1 = AI） |
| 主循环步长 | `STEP_MS = 16`（≈62.5 fps） |
| Canvas | `M5Canvas`，跟 `M5Cardputer.Display` 同尺寸（240×135） |

---

## Task 0: 初始化 git 仓库 + .gitignore

**Files:**
- Create: `.gitignore`
- Touch: 整个仓库（`git init`）

- [ ] **Step 1: 检查仓库是不是已经初始化**

Run: `cd /Users/chen/Desktop/claude/cardclaw && [ -d .git ] && echo "exists" || echo "no .git"`
Expected: `no .git`
（注：`.codex_git` 是 codex 的内部目录，不是标准 git，**不要动**）

- [ ] **Step 2: 创建 .gitignore**

写入 `/Users/chen/Desktop/claude/cardclaw/.gitignore`：

```
# Python venv
.venv/

# macOS
.DS_Store

# Arduino build cache
**/build/
**/.build/

# Editors
.idea/
.vscode/
*.swp
*~

# Backup
~$*
```

- [ ] **Step 3: 初始化 git，定义首次提交**

```bash
cd /Users/chen/Desktop/claude/cardclaw
git init
git add .gitignore firmware/hello tools/serial_capture.py docs/superpowers/specs/2026-05-20-cardclaw-skeleton-design.md docs/superpowers/plans/2026-05-20-cardclaw-skeleton.md
git commit -m "chore: init repo with hello baseline, spec, and plan"
```

Expected: 一次 commit，约 5 个文件入库。

- [ ] **Step 4: 检查 status 干净**

Run: `git status`
Expected: `nothing to commit, working tree clean`（除了 `.venv/` 等已被 gitignore 忽略的）

---

## Task 1: cardclaw.ino 引导 + 串口 banner

**Files:**
- Create: `firmware/cardclaw/cardclaw.ino`

最薄的 ino：M5 初始化 + 屏幕变黑（清掉 hello.ino 残留） + 串口 banner。

- [ ] **Step 1: 写 cardclaw.ino**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/cardclaw.ino`：

```cpp
// cardclaw — 应用骨架引导
// 本文件只做 M5 初始化和串口 banner;主循环逻辑在 Task 10 填实。

#include <M5Cardputer.h>

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);          // true = 启用键盘
    M5Cardputer.Display.setRotation(1);
    M5Cardputer.Display.fillScreen(BLACK);

    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== cardclaw boot ===");
}

void loop() {
    M5Cardputer.update();
    delay(50);
}
```

- [ ] **Step 2: 编译**

Run: `cd /Users/chen/Desktop/claude/cardclaw && arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
Expected: 输出末尾 `Sketch uses N bytes (M%) of program storage space.`，无 error。warning（M5Stack core 自己的 `#define` 重定义）可忽略。

- [ ] **Step 3: 烧录**

Run: `arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
Expected: `Hash of data verified.` + `Hard resetting via RTS pin...`

- [ ] **Step 4: 读串口验证 boot banner**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 4`
Expected: 输出含 `=== cardclaw boot ===` 子串

屏幕：全黑（这一步不画东西，下个 task 加 banner）

- [ ] **Step 5: 提交**

```bash
git add firmware/cardclaw/cardclaw.ino
git commit -m "feat: cardclaw boot skeleton with serial banner"
```

---

## Task 2: 加 M5Canvas 双缓冲 + 启动画面

**Files:**
- Modify: `firmware/cardclaw/cardclaw.ino`

加入 `M5Canvas` 全屏双缓冲，在屏幕上画启动画面。这是后面所有 Scene 渲染的基础。

- [ ] **Step 1: 改写 cardclaw.ino 加 canvas**

完整替换 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/cardclaw.ino`：

```cpp
// cardclaw — 应用骨架引导
// Task 2: 加 M5Canvas 双缓冲

#include <M5Cardputer.h>

static M5Canvas canvas(&M5Cardputer.Display);

static void drawBootScreen() {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(2);
    canvas.setCursor(60, 30);
    canvas.println("cardclaw");
    canvas.setTextColor(WHITE, BLACK);
    canvas.setTextSize(1);
    canvas.setCursor(40, 70);
    canvas.println("skeleton booting...");
    canvas.pushSprite(0, 0);
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);

    canvas.createSprite(M5Cardputer.Display.width(),
                        M5Cardputer.Display.height());

    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== cardclaw boot ===");
    Serial.printf("display: %dx%d\n",
                  M5Cardputer.Display.width(),
                  M5Cardputer.Display.height());

    drawBootScreen();
}

void loop() {
    M5Cardputer.update();
    delay(50);
}
```

- [ ] **Step 2: 编译 + 烧录**

```bash
cd /Users/chen/Desktop/claude/cardclaw
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```
Expected: 编译通过，烧录通过。

- [ ] **Step 3: 验证屏幕 + 串口**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 4`
Expected 串口输出含: `=== cardclaw boot ===`、`display: 240x135`
Expected 屏幕: 绿色 `cardclaw` 大字 + 白色 `skeleton booting...` 小字

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/cardclaw.ino
git commit -m "feat: add M5Canvas double-buffer and boot screen"
```

---

## Task 3: Scene 抽象基类

**Files:**
- Create: `firmware/cardclaw/src/core/Scene.h`

Scene 基类规定所有 scene 的契约（spec §3.2）。纯头文件，没有 .cpp。

- [ ] **Step 1: 写 Scene.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/core/Scene.h`：

```cpp
// Scene — 所有屏幕场景的抽象基类
// 契约 (spec §3.2):
//   - onEnter/onExit/onResume 生命周期
//   - update(dt) 固定时间步推进
//   - draw(canvas) 仅在 dirty 时被调用
//   - onInput(event) 单个键事件
// 子类必须实现 draw(),其余可选

#pragma once
#include <stdint.h>

class M5Canvas;
struct InputEvent;

class Scene {
public:
    virtual ~Scene() = default;

    virtual void onEnter()  {}                       // push 后第一次激活
    virtual void onExit()   {}                       // pop 前最后调用
    virtual void onResume() {}                       // 上层 pop 后回到自己

    virtual void update(uint32_t dt_ms) { (void)dt_ms; }
    virtual void draw(M5Canvas& canvas) = 0;
    virtual void onInput(const InputEvent& e) { (void)e; }

    bool dirty() const  { return dirty_; }
    void markDirty()    { dirty_ = true; }
    void clearDirty()   { dirty_ = false; }

protected:
    bool dirty_ = true;        // 初次创建即 dirty,确保 draw 跑一次
};
```

- [ ] **Step 2: 验证编译不影响（include 一下确保头干净）**

临时在 `cardclaw.ino` 顶部加 `#include "src/core/Scene.h"`，编译。

Run: `cd /Users/chen/Desktop/claude/cardclaw && arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
Expected: 编译通过，0 error。

- [ ] **Step 3: 移除临时 include**

把 cardclaw.ino 顶部刚加的 `#include "src/core/Scene.h"` 删掉，编译再验一次还通过：

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
Expected: 编译通过。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/core/Scene.h
git commit -m "feat: add Scene abstract base class"
```

---

## Task 4: Input 抽象 + 键映射发现

**Files:**
- Create: `firmware/cardclaw/src/core/Input.h`
- Create: `firmware/cardclaw/src/core/Input.cpp`
- Modify: `firmware/cardclaw/cardclaw.ino`（临时加键调试，本任务结束保留，Task 10 移除）

Input 把 M5Cardputer.Keyboard 的原始状态翻译成离散 `InputEvent`，scene 拿到干净的事件流。

**重要**：Cardputer 没有专门的方向键，方向是 `Fn + ; . , /` 组合。本任务**先按这个假设实现 + 验证**，如果实际键码不一致，第 6 步修正。

- [ ] **Step 1: 写 Input.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/core/Input.h`：

```cpp
// Input — 键盘事件抽象
// 把 M5Cardputer.Keyboard 的 raw state 翻译成离散 InputEvent,
// scene 通过 Input::next() 拿到干净的事件流。
//
// 队列容量 8;溢出直接丢弃新事件 (输入慢于消费,正常情况不会满)。

#pragma once
#include <stdint.h>

enum class Key : uint8_t {
    NONE = 0,
    LEFT, RIGHT, UP, DOWN,
    ENTER, ESC, DEL,
    CHAR,                   // 普通可打印字符,具体字符在 ch 字段
    OTHER,                  // 已知但无对应映射的键
};

struct InputEvent {
    Key      key  = Key::NONE;
    char     ch   = 0;      // 仅 key == CHAR 有效
    uint8_t  mods = 0;      // bit 0=Shift, bit 1=Fn, bit 2=Ctrl
};

class Input {
public:
    void begin();
    void poll();                          // 在每个 loop 头调用一次
    bool next(InputEvent& out);           // 出队,无事件返回 false

private:
    static constexpr int QUEUE_SIZE = 8;
    InputEvent queue[QUEUE_SIZE];
    int head = 0;
    int tail = 0;
    bool prevPressed = false;             // 边沿检测,避免按住重复

    void push(const InputEvent& e);
};
```

- [ ] **Step 2: 写 Input.cpp**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/core/Input.cpp`：

```cpp
// Input.cpp — 键盘事件翻译实现
//
// Cardputer 键盘映射约定 (验证后定稿,见 Step 6):
//   - 方向键:  Fn + ;  →  UP
//             Fn + .  →  DOWN
//             Fn + ,  →  LEFT
//             Fn + /  →  RIGHT
//   - ESC:    backtick `  (键盘左上角,无专门 ESC 键)
//   - ENTER:  state.enter
//   - DEL:    state.del
//   - 其它字符直接 emit Key::CHAR + ch

#include "Input.h"
#include <M5Cardputer.h>

void Input::begin() {
    head = tail = 0;
    prevPressed = false;
}

void Input::push(const InputEvent& e) {
    int nextTail = (tail + 1) % QUEUE_SIZE;
    if (nextTail == head) return;          // 满,丢弃
    queue[tail] = e;
    tail = nextTail;
}

bool Input::next(InputEvent& out) {
    if (head == tail) return false;
    out = queue[head];
    head = (head + 1) % QUEUE_SIZE;
    return true;
}

void Input::poll() {
    bool isChange  = M5Cardputer.Keyboard.isChange();
    bool isPressed = M5Cardputer.Keyboard.isPressed();

    // 只在"从无到有"边沿生成事件,避免按住重复
    if (!isChange) return;
    if (!isPressed) { prevPressed = false; return; }
    if (prevPressed) return;
    prevPressed = true;

    auto state = M5Cardputer.Keyboard.keysState();

    uint8_t mods = 0;
    if (state.shift) mods |= 0x1;
    if (state.fn)    mods |= 0x2;
    if (state.ctrl)  mods |= 0x4;

    // 高优先级:特殊状态键
    if (state.enter) { push({Key::ENTER, 0, mods}); return; }
    if (state.del)   { push({Key::DEL,   0, mods}); return; }

    bool fn = state.fn;
    for (char c : state.word) {
        Key  k = Key::CHAR;
        char ch = c;

        // ESC 用 backtick
        if (c == '`' && !fn) {
            push({Key::ESC, 0, mods});
            continue;
        }

        // Fn + 方向
        if (fn) {
            switch (c) {
                case ';': k = Key::UP;    ch = 0; break;
                case '.': k = Key::DOWN;  ch = 0; break;
                case ',': k = Key::LEFT;  ch = 0; break;
                case '/': k = Key::RIGHT; ch = 0; break;
                default:  k = Key::CHAR;             // Fn + 其它字符还是字符
            }
        }

        push({k, ch, mods});
    }
}
```

- [ ] **Step 3: 在 cardclaw.ino 加临时键调试**

完整替换 `cardclaw.ino`：

```cpp
// cardclaw — Task 4: 加 Input 临时调试

#include <M5Cardputer.h>
#include "src/core/Input.h"

static M5Canvas canvas(&M5Cardputer.Display);
static Input    input;

static void drawBootScreen() {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(2);
    canvas.setCursor(60, 30);
    canvas.println("cardclaw");
    canvas.setTextColor(WHITE, BLACK);
    canvas.setTextSize(1);
    canvas.setCursor(20, 70);
    canvas.println("Task 4: input test");
    canvas.setCursor(20, 90);
    canvas.println("press keys, see serial");
    canvas.pushSprite(0, 0);
}

static const char* keyName(Key k) {
    switch (k) {
        case Key::NONE:  return "NONE";
        case Key::LEFT:  return "LEFT";
        case Key::RIGHT: return "RIGHT";
        case Key::UP:    return "UP";
        case Key::DOWN:  return "DOWN";
        case Key::ENTER: return "ENTER";
        case Key::ESC:   return "ESC";
        case Key::DEL:   return "DEL";
        case Key::CHAR:  return "CHAR";
        case Key::OTHER: return "OTHER";
    }
    return "?";
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);
    canvas.createSprite(M5Cardputer.Display.width(),
                        M5Cardputer.Display.height());

    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== cardclaw boot ===");

    input.begin();
    drawBootScreen();

    Serial.println("[input] press keys to test mapping");
}

void loop() {
    M5Cardputer.update();
    input.poll();

    InputEvent e;
    while (input.next(e)) {
        Serial.printf("[input] key=%s ch=%d mods=0x%02x\n",
                      keyName(e.key), (int)e.ch, e.mods);
    }
    delay(20);
}
```

- [ ] **Step 4: 编译 + 烧录**

```bash
cd /Users/chen/Desktop/claude/cardclaw
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```
Expected: 编译通过，烧录通过。

- [ ] **Step 5: 测键映射，第一轮：纯字符 + ENTER + DEL + 反引号**

启动串口监听 10 秒，期间按以下键并对照预期输出：

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 12`

按键 + 预期输出：

| 按键 | 期望串口输出（substring） |
|---|---|
| `a` | `key=CHAR ch=97 mods=0x00` |
| `1` | `key=CHAR ch=49 mods=0x00` |
| Enter | `key=ENTER ch=0 mods=0x00` |
| Del/Backspace | `key=DEL ch=0 mods=0x00` |
| 反引号 `` ` `` (左上角) | `key=ESC ch=0 mods=0x00` |
| Shift + `a` | 应有 `mods=0x01`（`A` 还是 `a` 取决于 keysState.word 是否已应用 shift） |

如果"反引号 → ESC"不通（比如 Cardputer 的左上角不是反引号），到 spec §8 列的备选位（Fn+某个键）做映射，记下来。

- [ ] **Step 6: 测键映射，第二轮：Fn + 方向**

继续在监听窗口内按：

| 按键 | 期望输出 |
|---|---|
| Fn + `;` | `key=UP ch=0 mods=0x02` |
| Fn + `.` | `key=DOWN ch=0 mods=0x02` |
| Fn + `,` | `key=LEFT ch=0 mods=0x02` |
| Fn + `/` | `key=RIGHT ch=0 mods=0x02` |

**如果 Fn+方向不工作**（比如 keysState.word 里看到的是别的字符，或 state.fn 没置位）：

a. 不要 panic
b. 观察串口里实际看到什么 `ch=` 值（比如 Fn+; 可能出来 `ch=59` 或其它）
c. 把 `Input.cpp` 里的 `switch (c)` 那段 case 改成实际观察到的字符
d. 重新编译烧录验证

把最终验证通过的映射写在 `Input.cpp` 顶部注释里（替换"验证后定稿"那段）。

- [ ] **Step 7: 提交（保留临时调试，下个 task 还用得到）**

```bash
git add firmware/cardclaw/src/core/Input.h firmware/cardclaw/src/core/Input.cpp firmware/cardclaw/cardclaw.ino
git commit -m "feat: add Input abstraction with key mapping verified on device"
```

---

## Task 5: Storage（NVS）持久化

**Files:**
- Create: `firmware/cardclaw/src/core/Storage.h`
- Create: `firmware/cardclaw/src/core/Storage.cpp`
- Modify: `firmware/cardclaw/cardclaw.ino`（加临时 NVS 读写验证）

Storage 包装 ESP32 `Preferences` 库，只暴露我们要的 API（getLastPage / setLastPage）。NVS 默认值 0 = Game 屏。

- [ ] **Step 1: 写 Storage.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/core/Storage.h`：

```cpp
// Storage — NVS (ESP32 内置 flash) 持久化包装
// 当前只有 last_page;后期加 highscore 等用同样模式。

#pragma once
#include <Preferences.h>

class Storage {
public:
    void begin();
    int  getLastPage();                   // 0 或 1; NVS 没值时返回 0
    void setLastPage(int page);

private:
    static constexpr const char* NS = "cardclaw";
    Preferences prefs;
};
```

- [ ] **Step 2: 写 Storage.cpp**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/core/Storage.cpp`：

```cpp
#include "Storage.h"
#include <Arduino.h>

void Storage::begin() {
    if (!prefs.begin(NS, false)) {
        Serial.println("[storage] NVS begin failed, defaults will be used");
    }
}

int Storage::getLastPage() {
    int v = prefs.getInt("last_page", 0);
    if (v != 0 && v != 1) {
        Serial.printf("[storage] last_page=%d out of range, clamping to 0\n", v);
        v = 0;
    }
    return v;
}

void Storage::setLastPage(int page) {
    if (page != 0 && page != 1) {
        Serial.printf("[storage] setLastPage rejected: %d\n", page);
        return;
    }
    prefs.putInt("last_page", page);
}
```

- [ ] **Step 3: 在 cardclaw.ino 加临时 NVS 读写验证**

完整替换 `cardclaw.ino`（在 Task 4 基础上加 storage 调试）：

```cpp
// cardclaw — Task 5: 加 Storage 临时调试

#include <M5Cardputer.h>
#include "src/core/Input.h"
#include "src/core/Storage.h"

static M5Canvas canvas(&M5Cardputer.Display);
static Input    input;
static Storage  storage;

static void drawBootScreen(int lastPage) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(2);
    canvas.setCursor(60, 20);
    canvas.println("cardclaw");
    canvas.setTextColor(WHITE, BLACK);
    canvas.setTextSize(1);
    canvas.setCursor(20, 60);
    canvas.printf("last_page = %d", lastPage);
    canvas.setCursor(20, 80);
    canvas.println("press 1 -> game, 2 -> ai");
    canvas.setCursor(20, 100);
    canvas.println("then reset, see persist");
    canvas.pushSprite(0, 0);
}

static const char* keyName(Key k) {
    switch (k) {
        case Key::NONE:  return "NONE";
        case Key::LEFT:  return "LEFT";
        case Key::RIGHT: return "RIGHT";
        case Key::UP:    return "UP";
        case Key::DOWN:  return "DOWN";
        case Key::ENTER: return "ENTER";
        case Key::ESC:   return "ESC";
        case Key::DEL:   return "DEL";
        case Key::CHAR:  return "CHAR";
        case Key::OTHER: return "OTHER";
    }
    return "?";
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);
    canvas.createSprite(M5Cardputer.Display.width(),
                        M5Cardputer.Display.height());

    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== cardclaw boot ===");

    storage.begin();
    int lp = storage.getLastPage();
    Serial.printf("[storage] last_page read: %d\n", lp);

    input.begin();
    drawBootScreen(lp);
}

void loop() {
    M5Cardputer.update();
    input.poll();

    InputEvent e;
    while (input.next(e)) {
        Serial.printf("[input] key=%s ch=%d mods=0x%02x\n",
                      keyName(e.key), (int)e.ch, e.mods);

        if (e.key == Key::CHAR && e.ch == '1') {
            storage.setLastPage(0);
            Serial.println("[storage] wrote last_page=0");
        }
        if (e.key == Key::CHAR && e.ch == '2') {
            storage.setLastPage(1);
            Serial.println("[storage] wrote last_page=1");
        }
    }
    delay(20);
}
```

- [ ] **Step 4: 编译 + 烧录**

```bash
cd /Users/chen/Desktop/claude/cardclaw
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```
Expected: 通过。

- [ ] **Step 5: 验证持久化**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 3`
Expected: 串口含 `[storage] last_page read: 0`（首次开机默认 0）

按键 `2`，期望串口出现 `[storage] wrote last_page=1`。

按 Cardputer 上的 RESET 按钮（板侧面）或拔插 USB，然后立刻：

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 3`
Expected: 串口含 `[storage] last_page read: 1`（持久化生效）

按键 `1` 恢复成 0，再 reset 验证一次读到 0。

- [ ] **Step 6: 提交**

```bash
git add firmware/cardclaw/src/core/Storage.h firmware/cardclaw/src/core/Storage.cpp firmware/cardclaw/cardclaw.ino
git commit -m "feat: add NVS Storage with verified last_page persistence"
```

---

## Task 6: 四个 stub scene

**Files:**
- Create: `firmware/cardclaw/src/scenes/DinoScene.{h,cpp}`
- Create: `firmware/cardclaw/src/scenes/SnakeScene.{h,cpp}`
- Create: `firmware/cardclaw/src/scenes/Game2048Scene.{h,cpp}`
- Create: `firmware/cardclaw/src/scenes/AIChatScene.{h,cpp}`

每个 stub scene 只画自己的标题 + 一行提示，不响应除 Esc 外的任何键（Esc 由 SceneManager 全局处理）。

- [ ] **Step 1: 写 DinoScene.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/scenes/DinoScene.h`：

```cpp
#pragma once
#include "../core/Scene.h"

class DinoScene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
};
```

- [ ] **Step 2: 写 DinoScene.cpp**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/scenes/DinoScene.cpp`：

```cpp
#include "DinoScene.h"
#include <M5GFX.h>

void DinoScene::draw(M5Canvas& canvas) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(3);
    canvas.setCursor(70, 30);
    canvas.println("Dino");
    canvas.setTextSize(1);
    canvas.setTextColor(WHITE, BLACK);
    canvas.setCursor(40, 80);
    canvas.println("stub - real game later");
    canvas.setTextColor(0x7BEF, BLACK);    // 灰
    canvas.setCursor(60, 110);
    canvas.println("ESC to back");
    clearDirty();
}
```

- [ ] **Step 3: 写 SnakeScene.h 和 SnakeScene.cpp（同 pattern）**

`SnakeScene.h`:

```cpp
#pragma once
#include "../core/Scene.h"

class SnakeScene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
};
```

`SnakeScene.cpp`：

```cpp
#include "SnakeScene.h"
#include <M5GFX.h>

void SnakeScene::draw(M5Canvas& canvas) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(3);
    canvas.setCursor(60, 30);
    canvas.println("Snake");
    canvas.setTextSize(1);
    canvas.setTextColor(WHITE, BLACK);
    canvas.setCursor(40, 80);
    canvas.println("stub - real game later");
    canvas.setTextColor(0x7BEF, BLACK);
    canvas.setCursor(60, 110);
    canvas.println("ESC to back");
    clearDirty();
}
```

- [ ] **Step 4: 写 Game2048Scene.h 和 .cpp**

`Game2048Scene.h`:

```cpp
#pragma once
#include "../core/Scene.h"

class Game2048Scene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
};
```

`Game2048Scene.cpp`:

```cpp
#include "Game2048Scene.h"
#include <M5GFX.h>

void Game2048Scene::draw(M5Canvas& canvas) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(3);
    canvas.setCursor(70, 30);
    canvas.println("2048");
    canvas.setTextSize(1);
    canvas.setTextColor(WHITE, BLACK);
    canvas.setCursor(40, 80);
    canvas.println("stub - real game later");
    canvas.setTextColor(0x7BEF, BLACK);
    canvas.setCursor(60, 110);
    canvas.println("ESC to back");
    clearDirty();
}
```

- [ ] **Step 5: 写 AIChatScene.h 和 .cpp**

`AIChatScene.h`:

```cpp
#pragma once
#include "../core/Scene.h"

class AIChatScene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
};
```

`AIChatScene.cpp`:

```cpp
#include "AIChatScene.h"
#include <M5GFX.h>

void AIChatScene::draw(M5Canvas& canvas) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(CYAN, BLACK);
    canvas.setTextSize(3);
    canvas.setCursor(60, 30);
    canvas.println("AI Chat");
    canvas.setTextSize(1);
    canvas.setTextColor(WHITE, BLACK);
    canvas.setCursor(40, 80);
    canvas.println("coming soon...");
    canvas.setTextColor(0x7BEF, BLACK);
    canvas.setCursor(60, 110);
    canvas.println("ESC to back");
    clearDirty();
}
```

- [ ] **Step 6: 编译验证**

Run: `cd /Users/chen/Desktop/claude/cardclaw && arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
Expected: 编译通过。这 8 个新文件没有被 ino 引用，只是验证它们的语法和依赖正确。

- [ ] **Step 7: 提交**

```bash
git add firmware/cardclaw/src/scenes/
git commit -m "feat: add 4 stub scenes (Dino, Snake, 2048, AIChat)"
```

---

## Task 7: SceneManager（栈 + 工厂 + 全局 Esc 处理）

**Files:**
- Create: `firmware/cardclaw/src/core/SceneManager.h`
- Create: `firmware/cardclaw/src/core/SceneManager.cpp`
- Modify: `firmware/cardclaw/cardclaw.ino`（临时改成 push 一个 stub scene 来验证）

SceneManager 持有 scene 栈，提供 push（带工厂）/ pop / update / draw / dispatchInput。Esc 全局拦截：若栈深 > 1 则 pop，否则忽略（spec §5）。

- [ ] **Step 1: 写 SceneManager.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/core/SceneManager.h`：

```cpp
// SceneManager — Scene 栈 + 工厂 + 全局事件分发
//
// 栈底是永驻 scene (HomeShellScene),不能 pop。
// push(SceneId) 通过 createScene() 工厂 new 出实例。
// pushRoot(Scene*) 用于显式压入栈底 (HomeShellScene 由 ino 构造)。
// pop() 弹栈,调 onExit + delete,然后调下一栈顶的 onResume。

#pragma once
#include <vector>
#include <stdint.h>

class Scene;
class M5Canvas;
struct InputEvent;

enum class SceneId : uint8_t {
    HOME_SHELL = 0,
    DINO,
    SNAKE,
    G2048,
    AI_CHAT,
};

class SceneManager {
public:
    void pushRoot(Scene* scene);             // 显式压栈底
    void push(SceneId id);                    // 工厂 + 压栈
    void pop();                               // 弹栈顶 (栈深 <= 1 时空操作)

    void update(uint32_t dt_ms);
    void draw(M5Canvas& canvas);
    void dispatchInput(const InputEvent& e);

    bool dirty();
    bool empty() const { return stack.empty(); }

private:
    std::vector<Scene*> stack;
    Scene* createScene(SceneId id);
};
```

- [ ] **Step 2: 写 SceneManager.cpp**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/core/SceneManager.cpp`：

```cpp
#include "SceneManager.h"
#include "Scene.h"
#include "Input.h"
#include "../scenes/DinoScene.h"
#include "../scenes/SnakeScene.h"
#include "../scenes/Game2048Scene.h"
#include "../scenes/AIChatScene.h"
#include <Arduino.h>

void SceneManager::pushRoot(Scene* scene) {
    if (!scene) {
        Serial.println("[manager] pushRoot: null scene");
        return;
    }
    stack.push_back(scene);
    scene->onEnter();
}

void SceneManager::push(SceneId id) {
    Scene* s = createScene(id);
    if (!s) {
        Serial.printf("[manager] push failed: id=%d (oom or unsupported)\n", (int)id);
        return;
    }
    stack.push_back(s);
    s->onEnter();
}

void SceneManager::pop() {
    if (stack.size() <= 1) return;        // 不 pop 栈底
    Scene* top = stack.back();
    top->onExit();
    delete top;
    stack.pop_back();
    if (!stack.empty()) {
        stack.back()->onResume();
        stack.back()->markDirty();        // 重画恢复的 scene
    }
}

void SceneManager::update(uint32_t dt_ms) {
    if (!stack.empty()) stack.back()->update(dt_ms);
}

void SceneManager::draw(M5Canvas& canvas) {
    if (stack.empty()) return;
    stack.back()->draw(canvas);
    // 注:draw() 实现里子类自行 clearDirty()
}

void SceneManager::dispatchInput(const InputEvent& e) {
    // ESC 全局拦截:栈深 > 1 时 pop;否则忽略 (spec §5)
    if (e.key == Key::ESC) {
        if (stack.size() > 1) pop();
        return;
    }
    if (!stack.empty()) stack.back()->onInput(e);
}

bool SceneManager::dirty() {
    return !stack.empty() && stack.back()->dirty();
}

Scene* SceneManager::createScene(SceneId id) {
    switch (id) {
        case SceneId::DINO:    return new DinoScene();
        case SceneId::SNAKE:   return new SnakeScene();
        case SceneId::G2048:   return new Game2048Scene();
        case SceneId::AI_CHAT: return new AIChatScene();
        case SceneId::HOME_SHELL:
            // HomeShell 由 ino 构造并 pushRoot,工厂不创建
            Serial.println("[manager] HOME_SHELL not creatable via factory");
            return nullptr;
    }
    return nullptr;
}
```

- [ ] **Step 3: 在 cardclaw.ino 临时换上 SceneManager 测试**

完整替换 `cardclaw.ino` —— 这版替换掉 Task 5 的临时调试，直接 push DinoScene 验证 SceneManager 工作：

```cpp
// cardclaw — Task 7: SceneManager 验证 (push DinoScene 作为"root",虽然不是 HomeShell)
//
// 这一版只为测试 SceneManager;Task 10 才会把 HomeShellScene 装回栈底。

#include <M5Cardputer.h>
#include "src/core/Input.h"
#include "src/core/Storage.h"
#include "src/core/SceneManager.h"
#include "src/scenes/DinoScene.h"

static constexpr uint32_t STEP_MS = 16;

static M5Canvas     canvas(&M5Cardputer.Display);
static Input        input;
static Storage      storage;
static SceneManager manager;
static uint32_t     lastTick = 0;

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);
    canvas.createSprite(M5Cardputer.Display.width(),
                        M5Cardputer.Display.height());

    Serial.begin(115200);
    delay(300);
    Serial.println("=== cardclaw boot ===");

    storage.begin();
    input.begin();

    // 测试:把 DinoScene 当 root 压栈
    manager.pushRoot(new DinoScene());

    // 测试:再 push 一个 SnakeScene,看能不能 Esc 退回 Dino
    manager.push(SceneId::SNAKE);

    lastTick = millis();
}

void loop() {
    M5Cardputer.update();
    input.poll();

    InputEvent e;
    while (input.next(e)) {
        manager.dispatchInput(e);
    }

    uint32_t now = millis();
    while (now - lastTick >= STEP_MS) {
        manager.update(STEP_MS);
        lastTick += STEP_MS;
    }

    if (manager.dirty()) {
        manager.draw(canvas);
        canvas.pushSprite(0, 0);
    }
}
```

- [ ] **Step 4: 编译 + 烧录**

```bash
cd /Users/chen/Desktop/claude/cardclaw
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```
Expected: 通过。

- [ ] **Step 5: 验证 push / pop / Esc 全局拦截**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 5`

按键验证：

| 期望状态 | 操作 | 期望结果 |
|---|---|---|
| 开机 | — | 屏幕显示 **Snake**（在栈顶） |
| 弹 Snake 退回 Dino | 按反引号 `` ` ``（ESC） | 屏幕从 Snake 切到 **Dino** |
| 在 Dino 按 Esc | 再按反引号 | 屏幕**不变**（栈底，Esc 忽略）；串口无 error |

如果以上三种行为都正确，SceneManager 通过。

- [ ] **Step 6: 提交**

```bash
git add firmware/cardclaw/src/core/SceneManager.h firmware/cardclaw/src/core/SceneManager.cpp firmware/cardclaw/cardclaw.ino
git commit -m "feat: add SceneManager with stack, factory, and global Esc handling"
```

---

## Task 8: GameSelectPage + AIEntryPage

**Files:**
- Create: `firmware/cardclaw/src/pages/GameSelectPage.{h,cpp}`
- Create: `firmware/cardclaw/src/pages/AIEntryPage.{h,cpp}`

两个 page 都不是 Scene，是 HomeShellScene 内部持有的对象。约定两个方法：`onInput(const InputEvent&)` + `draw(M5Canvas&)`。

- [ ] **Step 1: 写 GameSelectPage.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/pages/GameSelectPage.h`：

```cpp
// GameSelectPage — HomeShellScene 的 Game 选择子 page。
// 不是 Scene;只暴露 onInput + draw 给宿主调用。
// 持有光标位置 (0=Dino, 1=Snake, 2=G2048),Enter 时通过 SceneManager push 对应 scene。

#pragma once
#include <stdint.h>

class M5Canvas;
struct InputEvent;
class SceneManager;

class GameSelectPage {
public:
    explicit GameSelectPage(SceneManager& manager);

    void draw(M5Canvas& canvas);
    void onInput(const InputEvent& e);

    bool dirty() const { return dirty_; }
    void markDirty()   { dirty_ = true; }
    void clearDirty()  { dirty_ = false; }

private:
    SceneManager& manager;
    int  cursor = 0;            // 0..2
    bool dirty_ = true;
};
```

- [ ] **Step 2: 写 GameSelectPage.cpp**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/pages/GameSelectPage.cpp`：

```cpp
#include "GameSelectPage.h"
#include "../core/Input.h"
#include "../core/SceneManager.h"
#include <M5GFX.h>

static const char* kItems[] = { "Dino", "Snake", "2048" };
static const SceneId kIds[] = { SceneId::DINO, SceneId::SNAKE, SceneId::G2048 };
static constexpr int kCount = 3;

GameSelectPage::GameSelectPage(SceneManager& m) : manager(m) {}

void GameSelectPage::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    // 顶部标题
    c.setTextColor(GREEN, BLACK);
    c.setTextSize(2);
    c.setCursor(8, 6);
    c.println("Game");
    c.drawLine(0, 26, 240, 26, 0x4208);   // 暗灰分割线

    // 列表
    c.setTextSize(2);
    for (int i = 0; i < kCount; i++) {
        int y = 36 + i * 22;
        if (i == cursor) {
            c.setTextColor(BLACK, GREEN);
            c.fillRect(0, y - 2, 240, 22, GREEN);
            c.setCursor(8, y);
            c.print("> ");
            c.println(kItems[i]);
            c.setTextColor(GREEN, BLACK);
        } else {
            c.setTextColor(WHITE, BLACK);
            c.setCursor(8, y);
            c.print("  ");
            c.println(kItems[i]);
        }
    }

    // 底栏提示
    c.setTextSize(1);
    c.setTextColor(0x7BEF, BLACK);
    c.setCursor(4, 120);
    c.print("Up/Dn select  Enter run  ->AI");

    clearDirty();
}

void GameSelectPage::onInput(const InputEvent& e) {
    switch (e.key) {
        case Key::UP:
            cursor = (cursor - 1 + kCount) % kCount;
            markDirty();
            break;
        case Key::DOWN:
            cursor = (cursor + 1) % kCount;
            markDirty();
            break;
        case Key::ENTER:
            manager.push(kIds[cursor]);
            break;
        default:
            break;
    }
}
```

- [ ] **Step 3: 写 AIEntryPage.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/pages/AIEntryPage.h`：

```cpp
// AIEntryPage — HomeShellScene 的 AI 入口子 page。
// 不是 Scene。Enter 时 push AIChatScene。

#pragma once

class M5Canvas;
struct InputEvent;
class SceneManager;

class AIEntryPage {
public:
    explicit AIEntryPage(SceneManager& manager);

    void draw(M5Canvas& canvas);
    void onInput(const InputEvent& e);

    bool dirty() const { return dirty_; }
    void markDirty()   { dirty_ = true; }
    void clearDirty()  { dirty_ = false; }

private:
    SceneManager& manager;
    bool dirty_ = true;
};
```

- [ ] **Step 4: 写 AIEntryPage.cpp**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/pages/AIEntryPage.cpp`：

```cpp
#include "AIEntryPage.h"
#include "../core/Input.h"
#include "../core/SceneManager.h"
#include <M5GFX.h>

AIEntryPage::AIEntryPage(SceneManager& m) : manager(m) {}

void AIEntryPage::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    // 顶部标题
    c.setTextColor(CYAN, BLACK);
    c.setTextSize(2);
    c.setCursor(8, 6);
    c.println("AI");
    c.drawLine(0, 26, 240, 26, 0x4208);

    // 中央卡片
    c.drawRoundRect(70, 45, 100, 50, 6, CYAN);
    c.setTextSize(2);
    c.setTextColor(CYAN, BLACK);
    c.setCursor(95, 58);
    c.println("AI");
    c.setTextSize(1);
    c.setTextColor(WHITE, BLACK);
    c.setCursor(82, 80);
    c.println("(stub)");

    // 底栏
    c.setTextSize(1);
    c.setTextColor(0x7BEF, BLACK);
    c.setCursor(4, 120);
    c.print("Enter open    <-Game");

    clearDirty();
}

void AIEntryPage::onInput(const InputEvent& e) {
    if (e.key == Key::ENTER) {
        manager.push(SceneId::AI_CHAT);
    }
}
```

- [ ] **Step 5: 编译验证（两个 page 还没被 ino 引用，只验语法）**

Run: `cd /Users/chen/Desktop/claude/cardclaw && arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
Expected: 编译通过。

- [ ] **Step 6: 提交**

```bash
git add firmware/cardclaw/src/pages/GameSelectPage.h firmware/cardclaw/src/pages/GameSelectPage.cpp firmware/cardclaw/src/pages/AIEntryPage.h firmware/cardclaw/src/pages/AIEntryPage.cpp
git commit -m "feat: add GameSelectPage and AIEntryPage"
```

---

## Task 9: HomeShellScene

**Files:**
- Create: `firmware/cardclaw/src/pages/HomeShell.h`
- Create: `firmware/cardclaw/src/pages/HomeShell.cpp`

HomeShellScene 是栈底永驻 Scene。它持有 GameSelectPage 和 AIEntryPage 两个子对象，处理 ←/→ 切换并写 NVS，其它键转发给当前 page。

- [ ] **Step 1: 写 HomeShell.h**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/pages/HomeShell.h`：

```cpp
// HomeShell.h — 定义 HomeShellScene 类
//
// Level 1 容器,栈底永驻。
// 持有 GameSelectPage 和 AIEntryPage,左右键切换并写 NVS。

#pragma once
#include "../core/Scene.h"
#include "GameSelectPage.h"
#include "AIEntryPage.h"

class SceneManager;
class Storage;

class HomeShellScene : public Scene {
public:
    HomeShellScene(SceneManager& manager, Storage& storage, int initialPage);

    void onEnter()  override;
    void onResume() override;
    void draw(M5Canvas& canvas) override;
    void onInput(const InputEvent& e) override;

private:
    SceneManager&    manager;
    Storage&         storage;
    GameSelectPage   gamePage;
    AIEntryPage      aiPage;
    int              currentPage;        // 0 = Game, 1 = AI

    void switchTo(int page);
};
```

- [ ] **Step 2: 写 HomeShell.cpp**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/src/pages/HomeShell.cpp`：

```cpp
#include "HomeShell.h"
#include "../core/Input.h"
#include "../core/Storage.h"
#include "../core/SceneManager.h"
#include <Arduino.h>

HomeShellScene::HomeShellScene(SceneManager& m, Storage& s, int initialPage)
    : manager(m),
      storage(s),
      gamePage(m),
      aiPage(m),
      currentPage(initialPage == 1 ? 1 : 0) {
}

void HomeShellScene::onEnter() {
    markDirty();
}

void HomeShellScene::onResume() {
    // 从游戏/AI scene pop 回来,强制重画当前 page
    if (currentPage == 0) gamePage.markDirty();
    else                  aiPage.markDirty();
    markDirty();
}

void HomeShellScene::draw(M5Canvas& canvas) {
    if (currentPage == 0) gamePage.draw(canvas);
    else                  aiPage.draw(canvas);
    clearDirty();
}

void HomeShellScene::switchTo(int page) {
    if (page == currentPage) return;
    currentPage = page;
    storage.setLastPage(page);
    Serial.printf("[home] switched to page %d, persisted\n", page);
    markDirty();
    if (page == 0) gamePage.markDirty();
    else           aiPage.markDirty();
}

void HomeShellScene::onInput(const InputEvent& e) {
    // 左右键切 page
    if (e.key == Key::LEFT) {
        switchTo(currentPage == 0 ? 1 : 0);    // 循环切
        return;
    }
    if (e.key == Key::RIGHT) {
        switchTo(currentPage == 0 ? 1 : 0);
        return;
    }
    // 其它键转发给当前 page
    if (currentPage == 0) {
        gamePage.onInput(e);
        if (gamePage.dirty()) markDirty();
    } else {
        aiPage.onInput(e);
        if (aiPage.dirty()) markDirty();
    }
}
```

- [ ] **Step 3: 编译验证**

Run: `cd /Users/chen/Desktop/claude/cardclaw && arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
Expected: 编译通过。HomeShell 还没被 ino 引用，只验语法。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/pages/HomeShell.h firmware/cardclaw/src/pages/HomeShell.cpp
git commit -m "feat: add HomeShellScene with left/right page switching"
```

---

## Task 10: cardclaw.ino 最终装配

**Files:**
- Modify: `firmware/cardclaw/cardclaw.ino`（彻底替换，移除前面所有临时调试）

把 Storage + Input + SceneManager + HomeShellScene 串起来，组成最终主循环。

- [ ] **Step 1: 完整替换 cardclaw.ino**

写入 `/Users/chen/Desktop/claude/cardclaw/firmware/cardclaw/cardclaw.ino`：

```cpp
// cardclaw — 应用骨架最终装配
//
// 主循环模式: 固定时间步 (STEP_MS = 16) + 双缓冲 canvas
// 启动流程: M5 init → Storage.begin → Input.begin → 读 last_page
//          → 构造 HomeShellScene → pushRoot
// 主循环: input.poll → 事件分发 → 固定步进 update → dirty 时 draw + pushSprite

#include <M5Cardputer.h>
#include "src/core/Input.h"
#include "src/core/Storage.h"
#include "src/core/SceneManager.h"
#include "src/pages/HomeShell.h"

static constexpr uint32_t STEP_MS = 16;       // ≈62.5 fps target

static M5Canvas     canvas(&M5Cardputer.Display);
static Input        input;
static Storage      storage;
static SceneManager manager;
static uint32_t     lastTick = 0;

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);
    canvas.createSprite(M5Cardputer.Display.width(),
                        M5Cardputer.Display.height());

    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== cardclaw boot ===");
    Serial.printf("display: %dx%d  step_ms: %u\n",
                  M5Cardputer.Display.width(),
                  M5Cardputer.Display.height(),
                  STEP_MS);

    storage.begin();
    input.begin();

    int lastPage = storage.getLastPage();
    Serial.printf("[home] starting at page %d\n", lastPage);

    manager.pushRoot(new HomeShellScene(manager, storage, lastPage));
    lastTick = millis();
}

void loop() {
    M5Cardputer.update();
    input.poll();

    InputEvent e;
    while (input.next(e)) {
        manager.dispatchInput(e);
    }

    uint32_t now = millis();
    while (now - lastTick >= STEP_MS) {
        manager.update(STEP_MS);
        lastTick += STEP_MS;
    }

    if (manager.dirty()) {
        manager.draw(canvas);
        canvas.pushSprite(0, 0);
    }
}
```

- [ ] **Step 2: 编译 + 烧录**

```bash
cd /Users/chen/Desktop/claude/cardclaw
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```
Expected: 编译通过，烧录通过。Sketch 大小预计 600k–700k bytes。

- [ ] **Step 3: 快速 smoke test**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 4`
Expected 串口含：
- `=== cardclaw boot ===`
- `display: 240x135  step_ms: 16`
- `[home] starting at page 0`（或 1 if NVS 已有值）
- 无 `[E]` 错误

Expected 屏幕：显示 Game 列表（光标在 Dino），底部提示 `Up/Dn select  Enter run  ->AI`

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/cardclaw.ino
git commit -m "feat: wire up HomeShell as root scene in main loop"
```

---

## Task 11: 全量验收 + README

**Files:**
- Create: `README.md`

按 spec §6 的 10 条验收标准全跑一遍。然后写顶层 README。

- [ ] **Step 1: 验收 1-2（编译 + 烧录）**

```bash
cd /Users/chen/Desktop/claude/cardclaw
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```
Expected: 0 error，烧录 Hash verified。

- [ ] **Step 2: 验收 3（首次开机 = Game 屏，光标在 Dino）**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 3`

如果 NVS 已经被 Task 5 验证写过 0 或 1，先把它清掉测真实首次：

```cpp
// 不需要清,只验证当前是 Game 屏。若 NVS=1 (上次在 AI),先按 → 切到 Game,再 reset 验证。
```

Expected 屏幕：`Game` 标题 + 三个游戏列表，光标高亮 `> Dino`

- [ ] **Step 3: 验收 4（←/→ 切换）**

按 Fn+`/`（→）切到 AI 屏。
Expected 屏幕：`AI` 标题 + 中央 `AI (stub)` 卡片。
Expected 串口：`[home] switched to page 1, persisted`

按 Fn+`,`（←）切回 Game 屏。
Expected 串口：`[home] switched to page 0, persisted`

- [ ] **Step 4: 验收 5（进 Dino stub → Esc 返回 → 光标保留）**

在 Game 屏，按 Enter（光标当前在 Dino）。
Expected 屏幕：全屏 `Dino` 大字 + `stub - real game later` + `ESC to back`

按 ESC（反引号 `` ` ``）。
Expected 屏幕：回到 Game 列表，光标仍在 Dino。

- [ ] **Step 5: 验收 6（Snake / 2048 都能进出）**

按 Fn+`.`（↓）移到 Snake → Enter → 屏幕 `Snake` → Esc → 回 Game。
再按 ↓ 移到 2048 → Enter → 屏幕 `2048` → Esc → 回 Game。

每次回到 Game 屏，光标位置都应该保留在刚才那个游戏上。

- [ ] **Step 6: 验收 7（进 AI stub）**

按 → 切到 AI 屏 → Enter。
Expected 屏幕：全屏 `AI Chat` 大字 + `coming soon...` + `ESC to back`

Esc 返回 AI 入口屏。

- [ ] **Step 7: 验收 8（NVS 记忆）**

按 → 切到 AI 屏（确认串口有 `persisted`）。
不要碰别的键，**直接按 Cardputer 板侧的 RESET 按钮**或拔插 USB。
然后：

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 3`
Expected 串口：`[home] starting at page 1`
Expected 屏幕：直接显示 AI 入口屏。

按 ← 切回 Game，再 RESET，验证开机直接到 Game 屏。

- [ ] **Step 8: 验收 9（串口干净）**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 6`
检查输出无：
- `[E]` 字样
- `Guru Meditation Error`
- `Backtrace:`
- `panic'd`

只应有 `[storage]` `[home]` 等正常 info 日志。

- [ ] **Step 9: 验收 10（拔 SD 卡不影响）**

从 Cardputer 取出 SD 卡（push 一下弹出）。RESET 设备。

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 4`
Expected: 正常进入应用，能切 page 能进 stub。

完事把 SD 卡插回去（push 到 click）。

- [ ] **Step 10: 写 README.md**

写入 `/Users/chen/Desktop/claude/cardclaw/README.md`：

````markdown
# cardclaw

M5Cardputer (ESP32-S3) 应用骨架。Game 模式 + AI 模式可切换;游戏和 AI 真实现走后续 spec。

## 状态

- 骨架已 ship: `firmware/cardclaw/` 含 HomeShell + 4 个 stub scene
- 链路自检: `firmware/hello/` (屏幕/键盘/串口/SD 卡测试)
- 真游戏 / 真 AI: 在 `docs/superpowers/specs/` 单独 spec 后做

## 编译 / 烧录 / 调试 (从 repo root 跑)

```bash
# 编译
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw

# 烧录
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw

# 抓串口 (带 DTR/RTS reset)
./.venv/bin/python tools/serial_capture.py --reset --seconds 5
```

## 操作约定

| 键 | Home (Level 1) | 游戏内 (Level 2) |
|---|---|---|
| Fn + `,` / `/` | 切 Game ⇄ AI | 各游戏自己用 |
| Fn + `;` / `.` | Game 屏选游戏 | 各游戏自己用 |
| Enter | 进入选中项 | 各游戏自己用 |
| `` ` `` (ESC) | 不响应 | 退回 Home |

## 仓库结构

```
firmware/
  hello/        链路自检 (不动)
  cardclaw/     骨架本体
    cardclaw.ino
    src/core/   Scene/Input/Storage/SceneManager
    src/pages/  HomeShell + GameSelectPage + AIEntryPage
    src/scenes/ 4 个 stub scene
tools/          serial_capture.py
.venv/          pyserial 环境
docs/superpowers/specs/ 设计文档
docs/superpowers/plans/ 实施计划
```

## 后续

按 spec §7 列出的扩展点,各自走单独 plan:
- 真做 Dino / Snake / 2048 → 改对应 scene.cpp
- 真做 AI Chat → AIChatScene.cpp + 新增 llm/ + net/
- 接 OpenClaw → 新 scene + 挂菜单
````

- [ ] **Step 11: 最终提交**

```bash
cd /Users/chen/Desktop/claude/cardclaw
git add README.md
git commit -m "docs: add top-level README"
git log --oneline
```

Expected: 至少 11 个 commit（Task 0–11），最新的是 README。

---

## Self-Review

本计划的 self-check（spec coverage / placeholder scan / type consistency）已在 plan 写作过程中做了一次，结果：

### Spec coverage（spec §1–§8 全覆盖）

| Spec 章节 | 由哪个 Task 实现 |
|---|---|
| §1 目标与范围 | 全 plan |
| §2.1 屏幕层级 | Task 7 (SceneManager 栈) + Task 9 (HomeShell) |
| §2.2 键位契约 | Task 4 (Input) + Task 7 (Esc 全局拦截) |
| §2.3 开机行为 | Task 10 (setup 读 NVS 后构造 HomeShell) |
| §3.1 主循环 | Task 10 |
| §3.2 Scene 契约 | Task 3 |
| §3.3 SceneManager | Task 7 |
| §3.4 HomeShell | Task 9 |
| §3.5 NVS 持久化 | Task 5 + Task 9 (`storage.setLastPage`) |
| §3.6 Input 抽象 | Task 4 |
| §4 文件清单 | 全 plan,按 task 顺序创建 |
| §5 错误处理 | Task 5 (storage 越界) + Task 7 (push null/oom + Esc 栈底) |
| §6 验收标准 | Task 11 (10 条逐一对照) |
| §7 后续扩展点 | README (Task 11) + 不在 plan 范围 |
| §8 风险与未决 | Esc 键映射在 Task 4 Step 6 验证;其它项延后 |

### Placeholder scan 通过

无 TBD / TODO / "fill in details"。每个 code step 都有完整代码块。每个验证 step 都有具体命令和期望输出。

### Type consistency 检查通过

- `Scene` 基类 / `Scene*` 指针:Task 3、6、7、9、10 用法一致
- `SceneId` 枚举值 (HOME_SHELL/DINO/SNAKE/G2048/AI_CHAT):Task 7、8 一致
- `InputEvent { Key, char, mods }`:Task 4 定义,Task 7、8、9 消费,字段名一致
- `Key` 枚举:LEFT/RIGHT/UP/DOWN/ENTER/ESC/DEL/CHAR/OTHER/NONE 全 plan 一致
- `SceneManager::push(SceneId)` / `pushRoot(Scene*)` / `pop()` / `dispatchInput(InputEvent)`:Task 7 定义,Task 8、9、10 调用一致
- `Storage::getLastPage()` / `setLastPage(int)`:Task 5 定义,Task 9、10 调用一致
- `HomeShellScene(SceneManager&, Storage&, int)`:Task 9 定义,Task 10 调用一致

文件路径在 plan 中始终用绝对路径或 repo-root 相对路径,无歧义。
