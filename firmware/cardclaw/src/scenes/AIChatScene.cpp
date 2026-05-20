#include "AIChatScene.h"
#include <M5GFX.h>

void AIChatScene::draw(M5Canvas& canvas) {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(CYAN, BLACK);
    canvas.setTextSize(3);
    canvas.setCursor(60, 30);
    canvas.println("AI Chat");
    canvas.setTextSize(1);
    canvas.setTextColor(WHITE, BLACK);
    canvas.setCursor(40, 80);
    canvas.println("coming soon...");
    canvas.setTextColor(0x7BEF, BLACK);
    canvas.setCursor(60, 110);
    canvas.println("ESC to back");
    clearDirty();
}
