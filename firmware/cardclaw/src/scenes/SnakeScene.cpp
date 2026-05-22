#include "SnakeScene.h"
#include "../core/Input.h"
#include <M5GFX.h>
#include <Arduino.h>

// ---- 布局 ----
static constexpr int TOP_BAR_H = 16;
static constexpr int CELL      = 8;
static constexpr int GX        = 0;
static constexpr int GY        = TOP_BAR_H;

// ---- 颜色 (RGB565) ----
static constexpr uint16_t C_BG     = 0x0000;   // 黑色背景
static constexpr uint16_t C_TBAR   = 0x10A2;   // 顶栏
static constexpr uint16_t C_SNAKE  = 0x07E0;   // 蛇身 绿色
static constexpr uint16_t C_HEAD   = 0xFFE0;   // 蛇头 黄色
static constexpr uint16_t C_FOOD   = 0xF800;   // 食物 红色
static constexpr uint16_t C_GRID   = 0x0841;   // 网格线 深灰

void SnakeScene::onEnter() {
    best_ = 0;
    reset();
}

void SnakeScene::reset() {
    len_ = 3;
    int cx = COLS / 2, cy = ROWS / 2;
    for (int i = 0; i < len_; i++) {
        body_[i] = {(int8_t)(cx - i), (int8_t)cy};
    }
    dir_    = {1, 0};
    nextDir_= {1, 0};
    score_  = 0;
    stepMs_ = 180;
    accum_  = 0;
    over_   = false;
    started_= false;
    spawnFood();
    markDirty();
}

void SnakeScene::spawnFood() {
    // 随机找一个不与蛇身重叠的位置
    for (int attempt = 0; attempt < 200; attempt++) {
        int x = random(COLS);
        int y = random(ROWS);
        if (!contains(x, y)) {
            food_ = {(int8_t)x, (int8_t)y};
            return;
        }
    }
    // fallback: 线性扫描
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            if (!contains(x, y)) {
                food_ = {(int8_t)x, (int8_t)y};
                return;
            }
        }
    }
}

bool SnakeScene::contains(int x, int y) const {
    for (int i = 0; i < len_; i++) {
        if (body_[i].x == x && body_[i].y == y) return true;
    }
    return false;
}

void SnakeScene::step() {
    dir_ = nextDir_;

    Pt head = body_[0];
    int nx = (head.x + dir_.x + COLS) % COLS;
    int ny = (head.y + dir_.y + ROWS) % ROWS;

    // 撞自己?
    for (int i = 0; i < len_; i++) {
        if (body_[i].x == nx && body_[i].y == ny) {
            over_ = true;
            if (score_ > best_) best_ = score_;
            markDirty();
            return;
        }
    }

    bool eat = (nx == food_.x && ny == food_.y);

    // 移动: 从尾部往前挪
    if (!eat) {
        // 没吃到: 尾巴消失
        for (int i = len_ - 1; i > 0; i--) body_[i] = body_[i - 1];
    } else {
        // 吃到: 蛇变长, 不删尾
        if (len_ < MAX_LEN) {
            for (int i = len_; i > 0; i--) body_[i] = body_[i - 1];
            len_++;
        } else {
            for (int i = len_ - 1; i > 0; i--) body_[i] = body_[i - 1];
        }
        score_ += 10;
        if (score_ > best_) best_ = score_;
        // 加速: 每吃 5 个快 10ms, 最低 80ms
        if (len_ % 5 == 0 && stepMs_ > 80) stepMs_ -= 10;
        spawnFood();
    }

    body_[0] = {(int8_t)nx, (int8_t)ny};
    markDirty();
}

// ---- 输入 ----
void SnakeScene::onInput(const InputEvent& e) {
    if (over_) {
        if (e.key != Key::NONE) reset();
        return;
    }

    Pt nd = nextDir_;
    switch (e.key) {
        case Key::LEFT:  nd = {-1,  0}; break;
        case Key::RIGHT: nd = { 1,  0}; break;
        case Key::UP:    nd = { 0, -1}; break;
        case Key::DOWN:  nd = { 0,  1}; break;
        default: return;
    }
    // 禁止 180° 掉头
    if (nd.x + dir_.x == 0 && nd.y + dir_.y == 0) return;
    nextDir_ = nd;
    started_ = true;
}

// ---- 逻辑更新 ----
void SnakeScene::update(uint32_t dt_ms) {
    if (over_ || !started_) return;
    accum_ += dt_ms;
    while (accum_ >= stepMs_) {
        accum_ -= stepMs_;
        step();
        if (over_) break;
    }
}

// ---- 绘图 ----
void SnakeScene::draw(M5Canvas& c) {
    c.fillScreen(C_BG);

    // ---- 顶栏 ----
    c.fillRoundRect(2, 2, 236, TOP_BAR_H - 2, 3, C_TBAR);
    c.setTextSize(1);
    c.setTextColor(0xBDF7, C_TBAR);
    c.setCursor(8, 5);
    c.print("SCORE:");
    c.setTextColor(0xFFFF, C_TBAR);
    c.print(score_);
    c.setTextColor(0xBDF7, C_TBAR);
    c.setCursor(140, 5);
    c.print("BEST:");
    c.setTextColor(0xFFE0, C_TBAR);
    c.print(best_);

    // ---- 网格背景 ----
    for (int x = 0; x <= COLS; x++)
        c.drawLine(GX + x * CELL, GY, GX + x * CELL, GY + ROWS * CELL, C_GRID);
    for (int y = 0; y <= ROWS; y++)
        c.drawLine(GX, GY + y * CELL, GX + COLS * CELL, GY + y * CELL, C_GRID);

    // ---- 食物 ----
    {
        int fx = GX + food_.x * CELL + 1;
        int fy = GY + food_.y * CELL + 1;
        c.fillRoundRect(fx, fy, CELL - 2, CELL - 2, 2, C_FOOD);
    }

    // ---- 蛇身 ----
    for (int i = len_ - 1; i >= 1; i--) {
        int sx = GX + body_[i].x * CELL + 1;
        int sy = GY + body_[i].y * CELL + 1;
        c.fillRoundRect(sx, sy, CELL - 2, CELL - 2, 2, C_SNAKE);
    }
    // 蛇头
    {
        int sx = GX + body_[0].x * CELL + 1;
        int sy = GY + body_[0].y * CELL + 1;
        c.fillRoundRect(sx, sy, CELL - 2, CELL - 2, 2, C_HEAD);
    }

    // ---- 提示 / game over ----
    if (!started_ && !over_) {
        c.setTextSize(1);
        c.setTextColor(0x7BEF, C_BG);
        c.setCursor(50, GY + ROWS * CELL / 2 - 4);
        c.print("press direction to start");
    }

    if (over_) {
        // 遮罩
        for (int py = GY; py < GY + ROWS * CELL; py += 2)
            for (int px = GX; px < GX + COLS * CELL; px += 2)
                c.drawPixel(px, py, 0x0000);

        c.setTextSize(2);
        c.setTextColor(0xF100, 0x0000);
        const char* t = "GAME OVER";
        c.setCursor((240 - (int)strlen(t) * 12) / 2, 50);
        c.print(t);

        c.setTextSize(1);
        c.setTextColor(0xFFFF, 0x0000);
        c.setCursor(70, 74);
        c.printf("score: %lu", (unsigned long)score_);
        c.setCursor(55, 95);
        c.setTextColor(0x7BEF, 0x0000);
        c.print("any key to retry");
    }

    clearDirty();
}
