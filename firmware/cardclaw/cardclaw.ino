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
