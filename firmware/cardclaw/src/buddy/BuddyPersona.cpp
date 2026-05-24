#include "BuddyPersona.h"
#include "BuddyState.h"
#include "BuddyStats.h"
#include <Arduino.h>

PersonaState personaDerive(const BuddyState& s) {
    if (s.conn != BuddyState::CONNECTED) return P_IDLE;
    if (s.hasPrompt || s.waiting > 0)    return P_ATTENTION;
    if (s.running >= 3)                  return P_BUSY;
    return P_IDLE;
}

PersonaState personaActive(const BuddyState& s) {
    uint32_t now = millis();
    if (s.dizzyUntil > now)              return P_DIZZY;
    if (s.heartUntil > now)              return P_HEART;
    if (s.celebrateUntil > now)          return P_CELEBRATE;
    if (s.recentlyCompletedUntil > now)  return P_CELEBRATE;
    if (s.sleepingSince != 0)            return P_SLEEP;
    return personaDerive(s);
}

void personaOnInput(BuddyState& s) {
    uint32_t now = millis();
    s.lastInputMs = now;
    if (s.sleepingSince != 0) {
        uint32_t napSec = (now - s.sleepingSince) / 1000;
        statsOnNapEnd(napSec);
        statsOnWake();
        s.sleepingSince = 0;
    }
}

void personaOnApprove(BuddyState& s, uint32_t respSec) {
    if (respSec < 5) {
        s.heartUntil = millis() + 2000;
    }
}

void personaOnDeny(BuddyState& s) {
    uint32_t now = millis();
    s.denyTimes[s.denyHead] = now;
    s.denyHead = (s.denyHead + 1) % 3;
    bool allRecent =
        s.denyTimes[0] != 0 && (now - s.denyTimes[0]) < 30000 &&
        s.denyTimes[1] != 0 && (now - s.denyTimes[1]) < 30000 &&
        s.denyTimes[2] != 0 && (now - s.denyTimes[2]) < 30000;
    if (allRecent) {
        s.dizzyUntil = now + 2000;
        // 清 ring 防止下一个 deny 立刻再触发
        s.denyTimes[0] = s.denyTimes[1] = s.denyTimes[2] = 0;
    }
}

void personaOnLevelUp(BuddyState& s) {
    s.celebrateUntil = millis() + 5000;
}

void personaTickIdleSleep(BuddyState& s) {
    uint32_t now = millis();
    if (s.sleepingSince != 0) return;                    // 已在 sleep
    if (s.lastInputMs == 0) { s.lastInputMs = now; return; }  // 首次:基线
    if (s.hasPrompt) return;
    if (s.running > 0 || s.waiting > 0) return;
    if ((now - s.lastInputMs) > 30000) {
        s.sleepingSince = now;
    }
}

void personaTickEdges(BuddyState& s) {
    uint32_t now = millis();

    // running 边沿:>0 掉到 0 → CELEBRATE 2s
    if (s.prevRunning > 0 && s.running == 0) {
        s.recentlyCompletedUntil = now + 2000;
    }
    s.prevRunning = s.running;

    // hasPrompt 边沿 false → true:记 promptArrivedMs(approve 速度用) + 唤醒 sleep
    if (s.hasPrompt && !s.hadPromptLastTick) {
        s.promptArrivedMs = now;
        if (s.sleepingSince != 0) {
            uint32_t napSec = (now - s.sleepingSince) / 1000;
            statsOnNapEnd(napSec);
            statsOnWake();
            s.sleepingSince = 0;
        }
    }
    s.hadPromptLastTick = s.hasPrompt;

    // running 涨 0→>0 也唤醒 sleep(避免 sleep 时连不上一刻 claude 在跑)
    if (s.sleepingSince != 0 && (s.running > 0 || s.waiting > 0)) {
        uint32_t napSec = (now - s.sleepingSince) / 1000;
        statsOnNapEnd(napSec);
        statsOnWake();
        s.sleepingSince = 0;
    }
}
