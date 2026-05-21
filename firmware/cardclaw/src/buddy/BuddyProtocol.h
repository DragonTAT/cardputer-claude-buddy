// BuddyProtocol — NUS 字节流 ↔ BuddyState。
// poll() 从 BleBridge 抽字节,累积到 \n,用 ArduinoJson 解析一行,
// 按消息类型更新 BuddyState 或回 ack。sendPermission() 构造权限决定回包。

#pragma once
#include "BuddyState.h"

class BuddyProtocol {
public:
    void begin(BuddyState* state);
    void poll();                          // 每帧调一次
    void sendPermission(bool approve);    // 用 state->promptId 发决定

private:
    void handleLine(char* json);          // json 是以 \0 结尾的一行
    void sendAck(const char* cmd, bool ok, const char* err);
    void sendStatus();
    void sendLine(const char* s);         // 追加 \n 后 bleWrite

    BuddyState* state_ = nullptr;
    static constexpr int LINE_CAP = 2048;
    char lineBuf_[LINE_CAP];
    int  lineLen_ = 0;
    bool overflow_ = false;               // 当前行已溢出,丢到下个 \n
};
