// Storage — NVS (ESP32 内置 flash) 持久化包装
// last_page: 主屏上次所在 page。appr/deny: Buddy 批准/拒绝累计数。

#pragma once
#include <Preferences.h>
#include <stdint.h>
#include <stddef.h>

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

    // ---- Buddy V2 (pet/stats/settings) ----
    uint32_t getBuddyNap();                    void setBuddyNap(uint32_t s);
    void     getBuddyVel(uint16_t out[8]);     void setBuddyVel(const uint16_t v[8]);
    uint8_t  getBuddyVelIdx();                 void setBuddyVelIdx(uint8_t v);
    uint8_t  getBuddyVelCnt();                 void setBuddyVelCnt(uint8_t v);
    uint8_t  getBuddyLvl();                    void setBuddyLvl(uint8_t v);
    uint32_t getBuddyTok();                    void setBuddyTok(uint32_t v);
    uint8_t  getBuddySpecies();                void setBuddySpecies(uint8_t idx);
    bool     getBuddySound();                  void setBuddySound(bool v);
    uint8_t  getBuddyBri();                    void setBuddyBri(uint8_t v);

    // 字符串:cap 23 + 1 NUL。getter 写入调用方 buf,不返回 String 避免堆。
    void     getBuddyPetName(char* out, size_t cap);
    void     setBuddyPetName(const char* s);
    void     getBuddyOwner(char* out, size_t cap);
    void     setBuddyOwner(const char* s);

private:
    static constexpr const char* NS = "cardclaw";
    Preferences prefs;
};
