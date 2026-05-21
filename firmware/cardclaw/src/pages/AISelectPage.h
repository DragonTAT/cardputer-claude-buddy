// AISelectPage — HomeShellScene 的 AI 子 page。2 项列表:Buddy / Chat。
// 不是 Scene;只暴露 onInput + draw 给宿主调用。
// Enter 时通过 SceneManager push 对应 scene。

#pragma once
#include <stdint.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;
struct InputEvent;
class SceneManager;

class AISelectPage {
public:
    explicit AISelectPage(SceneManager& manager);

    void draw(M5Canvas& canvas);
    void onInput(const InputEvent& e);

    bool dirty() const { return dirty_; }
    void markDirty()   { dirty_ = true; }
    void clearDirty()  { dirty_ = false; }

private:
    SceneManager& manager;
    int  cursor = 0;            // 0=Buddy, 1=Chat
    bool dirty_ = true;
};
