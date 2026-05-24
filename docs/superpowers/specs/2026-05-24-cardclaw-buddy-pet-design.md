# Cardclaw Buddy 桌宠扩展设计 (V2)

- **日期**:2026-05-24
- **目标**:在已 ship 的 Buddy V1 基础上,移植 Anthropic 官方 `buddy.{h,cpp}` + 18 个 ASCII 桌宠物种 + `stats.h` 全套等级/心情/能量系统,让 cardclaw 的 BuddyScene 显示动起来的桌宠,跟 Claude Desktop Buddy 行为一致。
- **前置**:Buddy V1 已 ship(git head `d0415a5` 时已合入 3b3f05a/2eaa955/feec4ed)。本设计在 V1 之上扩展,不动 BleBridge,只扩 BuddyState/BuddyProtocol/BuddyScene。
- **V1 spec**:[2026-05-21-cardclaw-buddy-design.md](2026-05-21-cardclaw-buddy-design.md)
- **官方源**:[`anthropics/claude-desktop-buddy`](https://github.com/anthropics/claude-desktop-buddy) `src/buddy.{h,cpp}` `src/buddy_common.h` `src/buddies/*.cpp` × 18 `src/stats.h`

## 1. 背景:官方桌宠架构

官方固件跑在 M5StickC Plus(135×240 portrait + IMU + AXP192 + 2 按钮)。桌宠是 ASCII 动画字符画,通过 TFT_eSPI 渲染到 sprite,每 200ms(5fps) 推进一帧。

### 1.1 物种登记表

`src/buddy.cpp` 维护 `SPECIES_TABLE[18]`,顺序固定:

```
capybara duck goose blob cat dragon octopus owl penguin turtle
snail ghost axolotl cactus robot rabbit mushroom chonk
```

每个物种 `src/buddies/<name>.cpp` ≈ 11KB,暴露 `Species` 结构体:`{ name, bodyColor, states[7] }`,其中 `states[]` 是 7 个 `void(uint32_t tick)` 函数指针,对应 7 种 persona。

### 1.2 PersonaState

```cpp
enum PersonaState { P_SLEEP, P_IDLE, P_BUSY, P_ATTENTION, P_CELEBRATE, P_DIZZY, P_HEART };
```

官方 `derive(state)`:

```
!connected           → IDLE
sessionsWaiting > 0  → ATTENTION
recentlyCompleted    → CELEBRATE
sessionsRunning ≥ 3  → BUSY
否则                  → IDLE
```

One-shot 覆盖(高优先级,持续指定时长):

- `approve 5s 内` → `HEART` 2s
- `shake`(IMU 检测)→ `DIZZY` 2s
- `level up`(跨 50K token 整数倍)→ `CELEBRATE` 5s
- `face-down`(IMU 检测)→ `SLEEP` 持续到翻回

### 1.3 Display Mode + 菜单系统

官方 `DisplayMode { DISP_NORMAL, DISP_PET, DISP_INFO }`,BtnA 短按循环。BtnB 在 PET/INFO 翻页,在 NORMAL 滚 transcript。

- **NORMAL**:上半幅 pet 动画,下半幅 HUD(prompt/transcript/msg)
- **PET**:pet + 2 页(stats / how-to)
- **INFO**:6 页(ABOUT / BUTTONS / CLAUDE / DEVICE / BLUETOOTH / CREDITS)

长按 BtnA 开菜单:settings(brightness/sound/bt/wifi/led/transcript/clock-rot/ascii-pet/reset)/turn-off/help/about/demo/close。

### 1.4 Stats 系统

`src/stats.h` header-only,Preferences 落盘 namespace `"buddy"`:

| 字段 | 来源 | 用途 |
|---|---|---|
| `napSeconds` (uint32) | face-down 累计 | 显示在 PET 页 |
| `approvals/denials` (uint16) | 批准/拒绝事件 | mood 派生 |
| `velocity[8]/velIdx/velCount` | 最近 8 次响应秒 | mood 派生 |
| `level` (uint8) | tokens / 50K | level up CELEBRATE 触发 |
| `tokens` (uint32) | bridge 增量累加 | level 来源 |

派生量:

- `statsMedianVelocity()` —— 中位数(插入排序 n≤8)
- `statsMoodTier()` → 0..4 —— 速度档,deny 率 >33% 拉 1 档,>50% 拉 2 档
- `statsFedProgress()` → 0..10 —— `(tokens % 50K) / 5K`
- `statsEnergyTier()` → 0..5 —— 起始 3,SLEEP 结束充满到 5,每 2h 降 1

## 2. 目标与范围

### 2.1 V2 要做的

1. 移植 `buddy.h/buddy.cpp/buddy_common.h` 到 cardclaw,API 翻译 TFT_eSPI → M5GFX。
2. 移植全部 18 个 species 文件(机械 patch:换 include + 删 `extern TFT_eSprite spr`)。
3. 移植 `stats.h` → `BuddyStats.{h,cpp}`,Preferences 调用替换成 cardclaw 的 `Storage`。
4. 实现 `BuddyPersona::derive()` + 4 类 one-shot 状态。
5. BuddyScene 加 `viewMode { NORMAL, PET, INFO }` + petPage/infoPage,镜像官方 displayMode。
6. NORMAL 视图重布局:pet 左 + HUD 右(适配 240×135 横屏)。
7. PET/INFO 视图分别 2/6 页。
8. 新键位:Tab/Space/p/[/]/m,V1 的 y/n/Enter/Esc 保留语义。
9. 物种切换 + 设置(亮度/静音/物种 idx)持久化 NVS。
10. BuddyProtocol 加 token 增量累加 + recentlyCompleted 边沿检测 + owner 落盘。

### 2.2 V2 不做的(跳过项)

| 项 | 理由 |
|---|---|
| Face-down nap (IMU) | Cardputer 无 IMU。替代:30s 无输入 + 无 claude 活动 → SLEEP one-shot,统计仍累计 napSeconds |
| Shake → DIZZY (IMU) | 同上。替代:30s 内累计 3 次 deny → DIZZY 2s |
| Landscape clock 模式 | 官方为 portrait 设备做的,Cardputer 本身就是横屏,不需要旋转。简化:不做时钟模式 |
| 菜单/Settings UI | 官方为 2 按钮设备做的妥协(单按钮循环 10 项)。Cardputer 有全键盘,直接专用键。设置仍 NVS 落盘,只是没 UI |
| LED 控制 | Cardputer 无 LED |
| Character GIF 系统 | V3 角色包扩展,本设计不动 |
| turn 事件 | V1 已说明跳过,V2 仍不动 |
| Beep 声音 | 可选,Cardputer 有 speaker 但默认关,`b_snd` 默认 false |

### 2.3 显式保留(V1 不动)

- `BleBridge.h/cpp` 0 改动
- `DISCONNECTED` / `PAIRING` 面板视觉 + 优先级(高于 viewMode)
- `BuddyProtocol::handleLine` 现有分支(cmd=status/name/owner/unpair, time, snapshot, char_begin 丢弃)
- BLE init-once guard (`g_bleStarted`)
- y/n/Enter/Esc 语义

## 3. 架构与文件清单

### 3.1 文件结构

**新增 26 文件**(8 模块 + 18 species):

```
firmware/cardclaw/src/buddy/
├── BuddyPet.h               接口 (buddyInit/buddyShouldRedraw/buddyRender/buddyNextSpecies/...)
├── BuddyPet.cpp             移植自 buddy.cpp + 物种注册表
├── BuddyPetCommon.h         几何/颜色常量 + helper 声明
├── BuddyPetCommon.cpp       buddyPrintLine/Sprite/SetCursor/Print + canvas 绑定
├── BuddyStats.h             stats 接口
├── BuddyStats.cpp           移植自 stats.h,接 Storage
├── BuddyPersona.h           PersonaState enum + derive() + one-shot tracker 接口
├── BuddyPersona.cpp         实现
└── species/
    ├── capybara.cpp duck.cpp goose.cpp blob.cpp cat.cpp dragon.cpp
    ├── octopus.cpp owl.cpp penguin.cpp turtle.cpp snail.cpp ghost.cpp
    └── axolotl.cpp cactus.cpp robot.cpp rabbit.cpp mushroom.cpp chonk.cpp
```

**修改 6 文件**:

| 文件 | 改动 |
|---|---|
| `src/core/Storage.h` + `.cpp` | 加 11 个 `b_*` key 的 getter/setter + petName/owner 字符串 |
| `src/buddy/BuddyState.h` | 加字段:viewMode/petPage/infoPage/recentlyCompleted/recentlyCompletedAt/lastInputMs/level/tokens/denyTimes[3]/promptArrivedMs/sleepingSince |
| `src/buddy/BuddyProtocol.cpp` | 心跳分支:tokens delta → statsOnBridgeTokens;running 边沿 → recentlyCompleted;cmd=owner 后 ownerSet 落盘 |
| `src/scenes/BuddyScene.h` + `.cpp` | viewMode 状态机;NORMAL/PET/INFO 三套 draw;新键位;persona one-shot 计时 |

### 3.2 API 翻译 TFT_eSPI → M5GFX

M5GFX 是 M5 fork 的 LovyanGFX,API 大体与 TFT_eSPI 一致。**单 species 文件机械 patch**:

```diff
-#include "../buddy.h"
-#include "../buddy_common.h"
-#include <M5StickCPlus.h>
+#include "../BuddyPet.h"
+#include "../BuddyPetCommon.h"
 #include <string.h>
-extern TFT_eSprite spr;
+// canvas 通过 BuddyPetCommon helpers 间接访问
```

正文 ASCII 数据 + tick 逻辑 0 改动。

**buddy.cpp 移植要点**:

- 删 `extern TFT_eSprite spr;` —— 改用 BuddyPetCommon 内的 `static LovyanGFX* _tgt`
- 删 `static uint8_t _scale = 1;` 相关 —— Cardputer 横屏只用 1×
- 删 `buddySetPeek()` `buddyRenderTo()` —— 不需要(无 landscape clock)
- 保留:tick 计时 + species 表 + invalidate guard

**几何常量(不动)**:`BUDDY_X_CENTER=67` `BUDDY_CANVAS_W=135` `BUDDY_Y_BASE=30` `BUDDY_Y_OVERLAY=6` `BUDDY_CHAR_W=6` `BUDDY_CHAR_H=8`。Pet 在 Cardputer 240×135 的左半幅(x=0..135,中心 x=67),右半幅给 HUD/stats。

### 3.3 API 表(新增)

**BuddyPet.h**:

```cpp
namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;

void buddyInit();                                       // boot:读 NVS species idx
bool buddyShouldRedraw(uint8_t persona);                // tick 到点或 state/species 变
void buddyRender(M5Canvas* canvas, uint8_t persona);    // draw 里画
void buddyInvalidate();                                 // 强制下次 redraw
void buddyNextSpecies();                                // 循环 + NVS 落盘
uint8_t buddySpeciesIdx();
uint8_t buddySpeciesCount();
const char* buddySpeciesName();
```

**BuddyPetCommon.h**:

```cpp
void buddyBindCanvas(M5Canvas* c);            // BuddyPet.cpp 内部调
void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff = 0);
void buddyPrintSprite(const char* const* lines, uint8_t nLines, int yOffset, uint16_t color, int xOff = 0);
void buddySetCursor(int x, int y);
void buddySetColor(uint16_t fg);
void buddyPrint(const char* s);

extern const int BUDDY_X_CENTER, BUDDY_CANVAS_W, BUDDY_Y_BASE,
                 BUDDY_Y_OVERLAY, BUDDY_CHAR_W, BUDDY_CHAR_H;
extern const uint16_t BUDDY_BG, BUDDY_HEART, BUDDY_DIM, BUDDY_YEL,
                      BUDDY_WHITE, BUDDY_CYAN, BUDDY_GREEN, BUDDY_PURPLE,
                      BUDDY_RED, BUDDY_BLUE;
```

**BuddyStats.h**:

```cpp
struct Stats {
    uint32_t napSeconds;
    uint32_t approvals, denials;        // 32-bit:复用 V1 的 appr/deny key
    uint16_t velocity[8];
    uint8_t  velIdx, velCount, level;
    uint32_t tokens;
};

class Storage;

void statsBegin(Storage* storage);                      // 启动时调,load NVS
void statsOnApproval(uint32_t secondsToRespond);        // 写 NVS
void statsOnDenial();                                   // 写 NVS
void statsOnNapEnd(uint32_t seconds);                   // 写 NVS
void statsOnBridgeTokens(uint32_t bridgeTotal);         // delta 累加,跨级才写 NVS
bool statsPollLevelUp();                                // BuddyScene 查级别 up 触发 CELEBRATE
void statsOnWake();                                     // 退出 SLEEP 时调,刷新 energy 基准

const Stats& stats();
uint16_t statsMedianVelocity();
uint8_t statsMoodTier();
uint8_t statsFedProgress();
uint8_t statsEnergyTier();

const char* petName();
void petNameSet(const char* name);
const char* ownerName();
void ownerSet(const char* name);

bool buddySoundOn();   void buddySetSound(bool v);
uint8_t buddyBrightness(); void buddySetBrightness(uint8_t v);  // 0..4
```

**BuddyPersona.h**:

```cpp
enum PersonaState : uint8_t { P_SLEEP, P_IDLE, P_BUSY, P_ATTENTION, P_CELEBRATE, P_DIZZY, P_HEART };

struct BuddyState;

PersonaState personaDerive(const BuddyState& s);        // 基础推导
void personaOnApprove(BuddyState& s, uint32_t respSec); // 触发 HEART 若快
void personaOnDeny(BuddyState& s);                      // 累计 → DIZZY
void personaOnLevelUp(BuddyState& s);                   // CELEBRATE
void personaOnInput(BuddyState& s);                     // 重置 lastInputMs
PersonaState personaActive(BuddyState& s);              // 返回当前活动 persona(考虑 one-shot 覆盖)
```

### 3.4 BuddyState 字段追加

```cpp
struct BuddyState {
    // ... V1 已有字段不变 ...

    // V2 视图
    enum ViewMode : uint8_t { V_NORMAL, V_PET, V_INFO };
    ViewMode viewMode = V_NORMAL;
    uint8_t  petPage  = 0;     // 0..1
    uint8_t  infoPage = 0;     // 0..5

    // 边沿与 one-shot 时间戳
    int      prevRunning      = 0;        // 用于检测 running >0 → 0
    uint32_t recentlyCompletedUntil = 0;  // 2s 后清
    uint32_t heartUntil       = 0;        // approve 触发,2s
    uint32_t dizzyUntil       = 0;        // 3 deny 触发,2s
    uint32_t celebrateUntil   = 0;        // level up 触发,5s
    uint32_t sleepingSince    = 0;        // 0=不在 sleep
    uint32_t lastInputMs      = 0;        // 任何键按下时刷新
    uint32_t promptArrivedMs  = 0;        // hasPrompt 边沿,用于 approve 速度

    // DIZZY 触发:30s 内 ≥3 次 deny
    uint32_t denyTimes[3] = {0,0,0};
    uint8_t  denyHead     = 0;

    // Stats 缓存(更新时由 BuddyStats 反向同步,展示用)
    uint32_t level  = 0;
    uint32_t tokensTotal = 0;
};
```

### 3.5 Storage 扩展

新增 11 个 NVS key(沿用 namespace `cardclaw`,V2 字段加 `b_` 前缀,V1 的 `appr/deny` 复用):

```cpp
// Storage.h 加:
uint32_t getBuddyNap();          void setBuddyNap(uint32_t s);
void     getBuddyVel(uint16_t v[8]);  void setBuddyVel(const uint16_t v[8]);
uint8_t  getBuddyVelIdx();       void setBuddyVelIdx(uint8_t v);
uint8_t  getBuddyVelCnt();       void setBuddyVelCnt(uint8_t v);
uint8_t  getBuddyLvl();          void setBuddyLvl(uint8_t v);
uint32_t getBuddyTok();          void setBuddyTok(uint32_t v);
uint8_t  getBuddySpecies();      void setBuddySpecies(uint8_t idx);
String   getBuddyPetName();      void setBuddyPetName(const char* s);
String   getBuddyOwner();        void setBuddyOwner(const char* s);
bool     getBuddySound();        void setBuddySound(bool v);
uint8_t  getBuddyBri();          void setBuddyBri(uint8_t v);
```

key 名:`b_nap b_vel b_vidx b_vcnt b_lvl b_tok b_sp b_pname b_own b_snd b_bri`。

NVS 写策略(跟官方 stats.h 一致):事件驱动不定时器,跨级才落盘(最坏丢 50K token 进度);approval/denial 每次都落盘(频率低,可接受)。

## 4. 4 视图的布局

屏幕 240×135 横屏。所有 view 顶栏共享同一行:

```
0────8────────────────────150──────190──────236
│  Buddy             owner's name   * conn [sec]│  y=0..15
└──────────────────────────────────────────────┘
y=26 分隔线
```

`* conn` 在 CONNECTED 时显示;`[sec]` 在 `secure==true` 时显示。`owner` 在 `ownerName()[0]` 时显示。

### 4.1 NORMAL (V1 CONNECTED 面板的演化版)

```
┌─ Buddy             Felix          * conn [sec] ─┐
│  ┌──── pet ────┐                                │
│  │   ASCII     │      sessions 3                │
│  │   art       │      run 1                     │
│  │   x=0..135  │      wait 1                    │
│  │   y=16..125 │      ──────────                │
│  │             │      tokens 184K               │
│  └─────────────┘      today  31K                │
│                       ──────────                │
│                       10:42 git push            │
│                       10:41 yarn test           │
│                       10:39 reading file...     │
└─[Tab]view  [p]pet  <esc>────────────────────────┘
```

Pet 由 `buddyRender(canvas, persona)` 画到 x=0..135;HUD 由 BuddyScene::draw 自己画到 x=140..236。

**Prompt 覆盖**:`hasPrompt` 时,右半幅替换为:

```
                       ! PERMISSION         (HOT 0xFA20)
                       tool: Bash
                       rm -rf /tmp/foo
                       
                       [y] approve
                       [n] deny
```

Pet 仍动(状态 = ATTENTION)。

### 4.2 PET

两页,Space 翻。Pet 始终在左半幅动。

**Page 0:stats**(标题 = `ownerName's petName`,如 `Felix's Buddy`;无 owner 时仅 `petName`):

```
┌─ Felix's Buddy                       PET 1/2 ─┐
│  ┌── pet ──┐    mood    ♥ ♥ ♥ ·                │
│  │  ASCII  │    fed     ●●●●●○○○○○             │
│  │         │    energy  ▮▮▮▮▮                  │
│  │         │    Lv 5                            │
│  └─────────┘    approved 42                     │
│                 denied   3                      │
│                 napped   0h00m                  │
│                 tokens   184K                   │
│                 today    31K                    │
└─[Tab]view [Space]page [p]species   <esc>───────┘
```

Pet 名前缀显示 owner 名("Felix's Buddy"),无 owner 时只显示 "Buddy"。

**Page 1:how-to**(跟官方原文,中文化):

```
┌─ Felix's Buddy                       PET 2/2 ─┐
│  ┌── pet ──┐    MOOD                            │
│  │         │      approve fast = up             │
│  │         │      deny lots = down              │
│  └─────────┘    FED                             │
│                   50K tokens =                  │
│                   level up + confetti           │
│                 ENERGY                          │
│                   idle 30s = nap                │
│                   refills to full               │
│                                                 │
│                 idle 30s = sleep                │
│                 any key = wake                  │
│                                                 │
│                 Tab: views  Space: page         │
│                 p: next species                 │
└─[Tab]view [Space]page                <esc>─────┘
```

### 4.3 INFO

满屏 6 页,Space 翻。无 pet。

**Page 0 ABOUT**:解释桌宠角色("I watch your Claude desktop sessions...")
**Page 1 KEYS**:全键位表(Tab/Space/p/[/]/m/y/n/Enter/Esc)
**Page 2 CLAUDE**:sessions/running/waiting/链路状态/最新快照延迟/active state name
**Page 3 DEVICE**:battery %/voltage/heap/uptime/owner/亮度档/静音/温度(若可读)
**Page 4 BLUETOOTH**:设备名/MAC/已配对状态/未配对时显示连接说明
**Page 5 CREDITS**:made by + source URL + hardware (M5Cardputer)

每页顶部画 `Info N/6` + section 标题。

### 4.4 DISCONNECTED / PAIRING(V1 不动)

跟 V1 完全一致。这两个状态屏蔽 viewMode,优先级最高。

## 5. 键位完整表

| 键 | 优先级条件 | 行为 |
|---|---|---|
| `Esc` | 全局 | pop BuddyScene(BLE 后台继续) |
| `y` / `Enter` | hasPrompt | 批准,statsOnApproval(secs),HEART 若 secs<5 |
| `n` | hasPrompt | 拒绝,statsOnDenial(),`denyTimes[denyHead]=now; denyHead=(denyHead+1)%3`;检查 `denyTimes` 三个全部 `>= now-30000` 则触发 DIZZY 2s |
| `Tab` | 无 prompt | viewMode = (viewMode+1)%3 |
| `Space` | 无 prompt, view=PET | petPage = (petPage+1)%2 |
| `Space` | 无 prompt, view=INFO | infoPage = (infoPage+1)%6 |
| `Space` | 无 prompt, view=NORMAL | 滚 entries(若 entry 数 > 显示窗) |
| `p` | 无 prompt | buddyNextSpecies + NVS 落盘 + buddyInvalidate |
| `[` | 无 prompt | brightness-- (0..4, NVS) |
| `]` | 无 prompt | brightness++ (0..4, NVS) |
| `m` | 无 prompt | sound toggle (NVS) |
| 任何键 | 全局 | personaOnInput(state)(刷新 lastInputMs,从 SLEEP 唤醒) |

亮度通过 `M5.Display.setBrightness(20 + lvl*20)` 应用,范围 20..100。

## 6. Persona 推导 + One-shot

**每帧执行**(在 `BuddyScene::update`):

```cpp
PersonaState personaActive(BuddyState& s) {
    uint32_t now = millis();
    // one-shot 覆盖,从高到低优先级
    if (s.dizzyUntil > now)        return P_DIZZY;
    if (s.heartUntil > now)        return P_HEART;
    if (s.celebrateUntil > now)    return P_CELEBRATE;
    if (s.recentlyCompletedUntil > now) return P_CELEBRATE;
    if (s.sleepingSince != 0)      return P_SLEEP;
    return personaDerive(s);   // base
}
```

**DIZZY 触发(30s 内 3 deny)**:在 `BuddyScene::onInput` 的 `n` 分支(有 prompt 时):

```
state.denyTimes[state.denyHead] = now;
state.denyHead = (state.denyHead + 1) % 3;
// 若 ring 里 3 个时间戳都在 [now-30000, now] 区间 → 触发
bool allRecent = state.denyTimes[0] >= now - 30000
              && state.denyTimes[1] >= now - 30000
              && state.denyTimes[2] >= now - 30000;
if (allRecent) state.dizzyUntil = now + 2000;
```

**SLEEP 触发(30s idle)**:在 `BuddyScene::update`:

```
if (now - state.lastInputMs > 30000
    && !state.hasPrompt
    && state.running == 0
    && state.waiting == 0
    && state.sleepingSince == 0) {
    state.sleepingSince = now;
}
```

**SLEEP 退出**:以下任一发生且 `sleepingSince != 0` 时:

- 任何键按下(`personaOnInput` 内)
- 心跳带来新 prompt(`hasPrompt` 边沿 false→true)
- 心跳显示 running/waiting 从 0 涨到 >0

退出逻辑:

```
statsOnNapEnd((now - state.sleepingSince) / 1000);
statsOnWake();    // 刷 energy 基线
state.sleepingSince = 0;
```

**recentlyCompleted 边沿**(在 BuddyProtocol 心跳处理末尾):

```
if (state.prevRunning > 0 && state.running == 0) {
    state.recentlyCompletedUntil = millis() + 2000;
}
state.prevRunning = state.running;
```

**level up 边沿**(在 BuddyProtocol 心跳处理末尾,调 `statsOnBridgeTokens` 后):

```
if (statsPollLevelUp()) {
    state.celebrateUntil = millis() + 5000;
    state.level = stats().level;
}
```

## 7. 数据流图(完整)

```
BLE NUS rx ─ BleBridge ─ BuddyProtocol::poll
                              │
                              ├─ handleLine() 心跳分支末尾:
                              │     statsOnBridgeTokens(tokens)
                              │     state.prevRunning → recentlyCompletedUntil
                              │     statsPollLevelUp() → celebrateUntil
                              │
                              ├─ cmd=owner → ownerSet(name) [NVS]
                              │
                              └─ 写 BuddyState 各字段
                                      │
                                      ▼
BuddyScene::update(dt)
  ├─ protocol.poll()
  ├─ deriveConn()  (V1)
  ├─ 检查 idle 30s → state.sleepingSince
  ├─ persona = personaActive(state)
  └─ buddyShouldRedraw(persona) ? markDirty()

BuddyScene::draw(canvas)
  if (passkey) drawPasskey()
  elif (DISCONNECTED) drawDisconnected()    (V1 一致)
  elif (PAIRING) drawPairing()              (V1 一致)
  else 按 viewMode:
       NORMAL: buddyRender(canvas, persona) + drawNormalHud(canvas)
       PET:    buddyRender(canvas, persona) + drawPetStats(canvas) or drawPetHowto(canvas)
       INFO:   drawInfoPage(canvas, infoPage)

BuddyScene::onInput(e)
  personaOnInput(state)         # 任何键唤醒 sleep
  switch by hasPrompt + key
```

## 8. 错误处理

V1 的错误处理表全部保留。新增:

| 场景 | 处理 |
|---|---|
| species idx NVS 越界 | `buddyInit` 内 `if (saved >= count) saved = 0` |
| BuddyStats 启动前调任何 statsOnX | guard:`if (!_storage) return;` |
| token 增量为负(bridge 重启) | 跟官方一致:重设 `_lastBridgeTokens`,不加 |
| 第一次心跳 | first-sight latch:`!_tokensSynced` 则只记不加 |
| owner 字符串含引号/控制符 | 用官方 `_safeCopy`,过滤 `"` `\` `<0x20` |
| pet 字符渲染时 canvas==nullptr | `buddyRender` 内 `if (!canvas) return;` |
| 亮度档 NVS 越界 | clamp 0..4 |
| info/pet 页索引越界(代码 bug) | switch default 走 page 0 |

## 9. 验收标准

V1 11 条全保留 + V2 新增:

12. **桌宠渲染**:进 BuddyScene 默认 NORMAL 视图,屏幕左半幅看到 ASCII pet 动画(连接前 IDLE,无障碍 5fps tick)。
13. **Persona 切换**:连上 Claude Desktop 跑会话,sessions 从 0 →有 running 时 pet 切 BUSY/ATTENTION(头/眼睛动作变化)。
14. **HEART 触发**:来一个权限 prompt,5s 内按 `y` → pet 切 HEART 2s。
15. **DIZZY 触发**:连续 3 个 prompt 都按 `n`(30s 内)→ pet 切 DIZZY 2s。
16. **CELEBRATE 触发**:bridge 累计 tokens 跨过 50K 整数倍 → pet 切 CELEBRATE 5s,level NVS+1。
17. **SLEEP 触发**:无任何按键 + 无 claude 活动 30s+ → pet 切 SLEEP;按任意键唤醒,PET 页 `napped` 数值递增。
18. **视图循环**:按 `Tab` 在 NORMAL→PET→INFO→NORMAL 间循环;每个视图屏幕底部状态条显示对应键位提示。
19. **页内翻页**:PET/INFO 视图按 `Space` 翻页,页号 `N/M` 同步更新。
20. **物种切换**:按 `p` 切下一物种,pet 立即换;reboot 后仍是切换后的物种。INFO 视图 KEYS 页可看到当前物种名。
21. **亮度调整**:按 `[`/`]` 屏幕亮度档变化(可见亮暗);reboot 后保留。
22. **owner 持久化**:Claude Desktop 发 owner 命令后,reboot 仍能在 PET 页头看到 owner 名。
23. **静音**:按 `m` 切换 sound 设置(若移植 beep),NVS 保留;无 beep 实现时 m 键无明显反馈但 NVS 写入正确。

## 10. 风险与未决

| 风险 | 缓解 |
|---|---|
| **Flash 体积** —— 18 species × ~11KB ASCII + buddy.cpp + stats ≈ 220KB | Task 1 先 spike 编译。若 V1 时已用 `huge_app` 分区,余量充足。若仍是默认分区,V2 会强制切 huge_app |
| **M5GFX vs TFT_eSPI 边角 API** | API 大体兼容,若编译器报错(如 `MC_DATUM` 未声明、`setTextDatum` 签名差),按报错精准最小修;不广泛改动 |
| **species 文件移植量** | 18 文件 ≈ 200KB 代码,grep+sed 批量 patch 后单独编译验证。每批 3-6 个 commit,逐组烧录验证渲染对齐 |
| **HUD/pet 渲染冲突** | pet 写 x=0..135,HUD 写 x=140..236,两者 fillRect 区域不重叠。BuddyScene::draw 顺序:先 fillScreen 黑 → drawTopBar → buddyRender(左) → HUD(右) → footer |
| **5fps tick vs cardclaw 60fps render** | `buddyShouldRedraw` 在 update 里查,只在 tick 到点或 persona/species 变时 markDirty,draw 才执行 |
| **NVS 写频** | 跟官方一致,事件驱动不定时器。最频繁的 approve/deny 也只在用户交互时触发(<1/s),NVS sector 100K 周期足够 |
| **Stats Storage 接口与 V1 appr/deny 复用** | V1 已用 `appr/deny` (uint32) 记 Buddy 计数,V2 stats.approvals/denials 复用同 key,语义一致(都是 Buddy 决策计数)。无迁移 |

## 11. 后续扩展点(本 V2 仍不做)

| 扩展 | 怎么加 |
|---|---|
| 角色包(character GIF) | 移植 `character.{h,cpp}` + `xfer.h`,落到 SD 卡或 LittleFS,加 GIF 解码 |
| turn 事件详情视图 | INFO 视图加一页 transcript 详情,解析 `evt:turn` content 数组 |
| 时钟模式 | Cardputer 横屏,无需旋转检测;若想做:USB+30s idle → 切显时间(NTP 或 bridge 同步) |
| 菜单 UI | 若想加键盘菜单,Esc 双击或长按某键开;暂无强需求 |
| sound/beep | 若 Cardputer speaker 可用,移植 `beep(freq,dur)`,在 approve/deny/level up 处调 |
