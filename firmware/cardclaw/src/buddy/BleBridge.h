// BleBridge — Nordic UART Service BLE 桥接 (移植自 anthropics/claude-desktop-buddy
// src/ble_bridge.h)。把 BLE NUS 当串口用:桌面端 write RX 特征,设备 notify TX 特征。
//
// Service UUID  6e400001-b5a3-f393-e0a9-e50e24dcca9e
// RX char       6e400002-...   (桌面 → 设备, WRITE)
// TX char       6e400003-...   (设备 → 桌面, NOTIFY)
//
// NUS 特征标记为 encrypted-only,要求 LE Secure Connections 配对。

#pragma once
#include <stdint.h>
#include <stddef.h>

void bleInit(const char* deviceName);     // 初始化 + 开始广播 (调用方可重复调用)
bool bleConnected();
bool bleSecure();                         // LE Secure 配对完成为 true
uint32_t blePasskey();                    // 非零时应在屏幕显示 6 位配对码
void bleClearBonds();                     // 擦除所有存储的 bond (unpair 用)
size_t bleAvailable();                    // RX 缓冲里待读字节数
int bleRead();                            // 读一字节,空返回 -1
size_t bleWrite(const uint8_t* data, size_t len);   // 写 TX (分片到 MTU)
