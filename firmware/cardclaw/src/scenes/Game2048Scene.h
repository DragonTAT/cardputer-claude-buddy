// Game2048Scene — 2048 滑块拼图游戏
// 方向键滑动合并, 达到 2048 获胜, 无路可走 game over

#pragma once
#include "../core/Scene.h"
#include <stdint.h>

class Storage;

class Game2048Scene : public Scene {
public:
    explicit Game2048Scene(Storage& storage);

    void onEnter() override;
    void onInput(const InputEvent& e) override;
    void draw(M5Canvas& canvas) override;

private:
    Storage& storage_;
    uint16_t board_[16];       // 4x4 flat, 值为 0 或 2 的幂
    uint32_t score_;
    uint32_t best_;
    bool     won_;             // 已达 2048
    bool     over_;            // 无路可走
    bool     shownWin_;        // 已展示过获胜画面

    void reset();
    void spawn();
    bool canMove() const;
    bool slideLine(uint8_t& a, uint8_t& b, uint8_t& c, uint8_t& d, uint32_t& score);
    bool slide(int dx, int dy);
    void drawTile(M5Canvas& c, int x, int y, int w, int h, uint16_t val);
    uint16_t tileColor(uint16_t val) const;
    uint16_t tileTextColor(uint16_t val) const;
};
