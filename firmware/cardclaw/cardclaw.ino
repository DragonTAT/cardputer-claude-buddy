// cardclaw — Task 5: 加 Storage 临时调试

#include <M5Cardputer.h>
#include "src/core/Input.h"
#include "src/core/Storage.h"

static M5Canvas canvas(&M5Cardputer.Display);
static Input    input;
static Storage  storage;

static void drawBootScreen(int lastPage) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(2);
    canvas.setCursor(60, 20);
    canvas.println("cardclaw");
    canvas.setTextColor(WHITE, BLACK);
    canvas.setTextSize(1);
    canvas.setCursor(20, 60);
    canvas.printf("last_page = %d", lastPage);
    canvas.setCursor(20, 80);
    canvas.println("press 1 -> game, 2 -> ai");
    canvas.setCursor(20, 100);
    canvas.println("then reset, see persist");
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

    storage.begin();
    int lp = storage.getLastPage();
    Serial.printf("[storage] last_page read: %d\n", lp);

    input.begin();
    drawBootScreen(lp);
}

void loop() {
    M5Cardputer.update();
    input.poll();

    InputEvent e;
    while (input.next(e)) {
        Serial.printf("[input] key=%s ch=%d mods=0x%02x\n",
                      keyName(e.key), (int)e.ch, e.mods);

        if (e.key == Key::CHAR && e.ch == '1') {
            storage.setLastPage(0);
            Serial.println("[storage] wrote last_page=0");
        }
        if (e.key == Key::CHAR && e.ch == '2') {
            storage.setLastPage(1);
            Serial.println("[storage] wrote last_page=1");
        }
    }
    delay(20);
}
