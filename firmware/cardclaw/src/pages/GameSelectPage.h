// GameSelectPage — HomeShellScene 的 Game 选择子 page。
// 不是 Scene;只暴露 onInput + draw 给宿主调用。
// 持有光标位置 (0=Dino, 1=Snake, 2=G2048),Enter 时通过 SceneManager push 对应 scene。

#pragma once
#include <stdint.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;
struct InputEvent;
class SceneManager;

class GameSelectPage {
public:
    explicit GameSelectPage(SceneManager& manager);

    void draw(M5Canvas& canvas);
    void onInput(const InputEvent& e);

    bool dirty() const { return dirty_; }
    void markDirty()   { dirty_ = true; }
    void clearDirty()  { dirty_ = false; }

private:
    SceneManager& manager;
    int  cursor = 0;            // 0..2
    bool dirty_ = true;
};
