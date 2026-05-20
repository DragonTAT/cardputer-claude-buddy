# Cardclaw 应用骨架设计

- **日期**：2026-05-20
- **目标硬件**：M5Stack Cardputer（ESP32-S3，240×135 ST7789 屏，56 键矩阵键盘，microSD，8MB PSRAM）
- **工具链**：arduino-cli 1.4.1 + `m5stack:esp32` core 3.3.7 + M5Cardputer 1.1.1（已在本地验证）
- **基线**：`firmware/hello/hello.ino` 已验证编译/烧录/串口/屏幕/键盘/SD 卡全部打通

## 1. 目标与范围

### 1.1 要做的

建一个**多模式应用骨架**，让 Cardputer 开机后可以在两个顶层模式间切换：

- **Game 模式**：列出可选游戏，选中后进入具体游戏。本次骨架包含三个游戏的 **stub**（Chrome Dino、Snake、2048）。真实现留给后续 plan。
- **AI 模式**：一个"AI 入口"页，按 Enter 进入 stub 对话页。真实现（WiFi、API 客户端）留给后续 plan。

骨架要满足：

1. **结构清晰**：场景切换、输入、渲染、持久化各有单一职责的模块。
2. **按需加载**：游戏 / AI 的实例只在用户进入时才分配，退出立即释放。
3. **预留扩展点**：后期接 OpenClaw、真 LLM 客户端时，只新增文件，不动现有骨架。
4. **跨设备状态**：记住上次退出在哪个顶层 page，下次开机回到那一页。

### 1.2 不做的

- 不实现任何游戏的真实玩法（仅 stub 占位）
- 不实现 AI 对话的网络/API 调用（stub 显示 "coming soon"）
- 不接 OpenClaw（推迟到独立 plan）
- 不做 WiFi 配置（推迟到 AI 真实现阶段）
- 不做单元测试框架（ESP32 上不实用；用"编译过 + 烧录通 + 导航通"作为骨架验收）
- 不做声音 / 蜂鸣器
- 不做 IMU / IR / 红外
- 不持久化游戏存档（各游戏自己后期决定）

## 2. 用户视角的导航

### 2.1 屏幕层级

只有两层：

```
Level 1  ─────  Home Shell（栈底，永不退出）
                 ├─ Page 0  Game Select   ←→   Page 1  AI Entry
                 │  (列表)                      (入口卡)
                 │   ↑↓ 选游戏                   Enter 进
                 │   Enter 进游戏
                 │
Level 2  ─────  具体 Scene（push 进栈，Esc pop）
                 ├─ DinoScene / SnakeScene / Game2048Scene
                 └─ AIChatScene
```

### 2.2 键位契约

| 键 | Level 1 | Level 2 |
|---|---|---|
| `←` `→` | 切 Game ⇄ AI；每次切换写 NVS | 由具体 scene 决定（Snake、2048 用，Dino 不用） |
| `↑` `↓` | Game 屏选游戏；AI 屏忽略 | 由具体 scene 决定 |
| `Enter` | Game：进选中游戏；AI：进 AIChat | 由具体 scene 决定 |
| `Esc` | 忽略（已在最顶层） | **退回 Level 1 的对应 page**（Esc 始终是"退一层"，不可被 scene 抢走） |

### 2.3 开机行为

```
boot → M5.begin → Storage.begin (NVS) → 读 last_page (默认 0)
     → 创建 HomeShell(初始 page = last_page)
     → 进入主循环
```

首次开机 NVS 没有值，默认进入 Game Select 屏。

## 3. 设计决策

### 3.1 主循环：固定时间步 + 双缓冲

```cpp
void loop() {
    M5Cardputer.update();
    input.poll();
    while (auto evt = input.next()) manager.dispatchInput(evt);

    uint32_t now = millis();
    while (now - lastTick >= STEP_MS) {     // STEP_MS = 16  (~60fps target)
        manager.update(STEP_MS);
        lastTick += STEP_MS;
    }
    if (manager.dirty()) {
        manager.draw(canvas);
        canvas.pushSprite(0, 0);            // 双缓冲 push 防撕裂闪烁
    }
}
```

**理由**：三个游戏中 Chrome Dino 是实时游戏（重力 / 滚动），需要恒定时间步；Snake 和 2048 在 `update` 里看 `accumulated time` 做定时步进或纯响应输入即可。固定时间步 + 双缓冲覆盖所有三种循环模式，scene 之间契约统一。事件驱动模式会让 Dino 写一个旁路定时器，破坏对称。

### 3.2 Scene 契约

```cpp
class Scene {
public:
    virtual ~Scene() = default;
    virtual void onEnter() {}                          // push 后第一次激活
    virtual void onExit() {}                           // pop 前最后一次调用
    virtual void onResume() {}                         // 上层 scene pop 后回到自己
    virtual void update(uint32_t dt_ms) {}             // 固定时间步前进
    virtual void draw(M5Canvas& canvas) = 0;           // 仅 dirty 时被调用
    virtual void onInput(const InputEvent& e) {}       // 单个键事件
    bool dirty() const { return dirty_; }
    void markDirty() { dirty_ = true; }
    void clearDirty() { dirty_ = false; }
protected:
    bool dirty_ = true;
};
```

每个 scene 自己管自己的 dirty 标记。`draw` 只在 dirty 时调用，省 CPU；`update` 每个 step 都调用。

### 3.3 SceneManager：栈 + 工厂

- 持有 `std::vector<Scene*>` 作为栈
- `push(SceneId)` 通过 switch 工厂 new 出对应 scene，加锁 onEnter
- `pop()` 调 onExit、delete、调下一栈顶的 onResume
- 仅栈顶 scene 收到 update/draw/input
- HomeShellScene 是栈底，永不 pop

```cpp
enum class SceneId { HOME_SHELL, DINO, SNAKE, G2048, AI_CHAT };
```

### 3.4 HomeShell：Level 1 双 page 容器

HomeShell 本身是 Scene 派生，但内部持有两个 page 对象（不是 scene），左右切换不走 scene 栈：

```cpp
class HomeShellScene : public Scene {
    GameSelectPage gamePage;
    AIEntryPage    aiPage;
    int currentPage;       // 0 或 1
    Storage& storage;

    void onInput(const InputEvent& e) override {
        if (e.key == KEY_LEFT || e.key == KEY_RIGHT) {
            currentPage ^= 1;
            storage.setLastPage(currentPage);
            markDirty();
            return;
        }
        if (currentPage == 0) gamePage.onInput(e);
        else                  aiPage.onInput(e);
    }
    void draw(M5Canvas& c) override {
        if (currentPage == 0) gamePage.draw(c);
        else                  aiPage.draw(c);
    }
};
```

两个 page 都是普通对象，开机就常驻内存（很小，几百字节）。

### 3.5 持久化：NVS（不用 SD 卡）

`last_page` 用 ESP32 内置 `Preferences`（NVS）：

- 无 SD 卡也能工作
- 写入有 wear-leveling
- 一行调用：`prefs.putInt("last_page", n)`

SD 卡留给后期大的东西（AI 对话历史、游戏存档），骨架不依赖 SD。SD 未挂载时骨架仍能完整跑。

### 3.6 输入抽象

`Input` 把 `M5Cardputer.Keyboard` 的 raw 状态翻译成离散事件，避免每个 scene 都直接读硬件：

```cpp
enum class Key { LEFT, RIGHT, UP, DOWN, ENTER, ESC, CHAR, DEL, FN, OTHER };
struct InputEvent {
    Key  key;
    char ch;            // key == CHAR 时有效
    uint8_t mods;       // 位掩码：Shift / Fn / Ctrl
};
```

`Input.poll()` 内部去抖、合并重复，`Input.next()` 弹出一个事件。Scene 拿到的是干净的事件流。

## 4. 文件清单

### 4.1 仓库布局

```
cardclaw/
├── firmware/
│   ├── hello/                       基线自检（保留不动）
│   │   └── hello.ino
│   └── cardclaw/                    本骨架的 sketch
│       ├── cardclaw.ino             setup/loop 引导
│       └── src/
│           ├── core/
│           │   ├── Scene.h
│           │   ├── SceneManager.{h,cpp}
│           │   ├── Input.{h,cpp}
│           │   └── Storage.{h,cpp}
│           ├── pages/
│           │   ├── HomeShell.{h,cpp}
│           │   ├── GameSelectPage.{h,cpp}
│           │   └── AIEntryPage.{h,cpp}
│           └── scenes/
│               ├── DinoScene.{h,cpp}
│               ├── SnakeScene.{h,cpp}
│               ├── Game2048Scene.{h,cpp}
│               └── AIChatScene.{h,cpp}
├── tools/serial_capture.py          已有
├── .venv/                           已有
├── docs/superpowers/specs/          本文件所在目录
└── README.md                        顶层导引（编译/烧录/调试命令）
```

### 4.2 每个文件的职责

| 路径 | 职责 |
|---|---|
| `cardclaw.ino` | `setup()`：初始化 M5Cardputer / canvas / Storage / Input / SceneManager；push HomeShellScene。`loop()`：input poll → 事件分发 → 固定时间步 update → dirty 时 draw + pushSprite |
| `src/core/Scene.h` | 抽象基类（见 3.2） |
| `src/core/SceneManager.{h,cpp}` | 栈结构 + 工厂 + 事件分发 + dirty 聚合 |
| `src/core/Input.{h,cpp}` | M5Cardputer.Keyboard → InputEvent 翻译；维护按键队列；去抖 |
| `src/core/Storage.{h,cpp}` | `Preferences` 薄包装。当前 API：`begin()`, `getLastPage()`, `setLastPage(int)`. 后期加 `getX/setX` |
| `src/pages/HomeShell.{h,cpp}` | Level 1 容器 scene。持有两个 page，处理 ←/→ + 调 Storage |
| `src/pages/GameSelectPage.{h,cpp}` | 显示游戏列表，处理 ↑↓ 移动光标，Enter 时 `manager.push(对应 SceneId)` |
| `src/pages/AIEntryPage.{h,cpp}` | 显示入口卡，Enter 时 `manager.push(AI_CHAT)` |
| `src/scenes/DinoScene.{h,cpp}` | **Stub**：屏幕画 `Dino — stub`；Esc 触发 pop 由 SceneManager 统一处理 |
| `src/scenes/SnakeScene.{h,cpp}` | **Stub**：屏幕画 `Snake — stub` |
| `src/scenes/Game2048Scene.{h,cpp}` | **Stub**：屏幕画 `2048 — stub` |
| `src/scenes/AIChatScene.{h,cpp}` | **Stub**：屏幕画 `AI Chat — coming soon` |

### 4.3 估算

总代码量约 600–800 行 C++（含头文件 + 注释 + 空行）。每个 stub 文件 ~20 行。

## 5. 错误处理约定

| 场景 | 处理 |
|---|---|
| NVS 读 `last_page` 失败 / 未初始化 | 默认 0（Game 屏），下次切换自动写入；Serial 打印一行 `[storage] init default` |
| SD 卡未挂载 | 骨架不依赖 SD，正常跑；GameSelectPage 底部状态行显示 `SD: -`（有卡时显示 `SD: SDHC 30GB`） |
| `SceneManager::push` 时 new 返回 nullptr（OOM） | Serial 打印 `[manager] push failed: OOM (id=X)`；scene 不切换；停留在原 page |
| 未知 InputEvent 或不该出现的键 | 默默丢弃，不传递给 scene |
| Esc 在 HomeShellScene（栈底） | 忽略，不 pop（pop 栈底会导致空栈崩溃） |
| Scene 内部异常（assert/panic） | 由 ESP-IDF panic handler 处理，串口打印 backtrace。骨架不做 try/catch（ESP32 默认 -fno-exceptions） |

## 6. 验收标准

骨架完工的条件是以下全部通过：

1. **编译**：`arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer .` 返回 0 错误。
2. **烧录**：`arduino-cli upload` 成功，设备自动重启进入应用。
3. **首次开机**：屏幕显示 Game 选择页，光标在 Dino。
4. **左右切换**：按 → 切到 AI 入口页，按 ← 切回 Game。
5. **进游戏 stub**：在 Game 屏 Enter → 屏幕全屏 `Dino — stub` + 提示 Esc 返回；按 Esc 回到 Game 屏，光标位置保留。
6. **三个游戏 stub 都能进出**：Snake / 2048 同上。
7. **进 AI stub**：在 AI 屏 Enter → 屏幕全屏 `AI Chat — coming soon`；Esc 返回。
8. **NVS 记忆**：在 AI 屏 → 关电 → 重开 → 进入 AI 屏（不是 Game）。
9. **串口干净**：开机到稳定 5 秒内无 `[E]` 错误日志，无 panic / backtrace。
10. **SD 卡可选**：拔掉 SD 卡，重启，应用仍能正常进入 + 切 page + 进 stub。

## 7. 后续扩展点（不在本骨架范围）

每条都标注未来 plan 该改/加哪些文件，证明骨架不会被未来需求重写：

| 扩展 | 改/加 |
|---|---|
| 真做 Dino | 改 `src/scenes/DinoScene.cpp`，不动其它文件 |
| 真做 Snake / 2048 | 同上 |
| 真做 AI 对话 | 改 `AIChatScene.cpp` + 新增 `src/llm/ClaudeClient.{h,cpp}` + 新增 `src/net/WifiSetup.{h,cpp}` |
| 接 OpenClaw | 新增 `src/scenes/OpenClawScene.{h,cpp}` + 把它加进 GameSelectPage 列表或开第三个 Level 1 page |
| 游戏存档 | 各 scene 自己用 `Storage` 加 key，或开始读写 SD 卡的 `saves/*.json` |
| 音频 | 在 SceneManager 加全局 `Audio` 服务；游戏调它 |
| WiFi 配置 | 新增 `src/pages/SettingsPage.h` 或挂在 AI 入口"长按设置"上 |

## 8. 风险与未决

| 项 | 说明 |
|---|---|
| Esc 退出 stub 用什么键源 | M5Cardputer 键盘的 Esc 键码需在 Input 实现阶段确认；如果没有专门的 Esc，用 \` (反引号，键盘左上角)作为 Esc 等效。这个在写 Input.cpp 时验证 |
| HomeShell 的 ←/→ 在 AIChat 真实现后会跟输入冲突 | 已记录，留给 AI 实施 plan 决定（方案 a：进输入态接管所有键；方案 b：Fn+←/→ 切屏）。骨架阶段 stub 不接受输入，问题不暴露 |
| 三个游戏 stub 是否都要画一个完整的 sprite | 不需要。每个 stub 画 1 行字 + 1 行提示即可。视觉差异由 scene 名字提供 |
| double buffer 内存 | M5Canvas 创建 240×135×16bit = ~64KB。ESP32-S3 8MB PSRAM 充裕。如果后期发现 PSRAM 紧张再降到 8bit |
