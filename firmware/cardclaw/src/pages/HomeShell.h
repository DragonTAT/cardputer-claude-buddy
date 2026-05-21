// HomeShell.h — 定义 HomeShellScene 类
//
// Level 1 容器,栈底永驻。
// 持有 GameSelectPage 和 AISelectPage,左右键切换并写 NVS。

#pragma once
#include "../core/Scene.h"
#include "GameSelectPage.h"
#include "AISelectPage.h"

class SceneManager;
class Storage;

class HomeShellScene : public Scene {
public:
    HomeShellScene(SceneManager& manager, Storage& storage, int initialPage);

    void onEnter()  override;
    void onResume() override;
    void draw(M5Canvas& canvas) override;
    void onInput(const InputEvent& e) override;

private:
    SceneManager&    manager;
    Storage&         storage;
    GameSelectPage   gamePage;
    AISelectPage     aiPage;
    int              currentPage;        // 0 = Game, 1 = AI

    void switchTo(int page);
};
