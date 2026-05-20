// cardclaw — Task 4: 加 Input 临时调试

#include <M5Cardputer.h>
#include "src/core/Input.h"

static M5Canvas canvas(&M5Cardputer.Display);
static Input    input;

static void drawBootScreen() {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(2);
    canvas.setCursor(60, 30);
    canvas.println("cardclaw");
    canvas.setTextColor(WHITE, BLACK);
    canvas.setTextSize(1);
    canvas.setCursor(20, 70);
    canvas.println("Task 4: input test");
    canvas.setCursor(20, 90);
    canvas.println("press keys, see serial");
    canvas.pushSprite(0, 0);
}

static const char* keyName(Key k) {
    switch (k) {
        case Key::NONE:  return "NONE";
        case Key::LEFT:  return "LEFT";
        case Key::RIGHT: return "RIGHT";
        case Key::UP:    return "UP";
        case Key::DOWN:  return "DOWN";
        case Key::ENTER: return "ENTER";
        case Key::ESC:   return "ESC";
        case Key::DEL:   return "DEL";
        case Key::CHAR:  return "CHAR";
        case Key::OTHER: return "OTHER";
    }
    return "?";
}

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

    input.begin();
    drawBootScreen();

    Serial.println("[input] press keys to test mapping");
}

void loop() {
    M5Cardputer.update();
    input.poll();

    InputEvent e;
    while (input.next(e)) {
        Serial.printf("[input] key=%s ch=%d mods=0x%02x\n",
                      keyName(e.key), (int)e.ch, e.mods);
    }
    delay(20);
}
