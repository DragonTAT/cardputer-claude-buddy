#include "Game2048Scene.h"
#include "../core/Input.h"
#include "../core/Storage.h"
#include <M5GFX.h>
#include <Arduino.h>

// ---- 布局常量 ----
static constexpr int TOP_BAR_H  = 16;
static constexpr int GX         = 4;      // grid left margin
static constexpr int GY         = TOP_BAR_H;
static constexpr int GAP        = 2;
static constexpr int TILE_W     = 55;     // (240 - 2*4 - 3*2) / 4
static constexpr int TILE_H     = 27;     // (135 - 16 - 3*2) / 4
static constexpr int COL_CELL   = TILE_W + GAP;   // 57
static constexpr int ROW_CELL   = TILE_H + GAP;   // 29

// ---- 颜色 (RGB565) ----
static constexpr uint16_t C_BG    = 0x0841;  // 背景深灰
static constexpr uint16_t C_TBAR  = 0x10A2;  // 顶栏背景
static constexpr uint16_t C_EMPTY = 0x18C3;  // 空格子

Game2048Scene::Game2048Scene(Storage& storage)
    : storage_(storage), score_(0), best_(0),
      won_(false), over_(false), shownWin_(false) {
    for (auto& v : board_) v = 0;
}

void Game2048Scene::onEnter() {
    best_ = storage_.getBest2048();
    reset();
}

void Game2048Scene::reset() {
    for (auto& v : board_) v = 0;
    score_ = 0;
    won_ = false;
    over_ = false;
    shownWin_ = false;
    spawn();
    spawn();
    markDirty();
}

// ---- 滑动一行 (向左合并) ----
bool Game2048Scene::slideLine(uint8_t& a, uint8_t& b, uint8_t& c, uint8_t& d,
                              uint32_t& sc) {
    uint8_t line[4] = {a, b, c, d};
    uint8_t out[4] = {0, 0, 0, 0};
    int oi = 0;
    int si = 0;

    // 压缩非零
    while (si < 4 && line[si] == 0) si++;
    while (si < 4) {
        int cur = line[si++];
        // 跳过中间的零
        while (si < 4 && line[si] == 0) si++;
        if (si < 4 && line[si] == cur) {
            // 合并
            out[oi++] = cur + 1;
            sc += (uint32_t)1 << (cur + 1);
            si++;
        } else {
            out[oi++] = cur;
        }
        while (si < 4 && line[si] == 0) si++;
    }

    if (out[0] == a && out[1] == b && out[2] == c && out[3] == d)
        return false;

    a = out[0]; b = out[1]; c = out[2]; d = out[3];
    return true;
}

// dx: -1=左 +1=右  dy: -1=上 +1=下
bool Game2048Scene::slide(int dx, int dy) {
    bool moved = false;

    for (int i = 0; i < 4; i++) {
        uint8_t a, b, c, d;
        if (dy == 0) {
            // 水平: 取第 i 行
            a = board_[i * 4 + 0];
            b = board_[i * 4 + 1];
            c = board_[i * 4 + 2];
            d = board_[i * 4 + 3];
        } else {
            // 垂直: 取第 i 列
            a = board_[0 * 4 + i];
            b = board_[1 * 4 + i];
            c = board_[2 * 4 + i];
            d = board_[3 * 4 + i];
        }

        // 右/下: 先翻转
        if (dx > 0 || dy > 0) { uint8_t t = a; a = d; d = t;
                                 t = b; b = c; c = t; }

        if (slideLine(a, b, c, d, score_)) moved = true;

        // 右/下: 再翻转回来
        if (dx > 0 || dy > 0) { uint8_t t = a; a = d; d = t;
                                 t = b; b = c; c = t; }

        if (dy == 0) {
            board_[i * 4 + 0] = a;
            board_[i * 4 + 1] = b;
            board_[i * 4 + 2] = c;
            board_[i * 4 + 3] = d;
        } else {
            board_[0 * 4 + i] = a;
            board_[1 * 4 + i] = b;
            board_[2 * 4 + i] = c;
            board_[3 * 4 + i] = d;
        }
    }

    if (moved) {
        spawn();
        if (score_ > best_) {
            best_ = score_;
            storage_.setBest2048(best_);
        }
        // 检查 2048
        if (!won_) {
            for (auto v : board_) {
                if (v >= 11) { won_ = true; break; }   // 2^11 = 2048
            }
        }
        if (!canMove()) over_ = true;
        markDirty();
    }

    return moved;
}

void Game2048Scene::spawn() {
    // 收集空格
    uint8_t empty[16];
    int n = 0;
    for (int i = 0; i < 16; i++) {
        if (board_[i] == 0) empty[n++] = i;
    }
    if (n == 0) return;
    int idx = empty[random(n)];
    board_[idx] = (random(10) < 9) ? 1 : 2;    // 90% "2", 10% "4"
}

bool Game2048Scene::canMove() const {
    for (int i = 0; i < 16; i++) {
        if (board_[i] == 0) return true;
    }
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            uint16_t v = board_[r * 4 + c];
            if (c < 3 && v == board_[r * 4 + c + 1]) return true;
            if (r < 3 && v == board_[(r + 1) * 4 + c]) return true;
        }
    }
    return false;
}

// ---- 输入 ----
void Game2048Scene::onInput(const InputEvent& e) {
    if (over_ || (won_ && !shownWin_)) {
        // game over 或刚获胜: 任意键重来
        if (e.key == Key::NONE) return;
        reset();
        return;
    }

    int dx = 0, dy = 0;
    switch (e.key) {
        case Key::LEFT:  dx = -1; break;
        case Key::RIGHT: dx = +1; break;
        case Key::UP:    dy = -1; break;
        case Key::DOWN:  dy = +1; break;
        default: return;
    }
    slide(dx, dy);
}

// ---- 绘图 ----
uint16_t Game2048Scene::tileColor(uint16_t val) const {
    switch (val) {
        case  0: return C_EMPTY;
        case  1: return 0xC618;   // 2    浅灰白
        case  2: return 0xECC8;   // 4    米色
        case  3: return 0xFD20;   // 8    橙色
        case  4: return 0xF980;   // 16   红橙
        case  5: return 0xF100;   // 32   红色
        case  6: return 0xF800;   // 64   亮红
        case  7: return 0xFE00;   // 128  金黄
        case  8: return 0xFFE0;   // 256  亮黄
        case  9: return 0xAFE0;   // 512  青绿
        case 10: return 0x07FF;   // 1024 青色
        default: return 0x07FF;   // 2048+ 青色
    }
}

uint16_t Game2048Scene::tileTextColor(uint16_t val) const {
    // 浅色背景用深色字
    if (val <= 2) return 0x2104;   // 深灰
    return 0xFFFF;                 // 白
}

void Game2048Scene::drawTile(M5Canvas& c, int x, int y, int w, int h,
                             uint16_t val) {
    uint16_t bg = tileColor(val);
    c.fillRoundRect(x, y, w, h, 3, bg);

    if (val == 0) return;

    c.setTextColor(tileTextColor(val), bg);
    uint32_t num = (uint32_t)1 << val;

    // 根据数字位数调整字号和居中
    int digits = (num >= 1000) ? 4 : (num >= 100) ? 3 : (num >= 10) ? 2 : 1;
    int fs = (digits >= 3) ? 2 : 3;
    c.setTextSize(fs);

    int cw = 6 * fs;         // 字符宽
    int ch = 8 * fs;         // 字符高
    int tw = digits * cw;
    int tx = x + (w - tw) / 2;
    int ty = y + (h - ch) / 2;
    c.setCursor(tx, ty);
    c.print(num);
}

void Game2048Scene::draw(M5Canvas& c) {
    c.fillScreen(C_BG);

    // ---- 顶栏 ----
    c.fillRoundRect(2, 2, 236, TOP_BAR_H - 2, 3, C_TBAR);
    c.setTextSize(1);
    c.setTextColor(0xBDF7, C_TBAR);
    c.setCursor(8, 6);
    c.print("SCORE:");
    c.setTextColor(0xFFFF, C_TBAR);
    c.print(score_);
    c.setTextColor(0xBDF7, C_TBAR);
    c.setCursor(140, 6);
    c.print("BEST:");
    c.setTextColor(0xFFE0, C_TBAR);
    c.print(best_);

    // ---- 网格 ----
    for (int r = 0; r < 4; r++) {
        for (int col = 0; col < 4; col++) {
            int x = GX + col * COL_CELL;
            int y = GY + r * ROW_CELL;
            drawTile(c, x, y, TILE_W, TILE_H, board_[r * 4 + col]);
        }
    }

    // ---- 覆盖层: game over / you win ----
    if (over_ || (won_ && !shownWin_)) {
        shownWin_ = true;

        // 半透明遮罩
        for (int py = GY; py < GY + 4 * ROW_CELL; py += 2) {
            for (int px = GX; px < GX + 4 * COL_CELL; px += 2) {
                c.drawPixel(px, py, 0x0000);
            }
        }

        const char* title = over_ ? "GAME OVER" : "YOU WIN!";
        uint16_t tc = over_ ? 0xF100 : 0xFFE0;
        c.setTextSize(2);
        c.setTextColor(tc, 0x0000);
        int tw = strlen(title) * 12;
        c.setCursor((240 - tw) / 2, 55);
        c.print(title);

        c.setTextSize(1);
        c.setTextColor(0xFFFF, 0x0000);
        c.setCursor(45, 80);
        c.printf("score: %lu", (unsigned long)score_);
        c.setCursor(50, 100);
        c.setTextColor(0x7BEF, 0x0000);
        c.print("any key to retry");
    }

    clearDirty();
}
