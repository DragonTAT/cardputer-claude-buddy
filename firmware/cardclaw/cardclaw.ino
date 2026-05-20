// cardclaw — 应用骨架引导
// Task 2: 加 M5Canvas 双缓冲

#include <M5Cardputer.h>

static M5Canvas canvas(&M5Cardputer.Display);

static void drawBootScreen() {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(2);
    canvas.setCursor(60, 30);
    canvas.println("cardclaw");
    canvas.setTextColor(WHITE, BLACK);
    canvas.setTextSize(1);
    canvas.setCursor(40, 70);
    canvas.println("skeleton booting...");
    canvas.pushSprite(0, 0);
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
    Serial.printf("display: %dx%d\n",
                  M5Cardputer.Display.width(),
                  M5Cardputer.Display.height());

    drawBootScreen();
}

void loop() {
    M5Cardputer.update();
    delay(50);
}
