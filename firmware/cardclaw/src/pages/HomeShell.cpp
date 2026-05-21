#include "HomeShell.h"
#include "../core/Input.h"
#include "../core/Storage.h"
#include "../core/SceneManager.h"
#include <Arduino.h>

HomeShellScene::HomeShellScene(SceneManager& m, Storage& s, int initialPage)
    : manager(m),
      storage(s),
      gamePage(m),
      aiPage(m),
      currentPage(initialPage == 1 ? 1 : 0) {
}

void HomeShellScene::onEnter() {
    markDirty();
}

void HomeShellScene::onResume() {
    // 从游戏/AI scene pop 回来,强制重画当前 page
    if (currentPage == 0) gamePage.markDirty();
    else                  aiPage.markDirty();
    markDirty();
}

void HomeShellScene::draw(M5Canvas& canvas) {
    if (currentPage == 0) gamePage.draw(canvas);
    else                  aiPage.draw(canvas);
    clearDirty();
}

void HomeShellScene::switchTo(int page) {
    if (page == currentPage) return;
    currentPage = page;
    storage.setLastPage(page);
    Serial.printf("[home] switched to page %d, persisted\n", page);
    markDirty();
    if (page == 0) gamePage.markDirty();
    else           aiPage.markDirty();
}

void HomeShellScene::onInput(const InputEvent& e) {
    // 左右键切 page
    if (e.key == Key::LEFT) {
        switchTo(currentPage == 0 ? 1 : 0);    // 循环切
        return;
    }
    if (e.key == Key::RIGHT) {
        switchTo(currentPage == 0 ? 1 : 0);
        return;
    }
    // 其它键转发给当前 page
    if (currentPage == 0) {
        gamePage.onInput(e);
        if (gamePage.dirty()) markDirty();
    } else {
        aiPage.onInput(e);
        if (aiPage.dirty()) markDirty();
    }
}
