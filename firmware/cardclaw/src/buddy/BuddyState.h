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
    bool     bleInitFailed = false;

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
};
