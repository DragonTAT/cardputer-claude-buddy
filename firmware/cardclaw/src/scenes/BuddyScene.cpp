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
    M5.Display.setBrightness(20 + buddyBrightness() * 20);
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

// ---- PET view helpers ----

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
    (void)s;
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

// ---- INFO view helpers ----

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
    char b[32];
    snprintf(b, sizeof(b), "sessions %u", s.total);
    c.setCursor(4, y); c.print(b); y += 10;
    snprintf(b, sizeof(b), "running  %u", s.running);
    c.setCursor(4, y); c.print(b); y += 10;
    snprintf(b, sizeof(b), "waiting  %u", s.waiting);
    c.setCursor(4, y); c.print(b); y += 10;
    y += 4;
    snprintf(b, sizeof(b), "tokens   %lu", (unsigned long)s.tokens);
    c.setCursor(4, y); c.print(b); y += 10;
    snprintf(b, sizeof(b), "today    %lu", (unsigned long)s.tokensToday);
    c.setCursor(4, y); c.print(b); y += 10;
    y += 4;
    uint32_t age = (millis() - s.lastSnapshotMs) / 1000;
    snprintf(b, sizeof(b), "last     %lus", (unsigned long)age);
    c.setCursor(4, y); c.print(b); y += 10;
}

static void drawInfoDevice(M5Canvas& c) {
    infoHeader(c, "DEVICE", 3);
    c.setTextSize(1);
    c.setTextColor(COL_DIM, BLACK);
    int y = 32;
    char b[32];
    snprintf(b, sizeof(b), "bat   %d%%", M5.Power.getBatteryLevel());
    c.setCursor(4, y); c.print(b); y += 10;
    snprintf(b, sizeof(b), "mV    %d", M5.Power.getBatteryVoltage());
    c.setCursor(4, y); c.print(b); y += 10;
    uint32_t up = millis() / 1000;
    snprintf(b, sizeof(b), "up    %luh%02lum", (unsigned long)(up/3600), (unsigned long)((up/60)%60));
    c.setCursor(4, y); c.print(b); y += 10;
    snprintf(b, sizeof(b), "heap  %luKB", (unsigned long)(ESP.getFreeHeap() / 1024));
    c.setCursor(4, y); c.print(b); y += 10;
    snprintf(b, sizeof(b), "bri   %u/4", buddyBrightness());
    c.setCursor(4, y); c.print(b); y += 10;
    snprintf(b, sizeof(b), "snd   %s", buddySoundOn() ? "on" : "off");
    c.setCursor(4, y); c.print(b); y += 10;
    if (ownerName()[0]) {
        snprintf(b, sizeof(b), "owner %s", ownerName());
        c.setCursor(4, y); c.print(b); y += 10;
    }
}

static void drawInfoBluetooth(M5Canvas& c, const BuddyState& s) {
    infoHeader(c, "BLUETOOTH", 4);
    c.setTextSize(1);
    c.setTextColor(COL_DIM, BLACK);
    int y = 32;
    char b[64];
    snprintf(b, sizeof(b), "name   %s", s.deviceName);
    c.setCursor(4, y); c.print(b); y += 10;
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_BT);
    char macbuf[20];
    snprintf(macbuf, sizeof(macbuf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    snprintf(b, sizeof(b), "mac    %s", macbuf);
    c.setCursor(4, y); c.print(b); y += 10;
    y += 4;
    if (s.conn == BuddyState::CONNECTED) {
        c.setTextColor(GREEN, BLACK);
        snprintf(b, sizeof(b), "link   %s", s.secure ? "secure" : "open");
        c.setCursor(4, y); c.print(b); y += 10;
    } else {
        c.setTextColor(HOT, BLACK);
        c.setCursor(4, y); c.print("link   off"); y += 10;
        c.setTextColor(COL_DIM, BLACK);
        y += 4;
        c.setCursor(4, y); c.print(" Claude Desktop:"); y += 10;
        c.setCursor(4, y); c.print(" Dev > Hardware"); y += 10;
        c.setCursor(4, y); c.print(" Buddy > Connect"); y += 10;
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
