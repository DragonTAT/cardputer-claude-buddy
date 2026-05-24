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
    statsBegin(&storage_);
    buddyPetBegin(&storage_);
    state_.level       = stats().level;
    state_.tokensTotal = stats().tokens;
    state_.lastInputMs = millis();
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

// ---- V2 视图绘制 ----

static const uint16_t COL_DIM   = 0x7BEF;
static const uint16_t COL_BODY  = 0xBDF7;
// HOT is already defined as 0xFA20 at top of file from V1.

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
