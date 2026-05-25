// BuddyScene — Claude Desktop Buddy 功能场景。
// onEnter 启动 BLE (幂等) + stats/pet 初始化;update 每帧 poll + persona 推导;
// draw 按 conn + viewMode (NORMAL/PET/INFO) 分发渲染;onInput y/Enter approve, n deny.

#pragma once
#include "../core/Scene.h"
#include "../buddy/BuddyState.h"
#include "../buddy/BuddyProtocol.h"
#include "../buddy/BuddyPet.h"
#include "../buddy/BuddyPersona.h"
#include "../buddy/BuddyStats.h"

class Storage;

class BuddyScene : public Scene {
public:
    explicit BuddyScene(Storage& storage);

    void onEnter() override;
    void update(uint32_t dt_ms) override;
    void draw(M5Canvas& canvas) override;
    void onInput(const InputEvent& e) override;

    // 让出右上角:Buddy 三视图都用满 240px,跟电池图标冲突。
    bool wantsBatteryOverlay() const override { return false; }

private:
    Storage&       storage_;
    BuddyState     state_;
    BuddyProtocol  protocol_;

    void deriveConn();

    // V2 视图绘制
    void drawNormal(M5Canvas& c);
    void drawPet(M5Canvas& c);
    void drawInfo(M5Canvas& c);
    void drawNormalHud(M5Canvas& c);     // NORMAL 视图右半幅
    void drawPromptPanel(M5Canvas& c);   // 替换 NORMAL/PET HUD 区为 prompt
    void drawHeader(M5Canvas& c);        // 顶栏(所有 view 共享)
    void drawFooter(M5Canvas& c, const char* hint);  // 底栏键位提示
};
