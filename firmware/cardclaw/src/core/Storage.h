// Storage — NVS (ESP32 内置 flash) 持久化包装
// last_page: 主屏上次所在 page。appr/deny: Buddy 批准/拒绝累计数。

#pragma once
#include <Preferences.h>
#include <stdint.h>

class Storage {
public:
    void begin();
    int  getLastPage();                   // 0 或 1; NVS 没值时返回 0
    void setLastPage(int page);

    uint32_t getApprCount();              // Buddy 累计批准数; 默认 0
    uint32_t getDenyCount();              // Buddy 累计拒绝数; 默认 0
    void     incApprCount();              // +1 并写回 NVS
    void     incDenyCount();              // +1 并写回 NVS

    uint32_t getBest2048();               // 2048 最高分; 默认 0
    void     setBest2048(uint32_t score);

private:
    static constexpr const char* NS = "cardclaw";
    Preferences prefs;
};
