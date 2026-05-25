// SceneManager — Scene 栈 + 工厂 + 全局事件分发
//
// 栈底是永驻 scene (HomeShellScene),不能 pop。
// push(SceneId) 通过 createScene() 工厂 new 出实例。
// pushRoot(Scene*) 用于显式压入栈底 (HomeShellScene 由 ino 构造)。
// pop() 弹栈,调 onExit + delete,然后调下一栈顶的 onResume。

#pragma once
#include <vector>
#include <stdint.h>
#include "Scene.h"      // 也带来了 M5Canvas alias

struct InputEvent;
class Storage;

enum class SceneId : uint8_t {
    HOME_SHELL = 0,
    DINO,
    SNAKE,
    G2048,
    AI_CHAT,
    BUDDY,
};

class SceneManager {
public:
    void pushRoot(Scene* scene);             // 显式压栈底
    void push(SceneId id);                    // 工厂 + 压栈
    void pop();                               // 弹栈顶 (栈深 <= 1 时空操作)

    void update(uint32_t dt_ms);
    void draw(M5Canvas& canvas);
    void dispatchInput(const InputEvent& e);

    bool dirty();
    bool empty() const { return stack.empty(); }
    void setStorage(Storage* s) { storage_ = s; }
    bool topWantsTextInput() const;          // 栈顶 scene 是否需要文本输入
    bool topWantsBatteryOverlay() const;     // 栈顶 scene 是否允许叠加电池图标

private:
    std::vector<Scene*> stack;
    Storage* storage_ = nullptr;
    Scene* createScene(SceneId id);
};
