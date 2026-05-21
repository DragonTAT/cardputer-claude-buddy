// BuddyScene — Claude Desktop Buddy 功能场景。
// onEnter 启动 BLE (幂等);update 每帧 poll 协议 + 推导连接状态;
// draw 按 BuddyState 渲染 4 状态面板;onInput y/Enter 批准, n 拒绝。

#pragma once
#include "../core/Scene.h"
#include "../buddy/BuddyState.h"
#include "../buddy/BuddyProtocol.h"

class Storage;

class BuddyScene : public Scene {
public:
    explicit BuddyScene(Storage& storage);

    void onEnter() override;
    void update(uint32_t dt_ms) override;
    void draw(M5Canvas& canvas) override;
    void onInput(const InputEvent& e) override;

private:
    Storage&       storage_;
    BuddyState     state_;
    BuddyProtocol  protocol_;

    void deriveConn();                    // 按 BLE 状态 + 超时推导 state_.conn
};
