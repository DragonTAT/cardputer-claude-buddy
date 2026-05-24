#include "BuddyPetCommon.h"
#include <M5GFX.h>
#include <string.h>

// 几何 —— 跟官方 buddy.cpp 一致
const int BUDDY_X_CENTER  = 67;
const int BUDDY_CANVAS_W  = 135;
const int BUDDY_Y_BASE    = 30;
const int BUDDY_Y_OVERLAY = 6;
const int BUDDY_CHAR_W    = 6;
const int BUDDY_CHAR_H    = 8;

// 颜色 —— 跟官方 buddy.cpp 一致 (RGB565)
const uint16_t BUDDY_BG     = 0x0000;
const uint16_t BUDDY_HEART  = 0xF810;
const uint16_t BUDDY_DIM    = 0x8410;
const uint16_t BUDDY_YEL    = 0xFFE0;
const uint16_t BUDDY_WHITE  = 0xFFFF;
const uint16_t BUDDY_CYAN   = 0x07FF;
const uint16_t BUDDY_GREEN  = 0x07E0;
const uint16_t BUDDY_PURPLE = 0xA01F;
const uint16_t BUDDY_RED    = 0xF800;
const uint16_t BUDDY_BLUE   = 0x041F;

static M5Canvas* _tgt = nullptr;

void buddyBindCanvas(M5Canvas* c) { _tgt = c; }

void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff) {
    if (!_tgt) return;
    int len = strlen(line);
    int w = len * BUDDY_CHAR_W;
    int x = BUDDY_X_CENTER - w / 2 + xOff;
    _tgt->setTextColor(color, BUDDY_BG);
    _tgt->setCursor(x, yPx);
    for (int i = 0; i < len; i++) _tgt->print(line[i]);
}

void buddyPrintSprite(const char* const* lines, uint8_t nLines, int yOffset, uint16_t color, int xOff) {
    if (!_tgt) return;
    _tgt->setTextSize(1);
    for (uint8_t i = 0; i < nLines; i++) {
        buddyPrintLine(lines[i], BUDDY_Y_BASE + yOffset + i * BUDDY_CHAR_H, color, xOff);
    }
}

void buddySetCursor(int x, int y) {
    if (!_tgt) return;
    _tgt->setCursor(x, y);
}

void buddySetColor(uint16_t fg) {
    if (!_tgt) return;
    _tgt->setTextColor(fg, BUDDY_BG);
}

void buddyPrint(const char* s) {
    if (!_tgt) return;
    _tgt->setTextSize(1);
    _tgt->print(s);
}

void buddyClearArea() {
    if (!_tgt) return;
    _tgt->fillRect(0, 0, BUDDY_CANVAS_W,
                   BUDDY_Y_BASE + 5 * BUDDY_CHAR_H + 12, BUDDY_BG);
}
