// Storage — NVS (ESP32 内置 flash) 持久化包装
// 当前只有 last_page;后期加 highscore 等用同样模式。

#pragma once
#include <Preferences.h>

class Storage {
public:
    void begin();
    int  getLastPage();                   // 0 或 1; NVS 没值时返回 0
    void setLastPage(int page);

private:
    static constexpr const char* NS = "cardclaw";
    Preferences prefs;
};
