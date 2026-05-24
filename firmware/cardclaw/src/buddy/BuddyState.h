// BuddyState — Buddy 功能的数据模型。BuddyProtocol 写,BuddyScene 读。
// 全部定长字段,无动态分配。

#pragma once
#include <stdint.h>

struct BuddyState {
    enum Conn { DISCONNECTED, PAIRING, CONNECTED };

    // 连接
    Conn     conn = DISCONNECTED;
    bool     secure = false;
    uint32_t passkey = 0;
    char     deviceName[20] = "Claude";
    char     owner[24] = {0};

    // 心跳快照
    int      total = 0, running = 0, waiting = 0;
    char     msg[64] = {0};
    static constexpr int MAX_ENTRIES = 4;
    char     entries[MAX_ENTRIES][48] = {};
    int      entryCount = 0;
    uint32_t tokens = 0, tokensToday = 0;
    uint32_t lastSnapshotMs = 0;          // 收到快照时记 millis(),用于 30s 超时

    // 权限请求 (心跳快照里的 prompt 字段)
    bool     hasPrompt = false;
    char     promptId[40] = {0};
    char     promptTool[24] = {0};
    char     promptHint[96] = {0};

    // 本地统计 (开机从 NVS 读)
    uint32_t apprCount = 0, denyCount = 0;

    // 时间同步
    int64_t  epochTime = 0;
    int32_t  tzOffset = 0;

    // ---- V2 视图 ----
    enum ViewMode : uint8_t { V_NORMAL, V_PET, V_INFO };
    ViewMode viewMode = V_NORMAL;
    uint8_t  petPage  = 0;     // 0..1
    uint8_t  infoPage = 0;     // 0..5

    // ---- V2 边沿与 one-shot 时间戳(0 = 不激活) ----
    int      prevRunning      = 0;
    uint32_t recentlyCompletedUntil = 0;
    uint32_t heartUntil       = 0;
    uint32_t dizzyUntil       = 0;
    uint32_t celebrateUntil   = 0;
    uint32_t sleepingSince    = 0;
    uint32_t lastInputMs      = 0;
    uint32_t promptArrivedMs  = 0;
    bool     hadPromptLastTick = false;     // hasPrompt 边沿检测用

    // ---- V2 DIZZY ring(30s 内 3 deny) ----
    uint32_t denyTimes[3] = {0, 0, 0};
    uint8_t  denyHead     = 0;

    // ---- V2 stats 缓存(展示用,BuddyStats 反向同步) ----
    uint32_t level       = 0;
    uint32_t tokensTotal = 0;
};
