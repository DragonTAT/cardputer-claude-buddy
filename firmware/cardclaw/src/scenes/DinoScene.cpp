#include "DinoScene.h"
#include <M5GFX.h>

void DinoScene::draw(M5Canvas& canvas) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(3);
    canvas.setCursor(70, 30);
    canvas.println("Dino");
    canvas.setTextSize(1);
    canvas.setTextColor(WHITE, BLACK);
    canvas.setCursor(40, 80);
    canvas.println("stub - real game later");
    canvas.setTextColor(0x7BEF, BLACK);    // 灰
    canvas.setCursor(60, 110);
    canvas.println("ESC to back");
    clearDirty();
}
