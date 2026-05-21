# Cardclaw Buddy 集成 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** cardclaw 的 AI 模式新增 Buddy 子项 —— Cardputer 通过 BLE 作为 Claude Desktop Buddy 硬件，显示 Claude 会话状态/权限请求，并支持从设备按 y/n 批准/拒绝工具调用。

**Architecture:** 移植 Anthropic 官方 `ble_bridge`（BLE Nordic UART Service + LE Secure 配对，板子无关）做传输层；`BuddyProtocol` 累积 NUS 字节到换行符、用 ArduinoJson 解析成 `BuddyState`；`BuddyScene`（cardclaw Scene 架构）按 `BuddyState` 渲染 4 状态功能面板。不含桌宠。

**Tech Stack:** arduino-cli 1.4.1 + `m5stack:esp32` core 3.3.7（内置 Bluedroid BLE 库） + M5Cardputer 1.1.1 + ArduinoJson 7.x。

**Spec:** [docs/superpowers/specs/2026-05-21-cardclaw-buddy-design.md](../specs/2026-05-21-cardclaw-buddy-design.md) —— 含完整 BLE 协议（NUS UUID、JSON schema、命令/ack 表）。

**前置条件**（已就绪）：
- cardclaw 骨架已 ship（git head `d8307d5`），`firmware/cardclaw/` 含 core/Scene Input Storage SceneManager + 4 stub scene + pages/HomeShell GameSelect AIEntry。
- Cardputer 接在 `/dev/cu.usbmodem101`，工具链验证过。
- 编译命令 `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
- 烧录命令 `arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw`
- 串口 `./.venv/bin/python tools/serial_capture.py --reset --seconds N`
- 工作目录（cwd）始终是 repo root `/Users/chen/Desktop/claude/cardclaw`

**测试说明:** ESP32 + BLE 不做单元测试。每个 task 的验证 = `compile` + `upload` + `serial_capture` + 设备观察。Task 1、3、8 需要 controller 跟用户交互（蓝牙扫描、Claude Desktop 配对）。

---

## File Structure

**新增 7 文件**：

```
firmware/cardclaw/src/
├── buddy/
│   ├── BleBridge.h          BLE NUS 桥接接口 (移植官方 ble_bridge.h)
│   ├── BleBridge.cpp        BLE NUS server + LE Secure 配对 + RX 环形缓冲 (移植官方)
│   ├── BuddyState.h         数据模型结构体
│   ├── BuddyProtocol.h      协议层接口
│   └── BuddyProtocol.cpp    行累积 + ArduinoJson 解析 + 回包
└── scenes/
    ├── BuddyScene.h
    └── BuddyScene.cpp        Scene: 启 BLE / 抽行 / 4 状态面板 / y-n 输入
```

**改动 8 文件**：

| 文件 | 改动 |
|---|---|
| `src/core/Storage.h` `.cpp` | 加 appr/deny 计数持久化 |
| `src/core/SceneManager.h` | `SceneId` 加 `BUDDY`；加 `Storage* storage_` + `setStorage()` |
| `src/core/SceneManager.cpp` | include BuddyScene；工厂加 `BUDDY` case |
| `src/pages/AIEntryPage.h` → `AISelectPage.h` | git mv 改名 + 改成 2 项列表 |
| `src/pages/AIEntryPage.cpp` → `AISelectPage.cpp` | git mv 改名 + 列表渲染/输入 |
| `src/pages/HomeShell.h` | include + 成员类型 `AIEntryPage`→`AISelectPage` |
| `cardclaw.ino` | `setup()` 加 `manager.setStorage(&storage)` |

**命名约定**（全 plan 一致）：

| 概念 | 名称 |
|---|---|
| BLE 接口函数 | `bleInit/bleConnected/bleSecure/blePasskey/bleClearBonds/bleAvailable/bleRead/bleWrite` |
| 数据模型 | `struct BuddyState`，含枚举 `BuddyState::Conn { DISCONNECTED, PAIRING, CONNECTED }` |
| 协议类 | `class BuddyProtocol`，方法 `begin/poll/sendPermission` |
| 场景类 | `class BuddyScene : public Scene`，构造 `BuddyScene(Storage& storage)` |
| AI 选择页类 | `class AISelectPage`（文件 `AISelectPage.{h,cpp}`） |
| SceneId 新值 | `SceneId::BUDDY` |
| NVS key | `appr`、`deny`（namespace 仍是 `cardclaw`） |

---

## Task 1: 装 ArduinoJson + BLE 分区验证（de-risk）

**Files:**
- Modify: `firmware/cardclaw/cardclaw.ino`（临时加 BLE include，本 task 末尾还原）

先把最大风险（BLE 栈撑爆 flash 分区）验证掉。

- [ ] **Step 1: 装 ArduinoJson 库**

Run: `arduino-cli lib install ArduinoJson`
Expected: 装上 7.x 版本，输出 `ArduinoJson@7.x.x installed`

- [ ] **Step 2: 查 Cardputer 板子可用的 partition scheme**

Run: `arduino-cli board details --fqbn m5stack:esp32:m5stack_cardputer 2>&1 | grep -A 30 -i partition`
记下输出里 `PartitionScheme` 的可选值（常见有 `default`、`huge_app`、`min_spiffs` 等）和它们的 option id。

- [ ] **Step 3: 临时加 BLE include 测体积**

在 `firmware/cardclaw/cardclaw.ino` 顶部 `#include <M5Cardputer.h>` 之后加一行：

```cpp
#include <BLEDevice.h>
```

并在 `setup()` 末尾（`lastTick = millis();` 之前）加一行临时代码强制 link BLE：

```cpp
    Serial.printf("[spike] BLEDevice ptr=%p\n", (void*)&BLEDevice::init);
```

- [ ] **Step 4: 编译，看体积**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -5`

判断：
- 若输出 `Sketch uses N bytes (M%)` 且 M < 95% → 默认分区够用，**记下"分区方案 = 默认"**。
- 若编译报错 `text section exceeds available space` 或 M ≥ 100% → 默认分区不够，进 Step 5。

- [ ] **Step 5: （仅当 Step 4 超了）换大 app 分区**

用 Step 2 查到的 `huge_app`（或等价的大 app 方案）option id，重新编译：

Run: `arduino-cli compile --fqbn "m5stack:esp32:m5stack_cardputer:PartitionScheme=huge_app" firmware/cardclaw 2>&1 | tail -5`

若通过 → **记下"分区方案 = huge_app"**，后续所有 task 的 compile/upload 命令都要带 `:PartitionScheme=huge_app`。把这个决定写进本 task 的提交说明里。

- [ ] **Step 6: 还原 cardclaw.ino**

删掉 Step 3 加的 `#include <BLEDevice.h>` 和 `[spike]` 那行，恢复成 Task 10 末尾的 cardclaw.ino 状态。

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -2`
Expected: 编译通过（回到 ~498KB）。

- [ ] **Step 7: 提交**

```bash
git add firmware/cardclaw/cardclaw.ino
git commit -m "chore: install ArduinoJson, verify BLE partition headroom

Partition decision: <默认 / huge_app — 写实际结论>
cardclaw.ino reverted after spike."
```

**给后续 task 的说明：** 如果 Step 5 触发了，后面所有 `arduino-cli compile` 和 `upload` 命令的 FQBN 都要从 `m5stack:esp32:m5stack_cardputer` 改成 `m5stack:esp32:m5stack_cardputer:PartitionScheme=huge_app`。下面的 task 默认写的是不带分区后缀的形式。

---

## Task 2: Storage 加 appr/deny 计数持久化

**Files:**
- Modify: `firmware/cardclaw/src/core/Storage.h`
- Modify: `firmware/cardclaw/src/core/Storage.cpp`

BuddyScene 需要持久化批准/拒绝累计数。扩展骨架的 Storage 类（同 NVS namespace `cardclaw`）。

- [ ] **Step 1: 改 Storage.h**

当前 `firmware/cardclaw/src/core/Storage.h` 内容是：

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

完整替换为：

```cpp
// Storage — NVS (ESP32 内置 flash) 持久化包装
// last_page: 主屏上次所在 page。appr/deny: Buddy 批准/拒绝累计数。

#pragma once
#include <Preferences.h>
#include <stdint.h>

class Storage {
public:
    void begin();
    int  getLastPage();                   // 0 或 1; NVS 没值时返回 0
    void setLastPage(int page);

    uint32_t getApprCount();              // Buddy 累计批准数; 默认 0
    uint32_t getDenyCount();              // Buddy 累计拒绝数; 默认 0
    void     incApprCount();              // +1 并写回 NVS
    void     incDenyCount();              // +1 并写回 NVS

private:
    static constexpr const char* NS = "cardclaw";
    Preferences prefs;
};
```

- [ ] **Step 2: 改 Storage.cpp**

当前 `firmware/cardclaw/src/core/Storage.cpp` 末尾是 `setLastPage` 函数。在文件**末尾追加**这 4 个函数：

```cpp

uint32_t Storage::getApprCount() {
    return prefs.getUInt("appr", 0);
}

uint32_t Storage::getDenyCount() {
    return prefs.getUInt("deny", 0);
}

void Storage::incApprCount() {
    prefs.putUInt("appr", getApprCount() + 1);
}

void Storage::incDenyCount() {
    prefs.putUInt("deny", getDenyCount() + 1);
}
```

- [ ] **Step 3: 编译验证**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -2`
Expected: 编译通过。Storage 改动还没被引用，只验语法。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/core/Storage.h firmware/cardclaw/src/core/Storage.cpp
git commit -m "feat: add appr/deny counters to Storage for Buddy"
```

---

## Task 3: 移植 BleBridge（BLE NUS 桥接）

**Files:**
- Create: `firmware/cardclaw/src/buddy/BleBridge.h`
- Create: `firmware/cardclaw/src/buddy/BleBridge.cpp`
- Modify: `firmware/cardclaw/cardclaw.ino`（临时验证，本 task 末尾还原）

移植 Anthropic 官方 `ble_bridge`。代码板子无关，基本逐行照搬。

- [ ] **Step 1: 写 BleBridge.h**

`mkdir -p firmware/cardclaw/src/buddy`，然后写入 `firmware/cardclaw/src/buddy/BleBridge.h`：

```cpp
// BleBridge — Nordic UART Service BLE 桥接 (移植自 anthropics/claude-desktop-buddy
// src/ble_bridge.h)。把 BLE NUS 当串口用:桌面端 write RX 特征,设备 notify TX 特征。
//
// Service UUID  6e400001-b5a3-f393-e0a9-e50e24dcca9e
// RX char       6e400002-...   (桌面 → 设备, WRITE)
// TX char       6e400003-...   (设备 → 桌面, NOTIFY)
//
// NUS 特征标记为 encrypted-only,要求 LE Secure Connections 配对。

#pragma once
#include <stdint.h>
#include <stddef.h>

void bleInit(const char* deviceName);     // 初始化 + 开始广播 (调用方保证只调一次)
bool bleConnected();
bool bleSecure();                          // LE Secure 配对完成为 true
uint32_t blePasskey();                     // 非零时应在屏幕显示 6 位配对码
void bleClearBonds();                      // 擦除所有存储的 bond (unpair 用)
size_t bleAvailable();                     // RX 缓冲里待读字节数
int bleRead();                             // 读一字节,空返回 -1
size_t bleWrite(const uint8_t* data, size_t len);   // 写 TX (分片到 MTU)
```

- [ ] **Step 2: 写 BleBridge.cpp**

写入 `firmware/cardclaw/src/buddy/BleBridge.cpp`（移植自官方，逐行照搬）：

```cpp
// BleBridge.cpp — 移植自 anthropics/claude-desktop-buddy src/ble_bridge.cpp
#include "BleBridge.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLESecurity.h>
#include <BLE2902.h>
#include <Arduino.h>
#include <string.h>

#define NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX_UUID      "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_TX_UUID      "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

static const size_t RX_CAP = 2048;
static uint8_t  rxBuf[RX_CAP];
static volatile size_t rxHead = 0;
static volatile size_t rxTail = 0;

static BLEServer*         server = nullptr;
static BLECharacteristic* txChar = nullptr;
static BLECharacteristic* rxChar = nullptr;
static volatile bool      connected = false;
static volatile bool      secure = false;
static volatile uint32_t  passkey = 0;
static volatile uint16_t  mtu = 23;

static void rxPush(const uint8_t* p, size_t n) {
  for (size_t i = 0; i < n; i++) {
    size_t next = (rxHead + 1) % RX_CAP;
    if (next == rxTail) return;  // full — drop
    rxBuf[rxHead] = p[i];
    rxHead = next;
  }
}

class RxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    std::string v = c->getValue();
    if (!v.empty()) rxPush((const uint8_t*)v.data(), v.size());
  }
};

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* s) override {
    connected = true;
    Serial.println("[ble] connected");
  }
  void onDisconnect(BLEServer* s) override {
    connected = false;
    secure = false;
    passkey = 0;
    mtu = 23;
    Serial.println("[ble] disconnected");
    BLEDevice::startAdvertising();
  }
  void onMtuChanged(BLEServer*, esp_ble_gatts_cb_param_t* param) override {
    mtu = param->mtu.mtu;
    Serial.printf("[ble] mtu=%u\n", mtu);
  }
};

class SecCallbacks : public BLESecurityCallbacks {
  uint32_t onPassKeyRequest() override { return 0; }
  bool onConfirmPIN(uint32_t) override { return false; }
  bool onSecurityRequest() override { return true; }
  void onPassKeyNotify(uint32_t pk) override {
    passkey = pk;
    Serial.printf("[ble] passkey %06lu\n", (unsigned long)pk);
  }
  void onAuthenticationComplete(esp_ble_auth_cmpl_t cmpl) override {
    passkey = 0;
    secure = cmpl.success;
    Serial.printf("[ble] auth %s\n", cmpl.success ? "ok" : "FAIL");
    if (!cmpl.success && server) server->disconnect(server->getConnId());
  }
};

void bleInit(const char* deviceName) {
  BLEDevice::init(deviceName);
  BLEDevice::setMTU(517);

  BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_MITM);
  BLEDevice::setSecurityCallbacks(new SecCallbacks());

  server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  BLEService* svc = server->createService(NUS_SERVICE_UUID);

  txChar = svc->createCharacteristic(
    NUS_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  txChar->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
  BLE2902* cccd = new BLE2902();
  cccd->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED | ESP_GATT_PERM_WRITE_ENCRYPTED);
  txChar->addDescriptor(cccd);

  rxChar = svc->createCharacteristic(
    NUS_RX_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rxChar->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
  rxChar->setCallbacks(new RxCallbacks());

  svc->start();

  BLESecurity* sec = new BLESecurity();
  sec->setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);
  sec->setCapability(ESP_IO_CAP_OUT);
  sec->setKeySize(16);
  sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  sec->setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(NUS_SERVICE_UUID);
  adv->setScanResponse(true);
  adv->setMinPreferred(0x06);
  adv->setMaxPreferred(0x12);
  BLEDevice::startAdvertising();
  Serial.printf("[ble] advertising as '%s'\n", deviceName);
}

bool bleConnected() { return connected; }
bool bleSecure()    { return secure; }
uint32_t blePasskey() { return passkey; }

void bleClearBonds() {
  int n = esp_ble_get_bond_device_num();
  if (n <= 0) return;
  esp_ble_bond_dev_t* list = (esp_ble_bond_dev_t*)malloc(n * sizeof(esp_ble_bond_dev_t));
  if (!list) return;
  esp_ble_get_bond_device_list(&n, list);
  for (int i = 0; i < n; i++) esp_ble_remove_bond_device(list[i].bd_addr);
  free(list);
  Serial.printf("[ble] cleared %d bond(s)\n", n);
}

size_t bleAvailable() {
  return (rxHead + RX_CAP - rxTail) % RX_CAP;
}

int bleRead() {
  if (rxHead == rxTail) return -1;
  int b = rxBuf[rxTail];
  rxTail = (rxTail + 1) % RX_CAP;
  return b;
}

size_t bleWrite(const uint8_t* data, size_t len) {
  if (!connected || !txChar) return 0;
  size_t chunk = mtu > 3 ? mtu - 3 : 20;
  if (chunk > 180) chunk = 180;
  size_t sent = 0;
  while (sent < len) {
    size_t n = len - sent;
    if (n > chunk) n = chunk;
    txChar->setValue((uint8_t*)(data + sent), n);
    txChar->notify();
    sent += n;
    delay(4);
  }
  return sent;
}
```

- [ ] **Step 3: 临时在 cardclaw.ino 验证 BLE 广播**

在 `cardclaw.ino` 顶部 include 区加 `#include "src/buddy/BleBridge.h"`，并在 `setup()` 末尾 `lastTick = millis();` 之前加：

```cpp
    bleInit("Claude-TEST");
```

- [ ] **Step 4: 编译 + 烧录**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```

（若 Task 1 决定了 `huge_app`，FQBN 带上 `:PartitionScheme=huge_app`）

**编译风险处理：** core 3.3.7 的 BLE API 若与官方代码有出入，最可能是这两处 —— 编译器会精确指出：
- `BLECharacteristicCallbacks::onWrite` 签名：若报参数不匹配，core 3.x 的签名是 `onWrite(BLECharacteristic* c, esp_ble_gatts_cb_param_t* param)`，给 `RxCallbacks::onWrite` 加第二个参数即可（函数体不变）。
- `BLESecurityCallbacks` / `setSecurityCallbacks`：若报未声明，core 3.x 仍支持，确认 include 了 `<BLESecurity.h>`；个别版本把它并入 `BLEDevice`。
按编译器报错最小化调整，不要改动逻辑。

Expected: 编译通过，烧录 `Hash of data verified.`

- [ ] **Step 5: 验证 boot serial（controller + 用户）**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 4`
Expected 串口含：`[ble] advertising as 'Claude-TEST'`，无 panic/backtrace。

**交互验证（controller 协调用户）：** 让用户用手机或 Mac 的蓝牙扫描，确认能看到名为 `Claude-TEST` 的设备。若 BLE 没起来，串口会有错误日志。

- [ ] **Step 6: 还原 cardclaw.ino**

删掉 Step 3 加的 `#include "src/buddy/BleBridge.h"` 和 `bleInit("Claude-TEST");` 两行。

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -2`
Expected: 编译通过。

- [ ] **Step 7: 提交**

```bash
git add firmware/cardclaw/src/buddy/BleBridge.h firmware/cardclaw/src/buddy/BleBridge.cpp firmware/cardclaw/cardclaw.ino
git commit -m "feat: port BleBridge (BLE NUS) from anthropics/claude-desktop-buddy

Verified advertising visible over BLE scan. cardclaw.ino reverted after spike."
```

---

## Task 4: BuddyState + BuddyProtocol（协议层）

**Files:**
- Create: `firmware/cardclaw/src/buddy/BuddyState.h`
- Create: `firmware/cardclaw/src/buddy/BuddyProtocol.h`
- Create: `firmware/cardclaw/src/buddy/BuddyProtocol.cpp`

数据模型 + JSON 行解析。

- [ ] **Step 1: 写 BuddyState.h**

写入 `firmware/cardclaw/src/buddy/BuddyState.h`：

```cpp
// BuddyState — Buddy 功能的数据模型。BuddyProtocol 写,BuddyScene 读。
// 全部定长字段,无动态分配。

#pragma once
#include <stdint.h>

struct BuddyState {
    enum Conn { DISCONNECTED, PAIRING, CONNECTED };

    // 连接
    Conn     conn = DISCONNECTED;
    bool     secure = false;
    uint32_t passkey = 0;
    char     deviceName[20] = "Claude";
    char     owner[24] = {0};
    bool     bleInitFailed = false;

    // 心跳快照
    int      total = 0, running = 0, waiting = 0;
    char     msg[64] = {0};
    static constexpr int MAX_ENTRIES = 4;
    char     entries[MAX_ENTRIES][48] = {};
    int      entryCount = 0;
    uint32_t tokens = 0, tokensToday = 0;
    uint32_t lastSnapshotMs = 0;          // 收到快照时记 millis(),用于 30s 超时

    // 权限请求 (心跳快照里的 prompt 字段)
    bool     hasPrompt = false;
    char     promptId[40] = {0};
    char     promptTool[24] = {0};
    char     promptHint[96] = {0};

    // 本地统计 (开机从 NVS 读)
    uint32_t apprCount = 0, denyCount = 0;

    // 时间同步
    int64_t  epochTime = 0;
    int32_t  tzOffset = 0;
};
```

- [ ] **Step 2: 写 BuddyProtocol.h**

写入 `firmware/cardclaw/src/buddy/BuddyProtocol.h`：

```cpp
// BuddyProtocol — NUS 字节流 ↔ BuddyState。
// poll() 从 BleBridge 抽字节,累积到 \n,用 ArduinoJson 解析一行,
// 按消息类型更新 BuddyState 或回 ack。sendPermission() 构造权限决定回包。

#pragma once
#include "BuddyState.h"

class BuddyProtocol {
public:
    void begin(BuddyState* state);
    void poll();                          // 每帧调一次
    void sendPermission(bool approve);    // 用 state->promptId 发决定

private:
    void handleLine(char* json);          // json 是以 \0 结尾的一行
    void sendAck(const char* cmd, bool ok, const char* err);
    void sendStatus();
    void sendLine(const char* s);         // 追加 \n 后 bleWrite

    BuddyState* state_ = nullptr;
    static constexpr int LINE_CAP = 2048;
    char lineBuf_[LINE_CAP];
    int  lineLen_ = 0;
    bool overflow_ = false;               // 当前行已溢出,丢到下个 \n
};
```

- [ ] **Step 3: 写 BuddyProtocol.cpp**

写入 `firmware/cardclaw/src/buddy/BuddyProtocol.cpp`：

```cpp
#include "BuddyProtocol.h"
#include "BleBridge.h"
#include <ArduinoJson.h>
#include <Arduino.h>
#include <string.h>

static void copyStr(char* dst, size_t cap, const char* src) {
    if (!src) { dst[0] = 0; return; }
    strncpy(dst, src, cap - 1);
    dst[cap - 1] = 0;
}

void BuddyProtocol::begin(BuddyState* state) {
    state_ = state;
    lineLen_ = 0;
    overflow_ = false;
}

void BuddyProtocol::poll() {
    while (bleAvailable() > 0) {
        int b = bleRead();
        if (b < 0) break;
        if (b == '\n') {
            if (overflow_) {
                Serial.println("[buddy] line overflow, dropped");
                overflow_ = false;
            } else if (lineLen_ > 0) {
                lineBuf_[lineLen_] = 0;
                handleLine(lineBuf_);
            }
            lineLen_ = 0;
        } else if (!overflow_) {
            if (lineLen_ < LINE_CAP - 1) {
                lineBuf_[lineLen_++] = (char)b;
            } else {
                overflow_ = true;          // 丢弃直到下个 \n
            }
        }
    }
}

void BuddyProtocol::handleLine(char* json) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        Serial.printf("[buddy] bad json: %s\n", err.c_str());
        return;
    }

    // 1) 命令: 带 cmd 字段
    if (doc["cmd"].is<const char*>()) {
        const char* cmd = doc["cmd"];
        if (strcmp(cmd, "status") == 0) {
            sendStatus();
        } else if (strcmp(cmd, "name") == 0) {
            copyStr(state_->deviceName, sizeof(state_->deviceName), doc["name"] | "");
            sendAck("name", true, nullptr);
        } else if (strcmp(cmd, "owner") == 0) {
            copyStr(state_->owner, sizeof(state_->owner), doc["name"] | "");
            sendAck("owner", true, nullptr);
        } else if (strcmp(cmd, "unpair") == 0) {
            bleClearBonds();
            sendAck("unpair", true, nullptr);
        } else {
            sendAck(cmd, false, "unsupported");
        }
        return;
    }

    // 2) turn 事件: V1 跳过
    if (doc["evt"].is<const char*>()) {
        return;
    }

    // 3) 时间同步: {"time":[epoch, tzoffset]}
    if (doc["time"].is<JsonArray>()) {
        JsonArray t = doc["time"];
        if (t.size() >= 2) {
            state_->epochTime = t[0].as<int64_t>();
            state_->tzOffset  = t[1].as<int32_t>();
        }
        return;
    }

    // 4) 心跳快照: 有 total / msg / running 等
    if (doc["total"].is<int>() || doc["msg"].is<const char*>() ||
        doc["running"].is<int>()) {
        state_->total   = doc["total"]   | 0;
        state_->running = doc["running"] | 0;
        state_->waiting = doc["waiting"] | 0;
        copyStr(state_->msg, sizeof(state_->msg), doc["msg"] | "");
        state_->tokens      = doc["tokens"]       | 0u;
        state_->tokensToday = doc["tokens_today"] | 0u;

        state_->entryCount = 0;
        if (doc["entries"].is<JsonArray>()) {
            JsonArray es = doc["entries"];
            for (JsonVariant e : es) {
                if (state_->entryCount >= BuddyState::MAX_ENTRIES) break;
                copyStr(state_->entries[state_->entryCount],
                        sizeof(state_->entries[0]), e.as<const char*>());
                state_->entryCount++;
            }
        }

        if (doc["prompt"].is<JsonObject>()) {
            JsonObject p = doc["prompt"];
            state_->hasPrompt = true;
            copyStr(state_->promptId,   sizeof(state_->promptId),   p["id"]   | "");
            copyStr(state_->promptTool, sizeof(state_->promptTool), p["tool"] | "");
            copyStr(state_->promptHint, sizeof(state_->promptHint), p["hint"] | "");
        } else {
            state_->hasPrompt = false;
        }

        state_->lastSnapshotMs = millis();
        return;
    }

    // 其它: 忽略
}

void BuddyProtocol::sendLine(const char* s) {
    bleWrite((const uint8_t*)s, strlen(s));
    bleWrite((const uint8_t*)"\n", 1);
}

void BuddyProtocol::sendAck(const char* cmd, bool ok, const char* err) {
    JsonDocument doc;
    doc["ack"] = cmd;
    doc["ok"]  = ok;
    doc["n"]   = 0;
    if (err) doc["error"] = err;
    char out[128];
    serializeJson(doc, out, sizeof(out));
    sendLine(out);
}

void BuddyProtocol::sendStatus() {
    JsonDocument doc;
    doc["ack"] = "status";
    doc["ok"]  = true;
    JsonObject data = doc["data"].to<JsonObject>();
    data["name"] = state_->deviceName;
    data["sec"]  = state_->secure;
    JsonObject bat = data["bat"].to<JsonObject>();
    bat["pct"] = M5.Power.getBatteryLevel();
    bat["mV"]  = M5.Power.getBatteryVoltage();
    bat["usb"] = M5.Power.isCharging();
    JsonObject sys = data["sys"].to<JsonObject>();
    sys["up"]   = (uint32_t)(millis() / 1000);
    sys["heap"] = (uint32_t)ESP.getFreeHeap();
    JsonObject stats = data["stats"].to<JsonObject>();
    stats["appr"] = state_->apprCount;
    stats["deny"] = state_->denyCount;
    char out[256];
    serializeJson(doc, out, sizeof(out));
    sendLine(out);
}

void BuddyProtocol::sendPermission(bool approve) {
    if (!state_->hasPrompt) return;
    JsonDocument doc;
    doc["cmd"]      = "permission";
    doc["id"]       = state_->promptId;
    doc["decision"] = approve ? "once" : "deny";
    char out[128];
    serializeJson(doc, out, sizeof(out));
    sendLine(out);
    state_->hasPrompt = false;
}
```

注意：`sendStatus()` 用到 `M5.Power`，需要 `BuddyProtocol.cpp` 能解析 `M5` —— 它通过 `BleBridge.h` 链不到。在 `BuddyProtocol.cpp` 顶部 include 区加 `#include <M5Cardputer.h>`（紧跟 `#include <ArduinoJson.h>` 之后）。

- [ ] **Step 4: 编译验证**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3`
Expected: 编译通过。BuddyProtocol 还没被引用，只验语法 + ArduinoJson API 正确。

ArduinoJson 7.x API 提示：`JsonDocument doc;`（不再需要容量参数）、`doc["x"].is<T>()`、`doc["x"] | default`、`obj.to<JsonObject>()`、`deserializeJson` / `serializeJson` —— 上面代码已用 7.x 写法。

- [ ] **Step 5: 提交**

```bash
git add firmware/cardclaw/src/buddy/BuddyState.h firmware/cardclaw/src/buddy/BuddyProtocol.h firmware/cardclaw/src/buddy/BuddyProtocol.cpp
git commit -m "feat: add BuddyState model and BuddyProtocol JSON parser"
```

---

## Task 5: BuddyScene（4 状态功能面板）

**Files:**
- Create: `firmware/cardclaw/src/scenes/BuddyScene.h`
- Create: `firmware/cardclaw/src/scenes/BuddyScene.cpp`

cardclaw Scene。启 BLE、每帧 poll 协议、按 BuddyState 渲染 4 状态面板、y/n 输入。

- [ ] **Step 1: 写 BuddyScene.h**

写入 `firmware/cardclaw/src/scenes/BuddyScene.h`：

```cpp
// BuddyScene — Claude Desktop Buddy 功能场景。
// onEnter 启动 BLE (幂等);update 每帧 poll 协议 + 推导连接状态;
// draw 按 BuddyState 渲染 4 状态面板;onInput y/Enter 批准, n 拒绝。

#pragma once
#include "../core/Scene.h"
#include "../buddy/BuddyState.h"
#include "../buddy/BuddyProtocol.h"

class Storage;

class BuddyScene : public Scene {
public:
    explicit BuddyScene(Storage& storage);

    void onEnter() override;
    void update(uint32_t dt_ms) override;
    void draw(M5Canvas& canvas) override;
    void onInput(const InputEvent& e) override;

private:
    Storage&       storage_;
    BuddyState     state_;
    BuddyProtocol  protocol_;

    void deriveConn();                    // 按 BLE 状态 + 超时推导 state_.conn
};
```

- [ ] **Step 2: 写 BuddyScene.cpp**

写入 `firmware/cardclaw/src/scenes/BuddyScene.cpp`：

```cpp
#include "BuddyScene.h"
#include "../core/Input.h"
#include "../core/Storage.h"
#include "../buddy/BleBridge.h"
#include <M5Cardputer.h>
#include <M5GFX.h>

// BLE 只初始化一次,文件级 guard。BleBridge 内部状态也是全局,
// 所以 BuddyScene 被 SceneManager 反复 new/delete 不影响 BLE 链路。
static bool g_bleStarted = false;

static constexpr uint32_t SNAPSHOT_TIMEOUT_MS = 30000;
static const uint16_t HOT = 0xFA20;       // 红橙: 权限警示

BuddyScene::BuddyScene(Storage& storage) : storage_(storage) {}

void BuddyScene::onEnter() {
    protocol_.begin(&state_);
    state_.apprCount = storage_.getApprCount();
    state_.denyCount = storage_.getDenyCount();

    if (!g_bleStarted) {
        // 设备名 Claude-XXXX,XXXX 取 BT MAC 末两字节
        uint8_t mac[6] = {0};
        esp_read_mac(mac, ESP_MAC_BT);
        snprintf(state_.deviceName, sizeof(state_.deviceName),
                 "Claude-%02X%02X", mac[4], mac[5]);
        bleInit(state_.deviceName);
        g_bleStarted = true;
        Serial.printf("[buddy] ble started as %s\n", state_.deviceName);
    }
    markDirty();
}

void BuddyScene::deriveConn() {
    BuddyState::Conn prev = state_.conn;
    if (state_.bleInitFailed) {
        state_.conn = BuddyState::DISCONNECTED;
    } else if (blePasskey() != 0) {
        state_.passkey = blePasskey();
        state_.conn = BuddyState::PAIRING;
    } else if (bleConnected()) {
        // 30 秒没快照视为连接死 (spec §6)
        bool stale = state_.lastSnapshotMs != 0 &&
                     (millis() - state_.lastSnapshotMs) > SNAPSHOT_TIMEOUT_MS;
        state_.conn = stale ? BuddyState::DISCONNECTED : BuddyState::CONNECTED;
    } else {
        state_.conn = BuddyState::DISCONNECTED;
    }
    state_.secure = bleSecure();
    if (state_.conn != prev) markDirty();
}

void BuddyScene::update(uint32_t dt_ms) {
    (void)dt_ms;
    int beforePrompt = state_.hasPrompt ? 1 : 0;
    uint32_t beforeSnap = state_.lastSnapshotMs;

    protocol_.poll();
    deriveConn();

    // 收到新快照或 prompt 变化 → 重画
    if (state_.lastSnapshotMs != beforeSnap) markDirty();
    if ((state_.hasPrompt ? 1 : 0) != beforePrompt) markDirty();
    // PAIRING 时 passkey 可能刚出现
    if (state_.conn == BuddyState::PAIRING) markDirty();
}

void BuddyScene::onInput(const InputEvent& e) {
    if (!state_.hasPrompt) return;        // 只在有权限请求时响应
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

void BuddyScene::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    // 顶栏
    c.setTextSize(2);
    c.setTextColor(CYAN, BLACK);
    c.setCursor(8, 6);
    c.print("Buddy");
    c.setTextSize(1);
    if (state_.conn == BuddyState::CONNECTED) {
        c.setTextColor(GREEN, BLACK);
        c.setCursor(150, 4);
        c.print("connected");
        if (state_.secure) {
            c.setTextColor(0x7BEF, BLACK);
            c.setCursor(150, 16);
            c.print("[sec]");
        }
    }
    c.drawLine(0, 26, 240, 26, 0x4208);

    if (state_.conn == BuddyState::PAIRING) {
        c.setTextSize(1);
        c.setTextColor(WHITE, BLACK);
        c.setCursor(8, 40);
        c.println("pairing...");
        c.setTextSize(3);
        c.setTextColor(CYAN, BLACK);
        char pk[8];
        snprintf(pk, sizeof(pk), "%06lu", (unsigned long)state_.passkey);
        c.setCursor(40, 62);
        c.print(pk);
        c.setTextSize(1);
        c.setTextColor(0x7BEF, BLACK);
        c.setCursor(8, 108);
        c.print("enter this on desktop");
        clearDirty();
        return;
    }

    if (state_.conn == BuddyState::DISCONNECTED) {
        c.setTextSize(1);
        c.setTextColor(WHITE, BLACK);
        c.setCursor(8, 38);
        c.print("advertising as");
        c.setTextColor(CYAN, BLACK);
        c.setCursor(8, 52);
        c.print(state_.deviceName);
        c.setTextColor(0x7BEF, BLACK);
        c.setCursor(8, 78);
        c.println("open Claude Desktop:");
        c.setCursor(8, 90);
        c.println("Developer > Hardware Buddy");
        c.setCursor(8, 112);
        c.print("Esc to leave");
        clearDirty();
        return;
    }

    // CONNECTED
    c.setTextSize(1);
    if (state_.hasPrompt) {
        c.setTextColor(HOT, BLACK);
        c.setTextSize(2);
        c.setCursor(8, 34);
        c.print("! PERMISSION");
        c.setTextSize(1);
        c.setTextColor(WHITE, BLACK);
        c.setCursor(8, 56);
        c.print("tool: ");
        c.print(state_.promptTool);
        c.setTextColor(0xBDF7, BLACK);
        c.setCursor(8, 70);
        char hint[40];
        strncpy(hint, state_.promptHint, sizeof(hint) - 1);
        hint[sizeof(hint) - 1] = 0;
        c.print(hint);
        c.setTextColor(GREEN, BLACK);
        c.setCursor(8, 104);
        c.print("[y] approve");
        c.setTextColor(HOT, BLACK);
        c.setCursor(120, 104);
        c.print("[n] deny");
    } else {
        c.setTextColor(WHITE, BLACK);
        c.setCursor(8, 34);
        c.printf("sessions %d  run %d  wait %d",
                 state_.total, state_.running, state_.waiting);
        c.setCursor(8, 48);
        c.printf("tokens %lu  today %lu",
                 (unsigned long)state_.tokens,
                 (unsigned long)state_.tokensToday);
        c.drawLine(0, 62, 240, 62, 0x4208);
        c.setTextColor(0xBDF7, BLACK);
        for (int i = 0; i < state_.entryCount; i++) {
            c.setCursor(8, 70 + i * 12);
            char line[34];
            strncpy(line, state_.entries[i], sizeof(line) - 1);
            line[sizeof(line) - 1] = 0;
            c.print(line);
        }
    }
    clearDirty();
}
```

- [ ] **Step 3: 编译验证**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3`
Expected: 编译通过。BuddyScene 还没被工厂引用，只验语法。

- [ ] **Step 4: 提交**

```bash
git add firmware/cardclaw/src/scenes/BuddyScene.h firmware/cardclaw/src/scenes/BuddyScene.cpp
git commit -m "feat: add BuddyScene with 4-state functional panel"
```

---

## Task 6: SceneManager + cardclaw.ino 接线

**Files:**
- Modify: `firmware/cardclaw/src/core/SceneManager.h`
- Modify: `firmware/cardclaw/src/core/SceneManager.cpp`
- Modify: `firmware/cardclaw/cardclaw.ino`

把 BuddyScene 接进 SceneManager 工厂，让它能拿到 Storage。

- [ ] **Step 1: 改 SceneManager.h**

当前 `firmware/cardclaw/src/core/SceneManager.h` 的 `SceneId` 枚举是：

```cpp
enum class SceneId : uint8_t {
    HOME_SHELL = 0,
    DINO,
    SNAKE,
    G2048,
    AI_CHAT,
};
```

改为（加 `BUDDY`）：

```cpp
enum class SceneId : uint8_t {
    HOME_SHELL = 0,
    DINO,
    SNAKE,
    G2048,
    AI_CHAT,
    BUDDY,
};
```

并在 `class SceneManager` 的 `public:` 区，`bool empty() const ...` 那行之后加一个方法：

```cpp
    void setStorage(Storage* s) { storage_ = s; }
```

在 `private:` 区，`std::vector<Scene*> stack;` 那行之后加成员：

```cpp
    Storage* storage_ = nullptr;
```

并在文件顶部 `class Scene;` 等前向声明附近加 `class Storage;`。

- [ ] **Step 2: 改 SceneManager.cpp**

在 `firmware/cardclaw/src/core/SceneManager.cpp` 顶部 include 区，4 个 scene include 之后加：

```cpp
#include "../scenes/BuddyScene.h"
```

`createScene` 的 switch 当前是：

```cpp
Scene* SceneManager::createScene(SceneId id) {
    switch (id) {
        case SceneId::DINO:    return new DinoScene();
        case SceneId::SNAKE:   return new SnakeScene();
        case SceneId::G2048:   return new Game2048Scene();
        case SceneId::AI_CHAT: return new AIChatScene();
        case SceneId::HOME_SHELL:
            Serial.println("[manager] HOME_SHELL not creatable via factory");
            return nullptr;
    }
    return nullptr;
}
```

在 `AI_CHAT` case 之后、`HOME_SHELL` case 之前插入 `BUDDY` case：

```cpp
        case SceneId::BUDDY:
            if (!storage_) {
                Serial.println("[manager] BUDDY needs storage, not set");
                return nullptr;
            }
            return new BuddyScene(*storage_);
```

- [ ] **Step 3: 改 cardclaw.ino**

当前 `cardclaw.ino` 的 `setup()` 里有这段：

```cpp
    int lastPage = storage.getLastPage();
    Serial.printf("[home] starting at page %d\n", lastPage);

    manager.pushRoot(new HomeShellScene(manager, storage, lastPage));
```

在 `manager.pushRoot(...)` 之前插入一行 `manager.setStorage(&storage);`：

```cpp
    int lastPage = storage.getLastPage();
    Serial.printf("[home] starting at page %d\n", lastPage);

    manager.setStorage(&storage);
    manager.pushRoot(new HomeShellScene(manager, storage, lastPage));
```

- [ ] **Step 4: 编译验证**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3`
Expected: 编译通过。Sketch 体积会显著变大（BLE + ArduinoJson 现在都被 link）。若超分区上限，按 Task 1 的结论加 `:PartitionScheme=huge_app`。

- [ ] **Step 5: 提交**

```bash
git add firmware/cardclaw/src/core/SceneManager.h firmware/cardclaw/src/core/SceneManager.cpp firmware/cardclaw/cardclaw.ino
git commit -m "feat: wire BuddyScene into SceneManager factory with Storage access"
```

---

## Task 7: AISelectPage（AI 入口改 2 项列表）

**Files:**
- Rename: `firmware/cardclaw/src/pages/AIEntryPage.h` → `AISelectPage.h`
- Rename: `firmware/cardclaw/src/pages/AIEntryPage.cpp` → `AISelectPage.cpp`
- Modify: `firmware/cardclaw/src/pages/HomeShell.h`

AI 入口从单卡片变成 2 项列表（Buddy / Chat），与 GameSelectPage 同构。

- [ ] **Step 1: git mv 改名**

```bash
cd /Users/chen/Desktop/claude/cardclaw
git mv firmware/cardclaw/src/pages/AIEntryPage.h firmware/cardclaw/src/pages/AISelectPage.h
git mv firmware/cardclaw/src/pages/AIEntryPage.cpp firmware/cardclaw/src/pages/AISelectPage.cpp
```

- [ ] **Step 2: 完整重写 AISelectPage.h**

写入 `firmware/cardclaw/src/pages/AISelectPage.h`（覆盖 git mv 过来的旧内容）：

```cpp
// AISelectPage — HomeShellScene 的 AI 子 page。2 项列表:Buddy / Chat。
// 不是 Scene;只暴露 onInput + draw 给宿主调用。
// Enter 时通过 SceneManager push 对应 scene。

#pragma once
#include <stdint.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;
struct InputEvent;
class SceneManager;

class AISelectPage {
public:
    explicit AISelectPage(SceneManager& manager);

    void draw(M5Canvas& canvas);
    void onInput(const InputEvent& e);

    bool dirty() const { return dirty_; }
    void markDirty()   { dirty_ = true; }
    void clearDirty()  { dirty_ = false; }

private:
    SceneManager& manager;
    int  cursor = 0;            // 0=Buddy, 1=Chat
    bool dirty_ = true;
};
```

- [ ] **Step 3: 完整重写 AISelectPage.cpp**

写入 `firmware/cardclaw/src/pages/AISelectPage.cpp`：

```cpp
#include "AISelectPage.h"
#include "../core/Input.h"
#include "../core/SceneManager.h"
#include <M5GFX.h>

static const char* kItems[] = { "Buddy", "Chat" };
static const SceneId kIds[] = { SceneId::BUDDY, SceneId::AI_CHAT };
static constexpr int kCount = 2;

AISelectPage::AISelectPage(SceneManager& m) : manager(m) {}

void AISelectPage::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    c.setTextColor(CYAN, BLACK);
    c.setTextSize(2);
    c.setCursor(8, 6);
    c.println("AI");
    c.drawLine(0, 26, 240, 26, 0x4208);

    c.setTextSize(2);
    for (int i = 0; i < kCount; i++) {
        int y = 40 + i * 24;
        if (i == cursor) {
            c.setTextColor(BLACK, CYAN);
            c.fillRect(0, y - 2, 240, 24, CYAN);
            c.setCursor(8, y);
            c.print("> ");
            c.println(kItems[i]);
            c.setTextColor(CYAN, BLACK);
        } else {
            c.setTextColor(WHITE, BLACK);
            c.setCursor(8, y);
            c.print("  ");
            c.println(kItems[i]);
        }
    }

    c.setTextSize(1);
    c.setTextColor(0x7BEF, BLACK);
    c.setCursor(4, 120);
    c.print("Up/Dn select  Enter open  <-Game");

    clearDirty();
}

void AISelectPage::onInput(const InputEvent& e) {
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

- [ ] **Step 4: 改 HomeShell.h**

当前 `firmware/cardclaw/src/pages/HomeShell.h` 顶部有：

```cpp
#include "GameSelectPage.h"
#include "AIEntryPage.h"
```

改成：

```cpp
#include "GameSelectPage.h"
#include "AISelectPage.h"
```

当前 `private:` 区有成员声明：

```cpp
    GameSelectPage   gamePage;
    AIEntryPage      aiPage;
```

把 `AIEntryPage` 改成 `AISelectPage`：

```cpp
    GameSelectPage   gamePage;
    AISelectPage     aiPage;
```

`HomeShell.cpp` 不用改 —— 构造里 `aiPage(m)` 的调用形式不变（`AISelectPage(SceneManager&)` 与旧 `AIEntryPage(SceneManager&)` 同签名）。

- [ ] **Step 5: 编译验证**

Run: `arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw 2>&1 | tail -3`
Expected: 编译通过。

- [ ] **Step 6: 提交**

```bash
git add firmware/cardclaw/src/pages/AISelectPage.h firmware/cardclaw/src/pages/AISelectPage.cpp firmware/cardclaw/src/pages/HomeShell.h
git commit -m "feat: replace AIEntryPage with AISelectPage (Buddy/Chat 2-item list)"
```

---

## Task 8: 烧录 + 全链路验收

**Files:** 无（仅烧录 + 验证）

按 spec §7 的 11 条验收标准全跑一遍。Step 5-9 需 controller 跟用户交互（要用真的 Claude Desktop）。

- [ ] **Step 1: 编译 + 烧录**

```bash
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw
```
（Task 1 决定了 `huge_app` 就带分区后缀）
Expected: 编译 0 error，烧录 `Hash of data verified.`

- [ ] **Step 2: boot serial + heap 检查**

Run: `./.venv/bin/python tools/serial_capture.py --reset --seconds 5`
Expected 串口含 `=== cardclaw boot ===`、`[home] starting at page N`，无 `[E]` / panic / backtrace。

- [ ] **Step 3: 导航验收（验收 #3）**

请用户操作并目视确认：从 Game 屏按 `→`(Fn+/) 切到 AI 屏 → AI 屏显示 2 项列表 `Buddy` / `Chat` → 按 ↑↓(Fn+;/Fn+.) 光标在两项间移动 → 光标在 Chat 按 Enter 进 AIChat stub → Esc 退回 → 光标移到 Buddy。

- [ ] **Step 4: 进 BuddyScene + BLE 广播（验收 #4）**

用户在 AI 屏光标选 `Buddy` 按 Enter → 进 BuddyScene。

Run: `./.venv/bin/python tools/serial_capture.py --seconds 5`
Expected 串口含 `[buddy] ble started as Claude-XXXX` 和 `[ble] advertising as 'Claude-XXXX'`。

屏幕应显示 DISCONNECTED 状态面板（`advertising as Claude-XXXX` + `open Claude Desktop` 提示）。

让用户用手机/Mac 蓝牙扫描，确认能看到 `Claude-XXXX`。

- [ ] **Step 5: Claude Desktop 配对（验收 #5）**

引导用户：
1. Claude 桌面版 → `Help → Troubleshooting → Enable Developer Mode`
2. 菜单栏 `Developer → Open Hardware Buddy…`
3. 点 `Connect`，从扫描列表选 `Claude-XXXX`
4. Cardputer 屏幕进入 PAIRING 状态，显示 6 位 passkey
5. 在桌面端输入这 6 位码
6. 配对成功后 Cardputer 面板进 CONNECTED 状态，右上角显示 `connected` + `[sec]`

串口应有 `[ble] passkey NNNNNN`、`[ble] auth ok`。

- [ ] **Step 6: 会话状态（验收 #6）**

让用户在 Mac 上跑一个 Claude Code 会话。Cardputer 面板的 `sessions / run / wait` 和 `tokens` 应跟着变化。抓串口确认收到快照（可临时在 BuddyProtocol::handleLine 的快照分支加一行 Serial.print 调试，验证后移除 —— 或直接看屏幕变化）。

- [ ] **Step 7: 权限批准/拒绝（验收 #7）**

让用户在 Claude Code 里触发一个需要权限的工具调用（例如让 Claude 跑一个 shell 命令）。Cardputer 面板进权限请求状态（红橙 `! PERMISSION` + tool 名 + hint）。

- 用户在 Cardputer 按 `y` → 桌面端该工具调用被放行；面板回空闲状态。
- 再触发一次，用户按 `n` → 桌面端拒绝。

抓串口确认设备发出了 `{"cmd":"permission",...}`（可临时在 sendPermission 加调试）。

- [ ] **Step 8: status 响应 + 断连恢复（验收 #8 #9）**

- Hardware Buddy 窗口的统计面板应显示设备名、电量、appr/deny 计数。
- 关掉 Hardware Buddy 窗口（或关蓝牙）30+ 秒 → Cardputer 面板回 DISCONNECTED。
- 重新连接 → 恢复 CONNECTED（已配对过，不用再输 passkey）。

- [ ] **Step 9: 回归 + 串口洁净（验收 #10 #11）**

- 在 BuddyScene 按 `Esc` → 退回 AISelectPage（BLE 后台继续）。
- 验证 Game 模式仍正常：←/→ 切屏、进 stub 游戏、Esc 退回。
- 关机重开，NVS 记忆的 page 仍生效。
- 抓 6 秒串口，确认无 `[E]` / panic。

- [ ] **Step 10: 更新 README + 提交**

在 `README.md` 的「操作约定」表后面加一节：

```markdown
## Buddy 模式

AI → Buddy 进入 Claude Desktop Buddy。Cardputer 通过 BLE 连 Mac 上的
Claude 桌面版,显示会话状态和权限请求。

1. Claude 桌面版: Help → Troubleshooting → Enable Developer Mode
2. Developer → Open Hardware Buddy… → Connect → 选 Claude-XXXX
3. Cardputer 显示 6 位配对码,在桌面端输入
4. 权限请求出现时: y 批准 / n 拒绝
```

把「## 后续」一节里的「真做 AI Chat」那条更新为已知现状（Buddy 已实现，Chat 仍 stub）。

```bash
git add README.md
git commit -m "docs: document Buddy mode in README"
```

- [ ] **Step 11: 最终确认**

Run: `git log --oneline | head -10`
Expected: Task 1-8 的提交都在（约 8 个新 commit）。

---

## Self-Review

写完计划后对照 spec 自查：

### Spec coverage（spec 各节 → task 映射）

| Spec 章节 | 由哪个 Task 实现 |
|---|---|
| §2.1.1 AI 入口 2 项列表 | Task 7 |
| §2.1.2 移植 BleBridge | Task 3 |
| §2.1.3 BuddyProtocol | Task 4 |
| §2.1.4 BuddyScene 4 状态面板 | Task 5 |
| §2.1.5 协议覆盖（心跳/权限/time/owner/status/name/unpair） | Task 4（BuddyProtocol.cpp 各分支） |
| §3.2 文件清单 | Task 2-7 按文件创建/改动 |
| §3.2.1 BuddyScene 拿 Storage | Task 6（setStorage + 工厂 case） |
| §3.3 BuddyState 模型 | Task 4 Step 1 |
| §3.4 数据流 | Task 4 + Task 5（poll 在 update 里调） |
| §4 4 状态面板 + y/n 键位 | Task 5 |
| §5 BLE 生命周期（init-once 幂等） | Task 5（g_bleStarted guard） |
| §6 错误处理（解析失败/30s 超时/溢出/id 不符/未知 cmd） | Task 4（handleLine、sendAck unsupported）+ Task 5（deriveConn 超时） |
| §7 验收标准 11 条 | Task 8 Step 1-9 |
| §8 风险（flash 分区） | Task 1 |

### Placeholder scan

无 TBD/TODO。Task 1 的「分区方案 = 默认/huge_app」和 Task 3 Step 4 的「按编译器报错调整 BLE API」是真实的"在工具链上验证"步骤（同骨架 plan 的键映射发现 task），不是占位 —— 给了明确的判断标准和已知的两种可能形式。

### Type consistency

- `BuddyState` 字段（conn/secure/passkey/deviceName/total/running/waiting/msg/entries/entryCount/tokens/tokensToday/lastSnapshotMs/hasPrompt/promptId/promptTool/promptHint/apprCount/denyCount/epochTime/tzOffset/bleInitFailed）：Task 4 定义，Task 5 BuddyScene 消费，字段名一致。
- `BuddyState::Conn { DISCONNECTED, PAIRING, CONNECTED }`：Task 4 定义，Task 5 deriveConn/draw 用，一致。
- `BuddyProtocol::begin/poll/sendPermission`：Task 4 定义，Task 5 调用，签名一致。
- `bleInit/bleConnected/bleSecure/blePasskey/bleClearBonds/bleAvailable/bleRead/bleWrite`：Task 3 定义，Task 4（bleAvailable/bleRead/bleWrite/bleClearBonds）+ Task 5（bleInit/bleConnected/bleSecure/blePasskey）调用，一致。
- `BuddyScene(Storage&)`：Task 5 定义，Task 6 工厂 `new BuddyScene(*storage_)` 调用，一致。
- `SceneId::BUDDY`：Task 6 加入枚举，Task 7 AISelectPage `kIds[]` 引用，一致。
- `Storage::getApprCount/getDenyCount/incApprCount/incDenyCount`：Task 2 定义，Task 5 调用，一致。
- `SceneManager::setStorage(Storage*)`：Task 6 定义于 .h，Task 6 cardclaw.ino 调用，一致。
- `AISelectPage(SceneManager&)`：Task 7 定义，与旧 `AIEntryPage(SceneManager&)` 同签名，HomeShell.cpp 的 `aiPage(m)` 不用改 —— 一致。

无类型/签名不一致。
