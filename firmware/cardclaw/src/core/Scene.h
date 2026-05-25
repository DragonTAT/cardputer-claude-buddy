// Scene — 所有屏幕场景的抽象基类
// 契约 (spec §3.2):
//   - onEnter/onExit/onResume 生命周期
//   - update(dt) 固定时间步推进
//   - draw(canvas) 仅在 dirty 时被调用
//   - onInput(event) 单个键事件
// 子类必须实现 draw(),其余可选

#pragma once
#include <stdint.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;

struct InputEvent;

class Scene {
public:
    virtual ~Scene() = default;

    virtual void onEnter()  {}                       // push 后第一次激活
    virtual void onExit()   {}                       // pop 前最后调用
    virtual void onResume() {}                       // 上层 pop 后回到自己

    virtual void update(uint32_t dt_ms) { (void)dt_ms; }
    virtual void draw(M5Canvas& canvas) = 0;
    virtual void onInput(const InputEvent& e) { (void)e; }

    // true = 文本输入场景(方向键需配合 Fn,; . , / 单按是字符)
    virtual bool wantsTextInput() const { return false; }

    // true(默认)= 主循环在 scene 上叠加右上角电池图标。
    // BuddyScene 等信息密集场景可 override 返回 false 让出右上角。
    virtual bool wantsBatteryOverlay() const { return true; }

    bool dirty() const  { return dirty_; }
    void markDirty()    { dirty_ = true; }
    void clearDirty()   { dirty_ = false; }

protected:
    bool dirty_ = true;        // 初次创建即 dirty,确保 draw 跑一次
};
