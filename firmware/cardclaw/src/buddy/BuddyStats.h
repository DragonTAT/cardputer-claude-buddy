// BuddyStats — 移植自 anthropics/claude-desktop-buddy src/stats.h。
// 行为同官方;落盘从 Preferences("buddy" namespace) 改成 cardclaw Storage 的 b_* keys。

#pragma once
#include <stdint.h>
#include <stddef.h>

class Storage;

static const uint32_t TOKENS_PER_LEVEL = 50000;

struct Stats {
    uint32_t napSeconds;
    uint32_t approvals;       // 用 32-bit 复用 V1 的 appr/deny key
    uint32_t denials;
    uint16_t velocity[8];
    uint8_t  velIdx;
    uint8_t  velCount;
    uint8_t  level;
    uint32_t tokens;
};

void statsBegin(Storage* storage);                 // boot:load NVS
const Stats& stats();

void statsOnApproval(uint32_t secondsToRespond);   // 写 NVS (approvals + velocity)
void statsOnDenial();                              // 写 NVS (denials)
void statsOnNapEnd(uint32_t seconds);              // 写 NVS (napSeconds)
void statsOnBridgeTokens(uint32_t bridgeTotal);    // 累加,跨级才写 NVS
bool statsPollLevelUp();                           // 消费 level-up 标志
void statsOnWake();                                // 退出 sleep 时调,刷 energy 基线

uint16_t statsMedianVelocity();
uint8_t  statsMoodTier();
uint8_t  statsFedProgress();
uint8_t  statsEnergyTier();

// Pet/owner 名 + 设置(走 Storage,封一层避免 BuddyScene 直接拿 Storage)
const char* petName();
void        petNameSet(const char* s);
const char* ownerName();
void        ownerSet(const char* s);
bool        buddySoundOn();      void buddySetSound(bool v);
uint8_t     buddyBrightness();   void buddySetBrightness(uint8_t v);  // 0..4
