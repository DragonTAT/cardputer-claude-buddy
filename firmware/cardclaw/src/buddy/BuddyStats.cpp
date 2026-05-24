// BuddyStats.cpp — 跟官方 stats.h 逻辑一致,Preferences 调用换 Storage。

#include "BuddyStats.h"
#include "../core/Storage.h"
#include <Arduino.h>
#include <string.h>

static Storage* _storage = nullptr;
static Stats    _stats   = {};
static bool     _dirty   = false;

static char _petName[24] = "Buddy";
static char _ownerName[32] = {0};

static uint32_t _lastBridgeTokens = 0;
static bool     _tokensSynced     = false;
static bool     _levelUpPending   = false;

static uint32_t _lastNapEndMs = 0;
static uint8_t  _energyAtNap  = 3;

static void saveAll() {
    if (!_storage || !_dirty) return;
    _storage->setBuddyNap(_stats.napSeconds);
    // V1 已有的 appr/deny 计数用 incApprCount/incDenyCount 增量写。
    // 我们这里 _stats.approvals/denials 是 RAM 镜像,事件路径
    // statsOnApproval/Denial 已调过 inc* —— 此处不重复写。
    _storage->setBuddyVel(_stats.velocity);
    _storage->setBuddyVelIdx(_stats.velIdx);
    _storage->setBuddyVelCnt(_stats.velCount);
    _storage->setBuddyLvl(_stats.level);
    _storage->setBuddyTok(_stats.tokens);
    _dirty = false;
}

void statsBegin(Storage* storage) {
    _storage = storage;
    if (!_storage) return;
    _stats.napSeconds = _storage->getBuddyNap();
    _stats.approvals  = _storage->getApprCount();
    _stats.denials    = _storage->getDenyCount();
    _storage->getBuddyVel(_stats.velocity);
    _stats.velIdx     = _storage->getBuddyVelIdx();
    _stats.velCount   = _storage->getBuddyVelCnt();
    _stats.level      = _storage->getBuddyLvl();
    _stats.tokens     = _storage->getBuddyTok();
    if (_stats.tokens == 0 && _stats.level > 0) {
        _stats.tokens = (uint32_t)_stats.level * TOKENS_PER_LEVEL;
    }
    _storage->getBuddyPetName(_petName, sizeof(_petName));
    _storage->getBuddyOwner(_ownerName, sizeof(_ownerName));
}

const Stats& stats() { return _stats; }

void statsOnApproval(uint32_t secondsToRespond) {
    _stats.approvals++;
    if (_storage) _storage->incApprCount();      // 复用 V1 appr key
    _stats.velocity[_stats.velIdx] = (uint16_t)(secondsToRespond > 65535u ? 65535u : secondsToRespond);
    _stats.velIdx = (_stats.velIdx + 1) % 8;
    if (_stats.velCount < 8) _stats.velCount++;
    _dirty = true; saveAll();
}

void statsOnDenial() {
    _stats.denials++;
    if (_storage) _storage->incDenyCount();      // 复用 V1 deny key
    _dirty = true; saveAll();
}

void statsOnNapEnd(uint32_t seconds) {
    _stats.napSeconds += seconds;
    _dirty = true; saveAll();
}

void statsOnBridgeTokens(uint32_t bridgeTotal) {
    if (!_tokensSynced) {
        _lastBridgeTokens = bridgeTotal;
        _tokensSynced = true;
        return;
    }
    if (bridgeTotal < _lastBridgeTokens) {
        _lastBridgeTokens = bridgeTotal;
        return;
    }
    uint32_t delta = bridgeTotal - _lastBridgeTokens;
    _lastBridgeTokens = bridgeTotal;
    if (delta == 0) return;

    uint8_t lvlBefore = (uint8_t)(_stats.tokens / TOKENS_PER_LEVEL);
    _stats.tokens += delta;
    uint8_t lvlAfter = (uint8_t)(_stats.tokens / TOKENS_PER_LEVEL);

    if (lvlAfter > lvlBefore) {
        _stats.level = lvlAfter;
        _levelUpPending = true;
        _dirty = true; saveAll();
    }
}

bool statsPollLevelUp() {
    bool r = _levelUpPending;
    _levelUpPending = false;
    return r;
}

void statsOnWake() {
    _lastNapEndMs = millis();
    _energyAtNap = 5;
}

uint16_t statsMedianVelocity() {
    if (_stats.velCount == 0) return 0;
    uint16_t tmp[8];
    memcpy(tmp, _stats.velocity, sizeof(tmp));
    uint8_t n = _stats.velCount;
    for (uint8_t i = 1; i < n; i++) {
        uint16_t k = tmp[i]; int8_t j = i - 1;
        while (j >= 0 && tmp[j] > k) { tmp[j+1] = tmp[j]; j--; }
        tmp[j+1] = k;
    }
    return tmp[n / 2];
}

uint8_t statsMoodTier() {
    uint16_t vel = statsMedianVelocity();
    int8_t tier;
    if (vel == 0) tier = 2;
    else if (vel < 15) tier = 4;
    else if (vel < 30) tier = 3;
    else if (vel < 60) tier = 2;
    else if (vel < 120) tier = 1;
    else tier = 0;
    uint32_t a = _stats.approvals, d = _stats.denials;
    if (a + d >= 3) {
        if (d > a) tier -= 2;
        else if (d * 2 > a) tier -= 1;
    }
    if (tier < 0) tier = 0;
    return (uint8_t)tier;
}

uint8_t statsEnergyTier() {
    if (_lastNapEndMs == 0) return 3;             // boot 默认
    uint32_t hoursSince = (millis() - _lastNapEndMs) / 3600000;
    int8_t e = (int8_t)_energyAtNap - (int8_t)(hoursSince / 2);
    if (e < 0) e = 0; if (e > 5) e = 5;
    return (uint8_t)e;
}

uint8_t statsFedProgress() {
    return (uint8_t)((_stats.tokens % TOKENS_PER_LEVEL) / (TOKENS_PER_LEVEL / 10));
}

// 安全字符串拷贝:过滤 JSON 危险字符(同官方 _safeCopy)
static void safeCopy(char* dst, size_t dstLen, const char* src) {
    if (!src || dstLen == 0) { if (dstLen) dst[0] = 0; return; }
    size_t j = 0;
    for (size_t i = 0; src[i] && j < dstLen - 1; i++) {
        char c = src[i];
        if (c != '"' && c != '\\' && c >= 0x20) dst[j++] = c;
    }
    dst[j] = 0;
}

const char* petName() { return _petName; }
void petNameSet(const char* s) {
    safeCopy(_petName, sizeof(_petName), s);
    if (_storage) _storage->setBuddyPetName(_petName);
}

const char* ownerName() { return _ownerName; }
void ownerSet(const char* s) {
    safeCopy(_ownerName, sizeof(_ownerName), s);
    if (_storage) _storage->setBuddyOwner(_ownerName);
}

bool buddySoundOn() {
    return _storage ? _storage->getBuddySound() : false;
}
void buddySetSound(bool v) {
    if (_storage) _storage->setBuddySound(v);
}

uint8_t buddyBrightness() {
    return _storage ? _storage->getBuddyBri() : 2;
}
void buddySetBrightness(uint8_t v) {
    if (v > 4) v = 4;
    if (_storage) _storage->setBuddyBri(v);
}
