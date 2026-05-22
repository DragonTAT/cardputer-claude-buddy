// BatteryWidget — 屏幕右上角常驻电量图标
//
// 主循环在每个 scene 画完后调 draw(),把图标叠在 canvas 最上层。
// poll() 节流读 M5.Power(约 2.5s 一次),电量变化时返回 true,
// 让主循环知道"scene 没 dirty 但图标需要重画"。
//
// 纯图标样式:电池外框 + 按电量比例的填充条,不显示数字。
// 颜色 >60% 绿 / 20-60% 黄 / <20% 红。
// 电量读不到(负值)时画灰色空框。
//
// 注:Cardputer 使用 pmic_adc(无 PMIC),M5.Power.isCharging() 恒返回
// charge_unknown,充电检测在此硬件上不可用,故不做充电指示。

#pragma once
#include <stdint.h>

namespace m5gfx { class M5Canvas; }
using M5Canvas = m5gfx::M5Canvas;

class BatteryWidget {
public:
    bool poll();                  // 每帧调用;需重画时返回 true
    void draw(M5Canvas& c);       // 在右上角固定区域绘制

private:
    // 图标几何(240x135 屏的右上角)
    static constexpr int X      = 213;   // 电池外框左上角 x
    static constexpr int Y      = 3;     // 电池外框左上角 y
    static constexpr int BODY_W = 21;    // 外框宽
    static constexpr int BODY_H = 11;    // 外框高
    static constexpr int NUB_W  = 2;     // 正极凸起宽
    static constexpr int NUB_H  = 5;     // 正极凸起高

    static constexpr uint32_t READ_INTERVAL_MS = 2500;

    int      level_      = -1;    // 电量 0..100,-1 = 未知
    uint32_t lastReadMs_ = 0;
    bool     firstPoll_  = true;

    int  fillPx() const;          // 当前 level_ 对应的填充条像素宽
};
