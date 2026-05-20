// cardclaw — 应用骨架引导
// 本文件只做 M5 初始化和串口 banner;主循环逻辑在 Task 10 填实。

#include <M5Cardputer.h>

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);          // true = 启用键盘
    M5Cardputer.Display.setRotation(1);
    M5Cardputer.Display.fillScreen(BLACK);

    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== cardclaw boot ===");
}

void loop() {
    M5Cardputer.update();
    delay(50);
}
