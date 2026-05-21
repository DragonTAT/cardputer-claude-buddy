#include "AISelectPage.h"
#include "../core/Input.h"
#include "../core/SceneManager.h"
#include <M5GFX.h>

static const char* kItems[] = { "Buddy", "Chat" };
static const SceneId kIds[] = { SceneId::BUDDY, SceneId::AI_CHAT };
static constexpr int kCount = 2;

AISelectPage::AISelectPage(SceneManager& m) : manager(m) {}

void AISelectPage::draw(M5Canvas& c) {
    c.fillScreen(BLACK);

    c.setTextColor(CYAN, BLACK);
    c.setTextSize(2);
    c.setCursor(8, 6);
    c.println("AI");
    c.drawLine(0, 26, 240, 26, 0x4208);

    c.setTextSize(2);
    for (int i = 0; i < kCount; i++) {
        int y = 40 + i * 24;
        if (i == cursor) {
            c.setTextColor(BLACK, CYAN);
            c.fillRect(0, y - 2, 240, 24, CYAN);
            c.setCursor(8, y);
            c.print("> ");
            c.println(kItems[i]);
            c.setTextColor(CYAN, BLACK);
        } else {
            c.setTextColor(WHITE, BLACK);
            c.setCursor(8, y);
            c.print("  ");
            c.println(kItems[i]);
        }
    }

    c.setTextSize(1);
    c.setTextColor(0x7BEF, BLACK);
    c.setCursor(4, 120);
    c.print("Up/Dn select  Enter open  <-Game");

    clearDirty();
}

void AISelectPage::onInput(const InputEvent& e) {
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
