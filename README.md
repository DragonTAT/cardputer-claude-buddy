# cardclaw

M5Cardputer (ESP32-S3) 应用骨架。Game 模式 + AI 模式可切换；游戏和 AI 真实现走后续 spec。

## 状态

- 骨架已 ship：`firmware/cardclaw/` 含 HomeShell + 4 个 stub scene
- 链路自检：`firmware/hello/` （屏幕/键盘/串口/SD 卡 测试基线，不动）
- 真游戏 / 真 AI：在 `docs/superpowers/specs/` 单独 spec 后做

## 编译 / 烧录 / 调试（从 repo root 跑）

```bash
# 依赖库
arduino-cli lib install ArduinoJson

# 编译
arduino-cli compile --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw

# 烧录
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer firmware/cardclaw

# 抓串口（带 DTR/RTS reset）
./.venv/bin/python tools/serial_capture.py --reset --seconds 5
```

## 操作约定

导航场景(菜单 / Buddy 等)下方向键 `; . , /` 单按即可,无需 Fn;`Fn + 方向键` 仍有效。文本输入场景(AI Chat)下 `; . , /` 是字符,需配合 Fn 才作方向键。

| 键 | Home (Level 1) | 游戏内 (Level 2) |
|---|---|---|
| `,` / `/` | 切 Game ⇄ AI | 各游戏自己用 |
| `;` / `.` | Game 屏选游戏 | 各游戏自己用 |
| Enter | 进入选中项 | 各游戏自己用 |
| `` ` `` (ESC) | 不响应 | 退回 Home |

屏幕右上角常驻电量图标:电池外框按电量比例填充并变色(>60% 绿 / 20-60% 黄 / <20% 红),充电时变青色 + 闪电符号。

## Buddy 模式

AI → Buddy 进入 Claude Desktop Buddy。Cardputer 通过 BLE 连 Mac 上的
Claude 桌面版,显示会话状态和权限请求。

1. Claude 桌面版: Help → Troubleshooting → Enable Developer Mode
2. Developer → Open Hardware Buddy… → Connect → 选 Claude-XXXX
3. Cardputer 显示 6 位配对码,在桌面端输入
4. 权限请求出现时: y 批准 / n 拒绝

### Buddy 桌宠视图

进 Buddy 后 Cardputer 显示 3 个视图,Tab 循环:

- **NORMAL**:左半幅 ASCII 桌宠跟会话状态动(idle/busy/attention/...),右半幅 sessions/tokens/最近 transcript
- **PET**:左 pet + 右 stats(mood/fed/energy/Lv)+ how-to,Space 翻 2 页
- **INFO**:6 页(about/keys/claude/device/bluetooth/credits),Space 翻

| 键 | 行为 |
|---|---|
| Tab | 切视图 |
| Space | 翻页 / 滚 entries |
| p | 下一个桌宠物种(18 个) |
| [ ] | 屏幕亮度 -/+ |
| m | 静音切换 |
| y / Enter | 权限 prompt 批准 |
| n | 权限 prompt 拒绝 |
| Esc | 退出 |

无输入 30s + 无 claude 活动 → 桌宠进入睡眠;任何键唤醒。

## 仓库结构

```
firmware/
  hello/        链路自检 (不动)
  cardclaw/     骨架本体
    cardclaw.ino
    src/core/   Scene / Input / Storage / SceneManager
    src/pages/  HomeShell + GameSelectPage + AISelectPage
    src/buddy/  BLE NUS bridge + Buddy protocol/state
    src/scenes/ stub 游戏 + AIChat + BuddyScene
tools/          serial_capture.py
.venv/          pyserial 环境
docs/superpowers/specs/   设计文档
docs/superpowers/plans/   实施计划
```

## 后续

按 spec §7 列出的扩展点，各自走单独 plan：

- 真做 Dino / Snake / 2048 → 改对应 `src/scenes/*.cpp`
- Buddy 已实现；真做 AI Chat → 改 `AIChatScene.cpp` + 新增 `src/llm/` + `src/net/`
- 接 OpenClaw → 新 scene + 挂菜单
