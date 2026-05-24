// BuddyPersona — 桌宠 persona 推导 + one-shot 跟踪。
// 基础 persona 跟官方 derive() 一致;one-shot 覆盖(HEART/DIZZY/CELEBRATE/SLEEP)
// 通过 BuddyState 的时间戳字段表达,personaActive() 按优先级查。

#pragma once
#include <stdint.h>

enum PersonaState : uint8_t {
    P_SLEEP = 0, P_IDLE = 1, P_BUSY = 2, P_ATTENTION = 3,
    P_CELEBRATE = 4, P_DIZZY = 5, P_HEART = 6
};

struct BuddyState;

// 仅基础推导(忽略 one-shot)
PersonaState personaDerive(const BuddyState& s);

// 综合 one-shot 覆盖,返回当前应渲染的 state
PersonaState personaActive(const BuddyState& s);

// 任何键按下时调:刷新 lastInputMs;若在 SLEEP 则唤醒(写 napSeconds + 清 sleepingSince)
void personaOnInput(BuddyState& s);

// approve 触发:若 5s 内 → HEART 2s
void personaOnApprove(BuddyState& s, uint32_t respSec);

// deny 触发:推进 denyTimes ring;若 30s 内攒满 3 个 → DIZZY 2s
void personaOnDeny(BuddyState& s);

// level up 触发:CELEBRATE 5s
void personaOnLevelUp(BuddyState& s);

// update 里每帧调:检查 30s idle → 触发 SLEEP one-shot
void personaTickIdleSleep(BuddyState& s);

// update 里每帧调:running 边沿(>0 → 0)+ hasPrompt 边沿(false → true)
// 内部更新 BuddyState 的 prevRunning/hadPromptLastTick/recentlyCompletedUntil/promptArrivedMs
// 若 hasPrompt 边沿 → wakes from sleep
void personaTickEdges(BuddyState& s);
