#include "SceneManager.h"
#include "Scene.h"
#include "Input.h"
#include "../scenes/DinoScene.h"
#include "../scenes/SnakeScene.h"
#include "../scenes/Game2048Scene.h"
#include "../scenes/AIChatScene.h"
#include "../scenes/BuddyScene.h"
#include <Arduino.h>

void SceneManager::pushRoot(Scene* scene) {
    if (!scene) {
        Serial.println("[manager] pushRoot: null scene");
        return;
    }
    stack.push_back(scene);
    scene->onEnter();
}

void SceneManager::push(SceneId id) {
    Scene* s = createScene(id);
    if (!s) {
        Serial.printf("[manager] push failed: id=%d (oom or unsupported)\n", (int)id);
        return;
    }
    stack.push_back(s);
    s->onEnter();
}

void SceneManager::pop() {
    if (stack.size() <= 1) return;        // 不 pop 栈底
    Scene* top = stack.back();
    top->onExit();
    delete top;
    stack.pop_back();
    if (!stack.empty()) {
        stack.back()->onResume();
        stack.back()->markDirty();        // 重画恢复的 scene
    }
}

void SceneManager::update(uint32_t dt_ms) {
    if (!stack.empty()) stack.back()->update(dt_ms);
}

void SceneManager::draw(M5Canvas& canvas) {
    if (stack.empty()) return;
    stack.back()->draw(canvas);
    // 注:draw() 实现里子类自行 clearDirty()
}

void SceneManager::dispatchInput(const InputEvent& e) {
    // ESC 全局拦截:栈深 > 1 时 pop;否则忽略 (spec §5)
    if (e.key == Key::ESC) {
        if (stack.size() > 1) pop();
        return;
    }
    if (!stack.empty()) stack.back()->onInput(e);
}

bool SceneManager::dirty() {
    return !stack.empty() && stack.back()->dirty();
}

bool SceneManager::topWantsTextInput() const {
    return !stack.empty() && stack.back()->wantsTextInput();
}

bool SceneManager::topWantsBatteryOverlay() const {
    // 栈空时安全默认 true(主循环不会真的画,但也不应主动隐藏)
    return stack.empty() || stack.back()->wantsBatteryOverlay();
}

Scene* SceneManager::createScene(SceneId id) {
    switch (id) {
        case SceneId::DINO:    return new DinoScene();
        case SceneId::SNAKE:   return new SnakeScene();
        case SceneId::G2048:
            if (!storage_) {
                Serial.println("[manager] G2048 needs storage, not set");
                return nullptr;
            }
            return new Game2048Scene(*storage_);
        case SceneId::AI_CHAT: return new AIChatScene();
        case SceneId::BUDDY:
            if (!storage_) {
                Serial.println("[manager] BUDDY needs storage, not set");
                return nullptr;
            }
            return new BuddyScene(*storage_);
        case SceneId::HOME_SHELL:
            Serial.println("[manager] HOME_SHELL not creatable via factory");
            return nullptr;
    }
    return nullptr;
}
