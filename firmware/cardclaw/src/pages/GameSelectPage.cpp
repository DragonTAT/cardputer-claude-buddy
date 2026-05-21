#include "GameSelectPage.h"
#include "../core/Input.h"
#include "../core/SceneManager.h"
#include <M5GFX.h>

static const char* kItems[] = { "Dino", "Snake", "2048" };
static const SceneId kIds[] = { SceneId::DINO, SceneId::SNAKE, SceneId::G2048 };
static constexpr int kCount = 3;

GameSelectPage::GameSelectPage(SceneManager& m) : manager(m) {}

void GameSelectPage::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    // 顶部标题
    c.setTextColor(GREEN, BLACK);
    c.setTextSize(2);
    c.setCursor(8, 6);
    c.println("Game");
    c.drawLine(0, 26, 240, 26, 0x4208);   // 暗灰分割线

    // 列表
    c.setTextSize(2);
    for (int i = 0; i < kCount; i++) {
        int y = 36 + i * 22;
        if (i == cursor) {
            c.setTextColor(BLACK, GREEN);
            c.fillRect(0, y - 2, 240, 22, GREEN);
            c.setCursor(8, y);
            c.print("> ");
            c.println(kItems[i]);
            c.setTextColor(GREEN, BLACK);
        } else {
            c.setTextColor(WHITE, BLACK);
            c.setCursor(8, y);
            c.print("  ");
            c.println(kItems[i]);
        }
    }

    // 底栏提示
    c.setTextSize(1);
    c.setTextColor(0x7BEF, BLACK);
    c.setCursor(4, 120);
    c.print("Up/Dn select  Enter run  ->AI");

    clearDirty();
}

void GameSelectPage::onInput(const InputEvent& e) {
    switch (e.key) {
        case Key::UP:
            cursor = (cursor - 1 + kCount) % kCount;
            markDirty();
            break;
        case Key::DOWN:
            cursor = (cursor + 1) % kCount;
            markDirty();
            break;
        case Key::ENTER:
            manager.push(kIds[cursor]);
            break;
        default:
            break;
    }
}
