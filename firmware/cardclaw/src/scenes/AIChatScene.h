#pragma once
#include "../core/Scene.h"

// AIChatScene — AI 对话场景(当前为 stub,真实现是后续工作)。
// wantsTextInput()=true 把本场景标记为文本输入场景:方向键 ; . , / 保持字符
// 语义(需配合 Fn 才是方向键),为将来打字预留。stub 阶段没有 onInput,方向键
// 事件被丢弃(行为与改动前一致);真实现时需补 onInput 处理键盘输入。
class AIChatScene : public Scene {
public:
    void draw(M5Canvas& canvas) override;
    bool wantsTextInput() const override { return true; }
};
