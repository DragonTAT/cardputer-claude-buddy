# Cardclaw Buddy 集成设计

- **日期**：2026-05-21
- **目标**：cardclaw 的 AI 模式新增 "Buddy" 子项 —— 让 Cardputer 作为 Claude Desktop Buddy 硬件，通过 BLE 连接 Mac 上的 Claude 桌面版，显示会话状态、权限请求，并支持从设备批准/拒绝。
- **前置**：cardclaw 骨架已 ship（HomeShell + 4 stub scene + SceneManager/Input/Storage）。本设计在骨架上扩展。
- **骨架 spec**：[2026-05-20-cardclaw-skeleton-design.md](2026-05-20-cardclaw-skeleton-design.md)

## 1. 背景：Claude Desktop Buddy 是什么

Anthropic 官方开源项目 [`anthropics/claude-desktop-buddy`](https://github.com/anthropics/claude-desktop-buddy)。Claude 桌面版（macOS/Windows）在开发者模式下，能通过 BLE 把 Claude Cowork / Claude Code 连到 maker 硬件。硬件可显示权限提示、会话状态、最近消息，并让用户从硬件批准/拒绝工具调用。

官方参考固件跑在 M5StickC Plus（ESP32，135×240 屏，TFT_eSPI 图形库，PlatformIO）。Cardputer 是 ESP32-S3 + 240×135 屏 + M5GFX 图形库 + arduino-cli —— **硬件能力匹配，但板子库 / 图形库 / 构建工具都不同，官方固件不能直接烧**。本设计采用「移植协议层、自绘面板」策略。

### 1.1 BLE 协议（摘自官方 REFERENCE.md，执行时无需再去抓）

**传输**：BLE Nordic UART Service（串口 over BLE）。

| 角色 | UUID |
|---|---|
| Service | `6e400001-b5a3-f393-e0a9-e50e24dcca9e` |
| RX（桌面→设备，write） | `6e400002-b5a3-f393-e0a9-e50e24dcca9e` |
| TX（设备→桌面，notify） | `6e400003-b5a3-f393-e0a9-e50e24dcca9e` |

设备广播名以 `Claude` 开头（建议追加 BT MAC 末字节，如 `Claude-3A7F`，方便桌面端 picker 区分）。线上数据全部是 UTF-8 JSON，**一行一个对象，`\n` 结尾**。通知会在 MTU 边界分片 —— 收发双方都要累积字节直到 `\n` 再解析。

**桌面端推送 · 心跳快照**（状态变化时推 + 每 10 秒 keepalive）：

```json
{
  "total": 3, "running": 1, "waiting": 1,
  "msg": "approve: Bash",
  "entries": ["10:42 git push", "10:41 yarn test", "10:39 reading file..."],
  "tokens": 184502, "tokens_today": 31200,
  "prompt": { "id": "req_abc123", "tool": "Bash", "hint": "rm -rf /tmp/foo" }
}
```

| 字段 | 含义 |
|---|---|
| `total` | 所有会话数 |
| `running` | 正在生成的会话数 |
| `waiting` | 阻塞在权限提示的会话数 |
| `msg` | 适合小屏的一行摘要 |
| `entries` | 最近 transcript 行，最新在前（capped 几条） |
| `tokens` | 桌面 app 启动以来累计输出 token |
| `tokens_today` | 本地午夜以来输出 token（持久化） |
| `prompt` | 仅当需要权限决定时出现；`id` 是回传时要原样带上的 |

超过约 30 秒没收到快照 → 判定连接已死。

**桌面端推送 · turn 事件**（每个完成的对话回合）：`{"evt":"turn","role":"assistant","content":[...]}`。序列化超 4KB 的会被丢弃。**V1 不处理**。

**桌面端推送 · 连接时 one-shot**：

```json
{ "time": [1775731234, -25200] }          // [epoch 秒, 时区偏移秒]
{ "cmd": "owner", "name": "Felix" }       // 用户账户名字
```

**设备端回 · 权限决定**（`prompt` 出现时）：

```json
{"cmd":"permission","id":"req_abc123","decision":"once"}   // 批准
{"cmd":"permission","id":"req_abc123","decision":"deny"}   // 拒绝
```

`id` 必须与 `prompt.id` 完全一致。

**命令 + ack**：桌面端任何带 `cmd` 的命令都要回 ack `{"ack":"<cmd>","ok":true,"n":0}`（失败时 `ok:false` + 可选 `error`）。

| 命令 | 载荷 | 回的 ack |
|---|---|---|
| `{"cmd":"status"}` | — | 见下方 status 响应 |
| `{"cmd":"name","name":"Clawd"}` | 设设备显示名 | `{"ack":"name","ok":true}` |
| `{"cmd":"owner","name":"Felix"}` | 设 owner 名 | `{"ack":"owner","ok":true}` |
| `{"cmd":"unpair"}` | 擦除 BLE bond | `{"ack":"unpair","ok":true}` |

**status 响应**（桌面端每隔几秒轮询，填充 Hardware Buddy 窗口的统计面板）：

```json
{
  "ack": "status", "ok": true,
  "data": {
    "name": "Clawd",
    "sec": true,
    "bat": { "pct": 87, "mV": 4012, "mA": -120, "usb": true },
    "sys": { "up": 8412, "heap": 84200 },
    "stats": { "appr": 42, "deny": 3, "vel": 8, "nap": 12, "lvl": 5 }
  }
}
```

不知道的字段可省。`bat.mA` 负值表示充电中。

**文件夹推送**（角色包）：`char_begin / file / chunk / file_end / char_end` 序列。**V1 不支持** —— 不 ack `char_begin`，桌面端会优雅超时。

**安全与配对**：transcript 片段和工具调用 hint 走这条链路，不加密会被射程内的 nRF dongle 嗅探。官方强烈建议 **LE Secure Connections bonding**：把 NUS 特征（含 TX CCCD）标记为 encrypted-only，广播 DisplayOnly IO capability。首次 GATT 访问触发 OS 配对，桌面端提示用户输入设备显示的 6 位 passkey，之后链路 AES-CCM 加密。重连复用存储的 LTK，不再提示。`{"cmd":"unpair"}` 时擦除 bond。status 响应里 `sec:true` 表示已加密。

## 2. 目标与范围

### 2.1 V1 要做的

1. cardclaw AI 入口页改成 2 项列表（`Buddy` / `Chat`），Buddy 进 `BuddyScene`，Chat 仍是 stub。
2. 移植官方 `ble_bridge.{h,cpp}`（BLE NUS server + LE Secure 配对 + 行缓冲），代码板子无关。
3. 实现 `BuddyProtocol` —— 累积 NUS 字节到 `\n`、用 ArduinoJson 解析、更新 `BuddyState`、构造回包。
4. 实现 `BuddyScene` —— 4 状态面板（未连接/配对中/已连接空闲/权限请求），从设备批准/拒绝。
5. 协议覆盖：心跳快照、权限请求+决定、时间/owner one-shot、status 响应、name/owner/unpair 命令+ack。

### 2.2 V1 不做的

- 桌宠（18 物种动画）—— 后期单独 spec
- turn 事件渲染（心跳的 `entries` 已够面板用）
- 文件夹推送 / 角色包 GIF
- Chat 子项的真实现（保持 stub）
- 单元测试框架（嵌入式 + BLE，同骨架理由）

## 3. 架构与导航

### 3.1 导航变化

```
HomeShell (Level 1, ←→ 切 Game/AI)
 ├─ GameSelectPage          不变
 └─ AISelectPage            ← AIEntryPage 改名,2 项列表
      ├─ Buddy   Enter → SceneManager.push(BUDDY)   → BuddyScene
      └─ Chat    Enter → SceneManager.push(AI_CHAT) → AIChatScene (stub 不变)

BuddyScene (Level 2)
 Esc → pop 回 AISelectPage (BLE 后台继续运行)
```

`AIEntryPage` 改名 `AISelectPage`，与 `GameSelectPage` 同构（↑↓ 移光标、Enter 确认）。

### 3.2 文件清单

**新增**：

| 文件 | 职责 |
|---|---|
| `firmware/cardclaw/src/buddy/BleBridge.h` | BLE NUS 桥接接口（移植自官方 `ble_bridge.h`） |
| `firmware/cardclaw/src/buddy/BleBridge.cpp` | BLE NUS server + LE Secure 配对 + RX 环形缓冲（移植自官方 `ble_bridge.cpp`，~180 行） |
| `firmware/cardclaw/src/buddy/BuddyState.h` | 数据模型结构体 `BuddyState` |
| `firmware/cardclaw/src/buddy/BuddyProtocol.h` | 协议层接口 |
| `firmware/cardclaw/src/buddy/BuddyProtocol.cpp` | 行累积 + JSON 解析 + 回包构造 |
| `firmware/cardclaw/src/scenes/BuddyScene.h` | Scene 接口 |
| `firmware/cardclaw/src/scenes/BuddyScene.cpp` | onEnter 启 BLE、update 抽行、draw 面板、onInput y/n |

**改动**：

| 文件 | 改动 |
|---|---|
| `src/pages/AIEntryPage.h` → `AISelectPage.h` | 改名 + 改成 2 项列表（`cursor` 0=Buddy 1=Chat），头注释更新 |
| `src/pages/AIEntryPage.cpp` → `AISelectPage.cpp` | 改名 + `draw` 画 2 项列表、`onInput` ↑↓ 移光标 Enter push |
| `src/pages/HomeShell.h` | `#include "AISelectPage.h"`；成员 `AIEntryPage aiPage` → `AISelectPage aiPage` |
| `src/pages/HomeShell.cpp` | 无逻辑改动（`aiPage(m)` 构造调用不变，类型变了而已）；确认编译 |
| `src/core/SceneManager.h` | `SceneId` enum 加 `BUDDY`；加 `Storage* storage_` 成员 + `void setStorage(Storage*)` |
| `src/core/SceneManager.cpp` | `#include "../scenes/BuddyScene.h"`；工厂 `case SceneId::BUDDY: return storage_ ? new BuddyScene(*storage_) : nullptr;`（见 §3.5） |
| `src/core/Storage.h` / `.cpp` | 加 `getApprCount/getDenyCount/incApprCount/incDenyCount`（NVS key `appr` `deny`），持久化批准/拒绝计数 |
| `cardclaw.ino` | `setup()` 在 `pushRoot` 前加一行 `manager.setStorage(&storage)` |

### 3.2.1 BuddyScene 如何拿到 Storage

骨架的 `SceneManager::createScene()` 对 stub scene 都是 `new XxxScene()` 无参构造。`BuddyScene` 需要 `Storage&`（持久化 appr/deny 计数），因此：

- `SceneManager` 新增成员 `Storage* storage_ = nullptr;` 和 `void setStorage(Storage* s) { storage_ = s; }`
- `cardclaw.ino` 的 `setup()` 在 `manager.pushRoot(...)` **之前**调 `manager.setStorage(&storage)`
- 工厂 `createScene(SceneId::BUDDY)` 用 `storage_` 构造 `new BuddyScene(*storage_)`；若 `storage_` 为 null 则返回 nullptr（按骨架 §5 错误处理，push 失败留在原 page）
- `BuddyScene` 构造签名：`BuddyScene(Storage& storage)`
- 其它 stub scene 的无参构造不受影响

### 3.3 BuddyState 数据模型

`BuddyState` 是 BuddyProtocol 与 BuddyScene 之间的唯一接口。字段（全部定长，无动态分配）：

- **连接**：`conn`（枚举 DISCONNECTED / PAIRING / CONNECTED）、`secure`（bool）、`passkey`（uint32）、`deviceName[20]`、`owner[24]`
- **心跳快照**：`total / running / waiting`（int）、`msg[64]`、`entries[4][48]` + `entryCount`、`tokens / tokensToday`（uint32）
- **权限请求**：`hasPrompt`（bool）、`promptId[40]`、`promptTool[24]`、`promptHint[96]`
- **本地统计**：`apprCount / denyCount`（uint32，开机从 NVS 读）
- **时间**：`epochTime`（int64）、`tzOffset`（int32）
- **超时判定**：`lastSnapshotMs`（uint32，收到快照时记 `millis()`）

### 3.4 数据流

```
Claude Desktop (Mac)
   ↕ BLE NUS (配对后 AES-CCM 加密)
BleBridge  ── 原始字节环形缓冲 ──→ BuddyProtocol::poll()
                                      累积到 \n → ArduinoJson 解析
                                      ▼
                                  更新 BuddyState
                                      ▼
BuddyScene::update()  读 BuddyState,需要重画则 markDirty
BuddyScene::draw()    按 BuddyState 渲染对应状态面板
BuddyScene::onInput(y/n) → BuddyProtocol::sendPermission(id, approve)
                            → 构造 JSON → BleBridge 写回
```

`BuddyProtocol::poll()` 在 `BuddyScene::update()` 里每帧调用。BLE 收发本身是异步回调（BleBridge 内部用 ESP32 BLE 库的回调），回调只往环形缓冲塞字节，解析在主循环做 —— 不在 BLE 回调里做重活。

## 4. BuddyScene 状态机与面板

屏幕 240×135。4 个状态：

### ① DISCONNECTED（广播中）

```
Buddy
──────────────────────────
  advertising as
  Claude-3A7F

  open Claude Desktop:
  Developer > Hardware Buddy
  Esc to leave
```

### ② PAIRING

`blePasskey()` 非零时进入。大字显示 6 位 passkey：

```
Buddy
──────────────────────────
  pairing...

     4 8 2 9 1 7

  enter on desktop
```

### ③ CONNECTED · 空闲（无 prompt）

```
Buddy           * connected  [sec]
──────────────────────────
sessions 3   run 1   wait 1
tokens 184502   today 31200
──────────────────────────
10:42 git push
10:41 yarn test
10:39 reading file...
```

`[sec]` 仅在 `secure==true` 时显示。`entries` 最新在上，最多 4 行。

### ④ CONNECTED · 权限请求（`hasPrompt==true`）

```
Buddy           * connected  [sec]
──────────────────────────
! PERMISSION                      <- HOT 红橙色 0xFA20
tool: Bash
rm -rf /tmp/foo                   <- promptHint,过长截断

[y] approve once    [n] deny
```

### 4.1 键位

| 键 | 行为 |
|---|---|
| `y` 或 `Enter` | 有 prompt 时：发 `permission` decision=`once`，`apprCount++` 存 NVS；无 prompt 时：忽略 |
| `n` | 有 prompt 时：发 `permission` decision=`deny`，`denyCount++` 存 NVS；无 prompt 时：忽略 |
| `Esc` | 退出 BuddyScene（SceneManager 全局处理，pop 回 AISelectPage）。BLE 后台继续 |

发送 decision 后清 `hasPrompt`，等下一个心跳快照。

## 5. BLE 生命周期

BleBridge 用文件级 static 全局（照官方 `ble_bridge.cpp` 结构）。`bleInit()` 幂等 —— 内部 guard 只真正初始化一次。

- 首次进入 BuddyScene → `BuddyScene::onEnter()` 调 `bleInit("Claude-XXXX")`，启动广播。
- `XXXX` 取 BT MAC 末两字节（`esp_read_mac(mac, ESP_MAC_BT)`）。
- Esc 退出 BuddyScene → **不停 BLE**，桌面端保持连接。再次进入直接显示最新 `BuddyState`。
- BLE 收发回调在 BleBridge 内部；BuddyProtocol 在主循环 poll。

理由：BLE deinit/reinit 在 ESP32 上偏脆弱；init-once 常驻最简单可靠。代价是离开 Buddy 后 BLE 仍耗电 —— 桌面伴侣设备通常插电，可接受。

## 6. 错误处理

| 场景 | 处理 |
|---|---|
| `bleInit` 失败 | `BuddyState.conn=DISCONNECTED`，面板显示 `BLE init failed`，Esc 可退出；串口 `[buddy] ble init failed` |
| 超过 30 秒没收到心跳快照 | `conn` 回 `DISCONNECTED`，面板回状态 ① |
| JSON 解析失败（ArduinoJson 报错） | 丢弃该行，串口 `[buddy] bad json`，继续 |
| 行缓冲溢出（单行 > 2048 字节） | 丢弃当前行直到下个 `\n`，串口告警 |
| `permission` 的 id 与当前 `promptId` 不符 | 忽略该按键，不发送 |
| 收到 `char_begin`（文件推送） | 不 ack，桌面端自行超时 |
| 收到未知 `cmd` | 回 `{"ack":"<cmd>","ok":false,"error":"unsupported"}` |
| 无 prompt 时按 y/n | 忽略 |

## 7. 验收标准

1. **编译**：`arduino-cli compile` 0 error。若超分区上限，应用大 app 分区方案后通过（见风险）。
2. **烧录**：`arduino-cli upload` 成功。
3. **导航**：AI 屏显示 2 项列表 `Buddy` / `Chat`；↑↓ 移光标；Enter 选 Buddy 进 BuddyScene，选 Chat 进 AIChat stub；Esc 都能退回。
4. **BLE 广播**：手机或 Mac 蓝牙扫描能看到 `Claude-XXXX`。
5. **配对**：Claude Desktop（开发者模式）→ Developer → Hardware Buddy → Connect 选中设备 → BuddyScene 显示 6 位 passkey → 桌面端输入 → 配对成功，面板进 CONNECTED 状态，`[sec]` 显示。
6. **会话状态**：跑一个 Claude Code 会话，BuddyScene 面板的 `sessions / run / wait / tokens` 跟着变。
7. **权限批准**：触发一个需要权限的工具调用（如让 Claude 跑 shell 命令），BuddyScene 进状态 ④ 显示工具名 + hint，按 `y` → 桌面端工具放行；再触发一次按 `n` → 桌面端拒绝。
8. **status 响应**：Hardware Buddy 窗口的统计面板显示设备名、电量、appr/deny 计数。
9. **断连恢复**：关掉 Hardware Buddy 窗口 30 秒后，面板回 DISCONNECTED；重新连接能恢复。
10. **串口干净**：从 boot 到稳定运行无 `[E]` / panic / backtrace。
11. **不影响骨架**：Game 模式、stub 游戏、NVS 记忆 page 全部仍正常（回归）。

## 8. 风险与未决

| 风险 | 缓解 |
|---|---|
| **Flash 超分区** —— BLE 栈体积大，当前 sketch ~498KB + BLE 可能超 1.31MB app 分区 | 实施**第一个 task** 就编译验证。超了用 FQBN 的 `PartitionScheme` 选项换大 app 分区，例如 `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer:PartitionScheme=huge_app ...`（Cardputer 8MB flash 充裕）。具体可用值实施时 `arduino-cli board details --fqbn m5stack:esp32:m5stack_cardputer` 查 |
| **RAM** —— BLE 栈吃 ~30-50KB RAM | 当前 globals 仅 7%，余量大；BLE 起来后串口打印一次 `ESP.getFreeHeap()` 确认 |
| **配对体验** —— 首次需在桌面输 passkey | 状态 ② 面板明确显示 6 位码；README 写清流程 |
| **测试依赖** —— 需 Claude 桌面版开发者模式 | 用户在用 Claude，`Help → Troubleshooting → Enable Developer Mode` 即可。BLE API 仅开发者模式可用，非正式产品功能 |
| **官方 BLE 库 vs NimBLE** | 官方 `ble_bridge.cpp` 用 esp32 core 内置 BLE 库（`BLEDevice.h` 等），移植时保持一致，**不**切 NimBLE（切了要重写 ble_bridge） |
| **ArduinoJson 版本** | 官方 `platformio.ini` 用 ArduinoJson ^7.0.0；cardclaw `arduino-cli lib install ArduinoJson` 装最新 7.x |

## 9. 后续扩展点（不在 V1 范围）

| 扩展 | 怎么加 |
|---|---|
| 桌宠 18 物种动画 | 移植官方 `buddy.{h,cpp}` + `buddies/*.cpp`，TFT_eSPI → M5GFX 翻译；BuddyScene 加一个"桌宠视图"子模式 |
| 角色包文件夹推送 | 实现 `char_begin/file/chunk/file_end/char_end`，落到 SD 卡；BuddyScene 接 GIF 渲染 |
| turn 事件详情 | 解析 `evt:turn` 的 content 数组，BuddyScene 加 transcript 详情视图 |
| AI Chat 真实现 | 另一条线：WiFi + LLM API，与 Buddy 并列在 AISelectPage |
