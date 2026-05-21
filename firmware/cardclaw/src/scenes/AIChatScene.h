#pragma once
#include "../core/Scene.h"

class AIChatScene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
    bool wantsTextInput() const override { return true; }   // 聊天要打字
};
