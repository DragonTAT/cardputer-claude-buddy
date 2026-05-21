#include "AIEntryPage.h"
#include "../core/Input.h"
#include "../core/SceneManager.h"
#include <M5GFX.h>

AIEntryPage::AIEntryPage(SceneManager& m) : manager(m) {}

void AIEntryPage::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    // 顶部标题
    c.setTextColor(CYAN, BLACK);
    c.setTextSize(2);
    c.setCursor(8, 6);
    c.println("AI");
    c.drawLine(0, 26, 240, 26, 0x4208);

    // 中央卡片
    c.drawRoundRect(70, 45, 100, 50, 6, CYAN);
    c.setTextSize(2);
    c.setTextColor(CYAN, BLACK);
    c.setCursor(95, 58);
    c.println("AI");
    c.setTextSize(1);
    c.setTextColor(WHITE, BLACK);
    c.setCursor(82, 80);
    c.println("(stub)");

    // 底栏
    c.setTextSize(1);
    c.setTextColor(0x7BEF, BLACK);
    c.setCursor(4, 120);
    c.print("Enter open    <-Game");

    clearDirty();
}

void AIEntryPage::onInput(const InputEvent& e) {
    if (e.key == Key::ENTER) {
        manager.push(SceneId::AI_CHAT);
    }
}
