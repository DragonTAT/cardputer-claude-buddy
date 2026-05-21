// AIEntryPage — HomeShellScene 的 AI 入口子 page。
// 不是 Scene。Enter 时 push AIChatScene。

#pragma once

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;
struct InputEvent;
class SceneManager;

class AIEntryPage {
public:
    explicit AIEntryPage(SceneManager& manager);

    void draw(M5Canvas& canvas);
    void onInput(const InputEvent& e);

    bool dirty() const { return dirty_; }
    void markDirty()   { dirty_ = true; }
    void clearDirty()  { dirty_ = false; }

private:
    SceneManager& manager;
    bool dirty_ = true;
};
