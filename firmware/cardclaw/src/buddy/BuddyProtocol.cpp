#include "BuddyProtocol.h"
#include "BleBridge.h"
#include "BuddyStats.h"
#include <ArduinoJson.h>
#include <M5Cardputer.h>
#include <Arduino.h>
#include <string.h>

static void copyStr(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    if (!src) {
        dst[0] = 0;
        return;
    }
    strncpy(dst, src, cap - 1);
    dst[cap - 1] = 0;
}

void BuddyProtocol::begin(BuddyState* state) {
    state_ = state;
    lineLen_ = 0;
    overflow_ = false;
}

void BuddyProtocol::poll() {
    if (!state_) return;

    while (bleAvailable() > 0) {
        int b = bleRead();
        if (b < 0) break;
        if (b == '\n') {
            if (overflow_) {
                Serial.println("[buddy] line overflow, dropped");
                overflow_ = false;
            } else if (lineLen_ > 0) {
                lineBuf_[lineLen_] = 0;
                handleLine(lineBuf_);
            }
            lineLen_ = 0;
        } else if (b != '\r' && !overflow_) {
            if (lineLen_ < LINE_CAP - 1) {
                lineBuf_[lineLen_++] = (char)b;
            } else {
                overflow_ = true;         // 丢弃直到下个 \n
            }
        }
    }
}

void BuddyProtocol::handleLine(char* json) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        Serial.printf("[buddy] bad json: %s\n", err.c_str());
        return;
    }

    // 1) 命令: 带 cmd 字段
    if (doc["cmd"].is<const char*>()) {
        const char* cmd = doc["cmd"];
        if (strcmp(cmd, "status") == 0) {
            sendStatus();
        } else if (strcmp(cmd, "name") == 0) {
            copyStr(state_->deviceName, sizeof(state_->deviceName), doc["name"] | "");
            sendAck("name", true, nullptr);
        } else if (strcmp(cmd, "owner") == 0) {
            copyStr(state_->owner, sizeof(state_->owner), doc["name"] | "");
            ownerSet(state_->owner);    // V2: NVS 持久化
            sendAck("owner", true, nullptr);
        } else if (strcmp(cmd, "unpair") == 0) {
            bleClearBonds();
            sendAck("unpair", true, nullptr);
        } else if (strcmp(cmd, "char_begin") == 0 ||
                   strcmp(cmd, "file") == 0 ||
                   strcmp(cmd, "chunk") == 0 ||
                   strcmp(cmd, "file_end") == 0 ||
                   strcmp(cmd, "char_end") == 0) {
            // 文件夹推送 (角色包): V1 不支持。spec §6 / 官方 REFERENCE.md
            // 明确要求"不 ack char_begin",桌面端自行优雅超时。静默丢弃。
        } else {
            sendAck(cmd, false, "unsupported");
        }
        return;
    }

    // 2) turn 事件: V1 跳过
    if (doc["evt"].is<const char*>()) {
        return;
    }

    // 3) 时间同步: {"time":[epoch, tzoffset]}
    if (doc["time"].is<JsonArray>()) {
        JsonArray t = doc["time"];
        if (t.size() >= 2) {
            state_->epochTime = t[0].as<int64_t>();
            state_->tzOffset  = t[1].as<int32_t>();
        }
        return;
    }

    // 4) 心跳快照: 有 total / msg / running 等
    if (doc["total"].is<int>() || doc["msg"].is<const char*>() ||
        doc["running"].is<int>()) {
        state_->total   = doc["total"]   | 0;
        state_->running = doc["running"] | 0;
        state_->waiting = doc["waiting"] | 0;
        copyStr(state_->msg, sizeof(state_->msg), doc["msg"] | "");
        state_->tokens      = doc["tokens"]       | 0u;
        state_->tokensToday = doc["tokens_today"] | 0u;

        state_->entryCount = 0;
        if (doc["entries"].is<JsonArray>()) {
            JsonArray es = doc["entries"];
            for (JsonVariant e : es) {
                if (state_->entryCount >= BuddyState::MAX_ENTRIES) break;
                copyStr(state_->entries[state_->entryCount],
                        sizeof(state_->entries[0]), e.as<const char*>());
                state_->entryCount++;
            }
        }

        if (doc["prompt"].is<JsonObject>()) {
            JsonObject p = doc["prompt"];
            state_->hasPrompt = true;
            copyStr(state_->promptId,   sizeof(state_->promptId),   p["id"]   | "");
            copyStr(state_->promptTool, sizeof(state_->promptTool), p["tool"] | "");
            copyStr(state_->promptHint, sizeof(state_->promptHint), p["hint"] | "");
        } else {
            state_->hasPrompt = false;
        }

        state_->lastSnapshotMs = millis();
        statsOnBridgeTokens(state_->tokens);   // V2: token delta 累加 + level up 检测
        return;
    }

    // 其它: 忽略
}

void BuddyProtocol::sendLine(const char* s) {
    bleWrite((const uint8_t*)s, strlen(s));
    bleWrite((const uint8_t*)"\n", 1);
}

void BuddyProtocol::sendAck(const char* cmd, bool ok, const char* err) {
    JsonDocument doc;
    doc["ack"] = cmd;
    doc["ok"]  = ok;
    doc["n"]   = 0;
    if (err) doc["error"] = err;
    char out[128];
    serializeJson(doc, out, sizeof(out));
    sendLine(out);
}

void BuddyProtocol::sendStatus() {
    JsonDocument doc;
    doc["ack"] = "status";
    doc["ok"]  = true;
    JsonObject data = doc["data"].to<JsonObject>();
    data["name"] = state_->deviceName;
    data["sec"]  = state_->secure;
    JsonObject bat = data["bat"].to<JsonObject>();
    bat["pct"] = M5.Power.getBatteryLevel();
    bat["mV"]  = M5.Power.getBatteryVoltage();
    bat["usb"] = M5.Power.isCharging() == m5::Power_Class::is_charging;
    JsonObject sys = data["sys"].to<JsonObject>();
    sys["up"]   = (uint32_t)(millis() / 1000);
    sys["heap"] = (uint32_t)ESP.getFreeHeap();
    JsonObject stats = data["stats"].to<JsonObject>();
    stats["appr"] = state_->apprCount;
    stats["deny"] = state_->denyCount;
    char out[256];
    serializeJson(doc, out, sizeof(out));
    sendLine(out);
}

void BuddyProtocol::sendPermission(bool approve) {
    if (!state_ || !state_->hasPrompt) return;
    JsonDocument doc;
    doc["cmd"]      = "permission";
    doc["id"]       = state_->promptId;
    doc["decision"] = approve ? "once" : "deny";
    char out[128];
    serializeJson(doc, out, sizeof(out));
    Serial.printf("[buddy] permission %s id=%s\n",
                  approve ? "once" : "deny", state_->promptId);
    sendLine(out);
    state_->hasPrompt = false;
}
