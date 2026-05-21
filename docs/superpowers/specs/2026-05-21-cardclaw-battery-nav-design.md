# Cardclaw 电量图标 + 免-Fn 方向键设计

- **日期**：2026-05-21
- **目标**：两处使用体验改进 —— (1) 屏幕右上角常驻一个电量图标，所有页面可见；(2) 非文本输入场景下方向键免 Fn，直接按 `; . , /` 即可上下左右导航。
- **前置**：cardclaw 骨架 + Claude Desktop Buddy 集成均已 ship。本设计在其上做小幅扩展。
- **相关 spec**：[骨架](2026-05-20-cardclaw-skeleton-design.md) · [Buddy](2026-05-21-cardclaw-buddy-design.md)

## 1. 目标与范围

### 1.1 要做的

1. 新增 `BatteryWidget` 组件，在主循环里**全局叠加**到每个 scene 之上 —— 屏幕右上角常驻电量图标（纯图标样式：电池外框 + 填充条，按电量变色）。
2. `Scene` 增加 `wantsTextInput()` 标记，`Input` 增加「免-Fn 方向键」开关，主循环按栈顶 scene 自动切换：导航场景下 `; . , /` 单按即方向键，文本输入场景下保持字符语义。

### 1.2 不做的

- 不在电量图标上显示百分比数字（用户已选「只显示图标」样式）。
- 不显示电压 / 电流 / 剩余时间（`BuddyProtocol::sendStatus()` 已上报这些给桌面端，设备屏幕只要一个图标）。
- 不做时钟、BLE 状态等其它常驻指示 —— 右上角本次只放电量。后续若要扩展再单独设计。
- 不改 AIChat 的 stub 实现（它只是被标记为文本输入场景，真实现是另一条线）。

## 2. 改动 1 — 电量图标（右上角常驻）

### 2.1 为什么做成全局叠加

可选做法是让每个 scene 在自己的 `draw()` 里画电量。但那要改 7 个 scene、容易画得不一致、且新增 scene 容易漏。本设计采用**主循环全局叠加**：scene 画完后，把电量图标叠在 canvas 最上层再 `pushSprite`。所有页面（含将来新增的）自动带电量图标，**不用改任何现有 scene 的 `draw()`**。

### 2.2 BatteryWidget 组件

新增 `firmware/cardclaw/src/core/BatteryWidget.h/.cpp`，自包含，读 `M5.Power`（与现有 `BuddyProtocol::sendStatus()` 同一套 API）：

| 方法 | 行为 |
|---|---|
| `bool poll()` | 每帧调用。内部节流：约每 2.5 秒才真正读一次 `M5.Power`（避免每帧走 I2C），首次调用立即读。当「将渲染出来的图标」相比当前屏上的发生变化（填充档位或充电状态变了）时返回 `true`。 |
| `void draw(M5Canvas& c)` | 在固定区域先 `fillRect(...BLACK)` 清背景，再画电池外框 + 填充条。 |

- 电量来源 `M5.Power.getBatteryLevel()`（0–100）；充电状态 `M5.Power.isCharging() == m5::Power_Class::is_charging`。
- `getBatteryLevel()` 返回值 clamp 到 `[0,100]`；若为负（读不到）按「未知」处理 —— 只画灰色空外框。
- 颜色：充电中 → 青色；否则按电量 `>60%` 绿、`20–60%` 黄、`<20%` 红。充电时在外框内叠一个小闪电符号。
- 填充条宽度按电量比例。`poll()` 用「填充像素宽 + 充电状态」判断是否需要重画，因此 ±1% 的电量噪声不会触发重画。

### 2.3 屏幕布局

图标占右上角约 `x=212..238, y=2..13`（约 26×12px）。当前所有 scene 的标题都在左上角，右上角是空的：

- `GameSelectPage` / `AISelectPage`：标题 `(8,6)`，右上角空。
- `BuddyScene`：`"connected"` 文字从 `x=150` 起、约 54px 宽，到 `x≈204` 结束；`"[sec]"` 在 `x=150`。图标从 `x=212` 起 —— **不冲突**。

结论：**不动任何现有 scene 的绘制代码**。

### 2.4 主循环改动

`cardclaw.ino` 的 `loop()` 绘制段改为：

```cpp
bool sceneDirty = manager.dirty();
bool battDirty  = battery.poll();
if (sceneDirty) manager.draw(canvas);
if (sceneDirty || battDirty) {
    battery.draw(canvas);          // 叠在 scene 之上
    canvas.pushSprite(0, 0);
}
```

`canvas` 是启动时一次性 `createSprite` 的常驻 sprite，帧间保留像素。因此电量单独变化（scene 未 dirty）时，**不重画整屏**，只在已有画面上补画图标那一小块；scene 重画时（各 scene `draw()` 都 `fillScreen(BLACK)`）图标随后再叠上去。`BatteryWidget::draw()` 每次先填黑自己的包围盒，避免独立重画时残影。

## 3. 改动 2 — 免-Fn 方向键

### 3.1 现状

`Input::poll()` 当前只在按住 Fn 时把 `; . , /` 翻译成 `UP/DOWN/LEFT/RIGHT`，单按是字符。导航菜单时每次都要 Fn 组合，不便。

### 3.2 设计

给场景加一个「是否需要文本输入」标记，主循环据此切换 `Input` 的方向键模式：

- **`Scene`** 新增虚函数 `virtual bool wantsTextInput() const { return false; }`。默认 `false` = 导航场景。
- **`AIChatScene`** override 成 `return true;` —— 它将来要打字，需要 `; . , /` 保持字符语义。其余所有 scene 用默认值。
- **`Input`** 新增成员 `bool bareArrows_ = true;` 和 `void setBareArrows(bool b)`。`poll()` 里方向键判断从 `if (fn)` 改为 `if (fn || bareArrows_)`：

  | 模式 | `;` 单按 | `Fn+;` |
  |---|---|---|
  | 导航场景（`bareArrows_=true`） | `UP` | `UP` |
  | 文本输入场景（`bareArrows_=false`） | 字符 `;` | `UP` |

  `Fn+方向` 始终有效（键帽上印的就是箭头，保留零成本）。

- **`SceneManager`** 新增 `bool topWantsTextInput() const`，返回栈顶 scene 的 `wantsTextInput()`（栈空时返回 `false`）。
- **`cardclaw.ino`** 在 `input.poll()` 之前每帧调 `input.setBareArrows(!manager.topWantsTextInput())` —— 自动跟随栈顶 scene 切换，push/pop AIChat 时无需特殊处理。

### 3.3 兼容性

现有 scene 没有一个把 `; . , /` 当字符用：菜单只用 `Up/Down/Enter`，`HomeShell` 用 `Left/Right`，`BuddyScene` 用 `y`/`n`/`Enter`。因此全局开启免-Fn 方向键不与任何现有键位冲突。屏上提示文字（`"Up/Dn select"` 等）也无需改。

## 4. 文件清单

**新增**：

| 文件 | 职责 |
|---|---|
| `src/core/BatteryWidget.h` | 电量图标组件接口 |
| `src/core/BatteryWidget.cpp` | 节流读 `M5.Power` + 右上角绘制 |

**改动**：

| 文件 | 改动 |
|---|---|
| `cardclaw.ino` | 实例化 `BatteryWidget`；`loop()` 绘制段改为全局叠加；`input.poll()` 前加 `setBareArrows(...)` |
| `src/core/Input.h` | 加 `bareArrows_` 成员 + `setBareArrows(bool)` 声明 |
| `src/core/Input.cpp` | 方向键判断 `if (fn)` → `if (fn || bareArrows_)`；头注释更新 |
| `src/core/Scene.h` | 加 `virtual bool wantsTextInput() const { return false; }` |
| `src/core/SceneManager.h` | 加 `bool topWantsTextInput() const` 声明 |
| `src/core/SceneManager.cpp` | 实现 `topWantsTextInput()` |
| `src/scenes/AIChatScene.h` | override `wantsTextInput()` 返回 `true` |

共 2 新增 + 7 改动，改动均小。

## 5. 错误处理与边界

| 场景 | 处理 |
|---|---|
| `getBatteryLevel()` 返回负值 / 读不到 | clamp；按「未知」画灰色空外框，不崩 |
| `poll()` 首次调用 | 立即读一次电量（不等节流窗口），保证首帧图标正确 |
| 电量 ±1% 抖动 | `poll()` 以「填充像素宽」为准比较，像素没变不重画 |
| 栈为空时查 `topWantsTextInput()` | 返回 `false`（默认导航模式） |
| AIChat 仍是 stub | 仅打 `wantsTextInput=true` 标记，stub 不处理输入，行为无变化；真实现后自动生效 |

## 6. 验收标准

1. **编译**：`arduino-cli compile` 0 error。
2. **烧录**：`arduino-cli upload` 成功。
3. **图标常驻**：Game 选择页、AI 选择页、BuddyScene 各状态，右上角都显示电量图标。
4. **电量反映**：图标填充宽度 / 颜色与设备实际电量一致。
5. **充电指示**：插上 USB → 约 3 秒内图标变青色 + 闪电；拔掉 → 恢复按电量配色。
6. **免-Fn 导航**：Game/AI 选择页里不按 Fn，直接按 `;`/`.` 移动光标、`,`/`/` 切换 Game/AI 页；`Fn+方向` 仍有效。
7. **Buddy 不受影响**：BuddyScene 里 `y`/`n` 批准/拒绝仍正常，方向键不干扰。
8. **回归**：骨架导航、NVS 记忆上次 page、Buddy 全流程均仍正常。
9. **串口干净**：boot 到稳定运行无 `[E]` / panic / backtrace。

## 7. 风险与未决

| 风险 | 缓解 |
|---|---|
| Cardputer 电量读数准确度 | Cardputer 内置电池，`M5.Power.getBatteryLevel()` 可用（`BuddyProtocol` 已在用）；图标只需粗档位，精度足够 |
| 单独重画图标依赖 canvas 是常驻 sprite | `canvas` 启动时一次性 `createSprite`，从不重建，帧间保留像素 —— 假设成立；`draw()` 先填黑包围盒防残影 |
| 充电小闪电符号在 20×10px 内偏小 | 用 `fillTriangle` 画简化锯齿；若实施时观感差，退化为「充电=纯青色填充」即可 |
| 将来全屏游戏可能不想要角落图标 | 本次范围所有 scene 都显示；若某 scene 要隐藏，后续可给 `Scene` 加 `wantsBatteryWidget()` 类似标记，不在本次范围 |
