#include "SnakeScene.h"
#include <M5GFX.h>

void SnakeScene::draw(M5Canvas& canvas) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(GREEN, BLACK);
    canvas.setTextSize(3);
    canvas.setCursor(60, 30);
    canvas.println("Snake");
    canvas.setTextSize(1);
    canvas.setTextColor(WHITE, BLACK);
    canvas.setCursor(40, 80);
    canvas.println("stub - real game later");
    canvas.setTextColor(0x7BEF, BLACK);
    canvas.setCursor(60, 110);
    canvas.println("ESC to back");
    clearDirty();
}
