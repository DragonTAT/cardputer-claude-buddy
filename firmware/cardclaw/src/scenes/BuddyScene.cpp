#include "BuddyScene.h"
#include "../core/Input.h"
#include "../core/Storage.h"
#include "../buddy/BleBridge.h"
#include "../buddy/BuddyPet.h"
#include <M5Cardputer.h>
#include <M5GFX.h>
#include <esp_mac.h>
#include <string.h>

// BLE 只初始化一次,文件级 guard。BleBridge 内部状态也是全局,
// 所以 BuddyScene 被 SceneManager 反复 new/delete 不影响 BLE 链路。
static bool g_bleStarted = false;
static char g_bleDeviceName[20] = "Claude";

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
        snprintf(g_bleDeviceName, sizeof(g_bleDeviceName),
                 "Claude-%02X%02X", mac[4], mac[5]);
        bleInit(g_bleDeviceName);
        g_bleStarted = true;
        Serial.printf("[buddy] ble started as %s\n", g_bleDeviceName);
    }
    strncpy(state_.deviceName, g_bleDeviceName, sizeof(state_.deviceName) - 1);
    state_.deviceName[sizeof(state_.deviceName) - 1] = 0;
    buddyPetBegin(&storage_);
    markDirty();
}

void BuddyScene::deriveConn() {
    BuddyState::Conn prev = state_.conn;
    if (blePasskey() != 0) {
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
    if (approve) {
        storage_.incApprCount();
        state_.apprCount++;
    } else {
        storage_.incDenyCount();
        state_.denyCount++;
    }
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
        // V2 spike: 渲染 pet 到屏幕左半幅
        buddyRender(&c, 1);  // 1 = IDLE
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
