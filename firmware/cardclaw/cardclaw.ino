// cardclaw — 应用骨架最终装配
//
// 主循环模式: 固定时间步 (STEP_MS = 16) + 双缓冲 canvas
// 启动流程: M5 init → Storage.begin → Input.begin → 读 last_page
//          → 构造 HomeShellScene → pushRoot
// 主循环: setBareArrows → input.poll → 事件分发 → 固定步进 update
//        → scene dirty 或电量变化时 draw + 叠加电量图标 + pushSprite

#include <M5Cardputer.h>
#include "src/core/Input.h"
#include "src/core/Storage.h"
#include "src/core/SceneManager.h"
#include "src/core/BatteryWidget.h"
#include "src/pages/HomeShell.h"

static constexpr uint32_t STEP_MS = 16;       // ≈62.5 fps target

static M5Canvas     canvas(&M5Cardputer.Display);
static Input        input;
static Storage      storage;
static SceneManager  manager;
static BatteryWidget battery;
static uint32_t      lastTick = 0;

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

    manager.setStorage(&storage);
    manager.pushRoot(new HomeShellScene(manager, storage, lastPage));
    lastTick = millis();
}

void loop() {
    M5Cardputer.update();
    input.setBareArrows(!manager.topWantsTextInput());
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

    bool sceneDirty = manager.dirty();
    bool battDirty  = battery.poll();
    bool showBatt   = manager.topWantsBatteryOverlay();
    if (sceneDirty) manager.draw(canvas);
    // 重画条件:scene 自己脏,或者电池可见且电量变了。
    // BuddyScene 等隐藏电池的场景下 battDirty 不再触发 pushSprite。
    if (sceneDirty || (showBatt && battDirty)) {
        if (showBatt) battery.draw(canvas);  // 叠在 scene 之上
        canvas.pushSprite(0, 0);
    }
}
