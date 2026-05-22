// SnakeScene — 贪吃蛇
// 方向键控制蛇移动, 吃食物得分, 撞自己 game over

#pragma once
#include "../core/Scene.h"
#include <stdint.h>

class SnakeScene : public Scene {
public:
    void onEnter() override;
    void update(uint32_t dt_ms) override;
    void onInput(const InputEvent& e) override;
    void draw(M5Canvas& canvas) override;

private:
    static constexpr int COLS      = 30;
    static constexpr int ROWS      = 14;
    static constexpr int MAX_LEN   = COLS * ROWS;

    struct Pt { int8_t x, y; };

    Pt       body_[MAX_LEN];
    int      len_;
    Pt       food_;
    Pt       dir_;          // 当前方向
    Pt       nextDir_;      // 缓冲的下一方向
    uint32_t score_;
    uint32_t best_;
    uint32_t stepMs_;        // 移动间隔 (越吃越快)
    uint32_t accum_;
    bool     over_;
    bool     started_;       // 按过方向键才开始动

    void reset();
    void spawnFood();
    void step();
    bool contains(int x, int y) const;
};
