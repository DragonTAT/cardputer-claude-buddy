#include "BatteryWidget.h"
#include <M5Cardputer.h>
#include <M5GFX.h>

// 颜色:基础色用 M5GFX 具名常量,其余用 RGB565 十六进制(与项目其它处一致)
static constexpr uint16_t COL_GREEN  = GREEN;
static constexpr uint16_t COL_YELLOW = 0xFFE0;
static constexpr uint16_t COL_RED    = 0xF800;
static constexpr uint16_t COL_CYAN   = CYAN;
static constexpr uint16_t COL_GRAY   = 0x7BEF;

bool BatteryWidget::poll() {
    uint32_t now = millis();
    if (!firstPoll_ && now - lastReadMs_ < READ_INTERVAL_MS) return false;
    firstPoll_  = false;
    lastReadMs_ = now;

    int level = M5.Power.getBatteryLevel();
    if (level > 100)     level = 100;
    else if (level < 0)  level = -1;          // 读不到 → 未知
    bool charging = (M5.Power.isCharging() == m5::Power_Class::is_charging);

    if (level == level_ && charging == charging_) return false;
    level_    = level;
    charging_ = charging;
    Serial.printf("[batt] level=%d charging=%d\n", level_, charging_ ? 1 : 0);
    return true;
}

int BatteryWidget::fillPx() const {
    if (level_ < 0) return 0;
    int innerW = BODY_W - 4;                  // 外框 1px + 内边距 1px,两侧共 4px
    int px = (level_ * innerW + 50) / 100;    // 四舍五入
    if (px > innerW) px = innerW;
    if (px < 0)      px = 0;
    return px;
}

void BatteryWidget::drawBolt(M5Canvas& c) const {
    int cx = X + BODY_W / 2;                  // 电池体中心 x
    c.fillTriangle(cx + 2, Y + 2, cx - 3, Y + 6, cx + 1, Y + 5, WHITE);
    c.fillTriangle(cx - 2, Y + 9, cx + 3, Y + 5, cx - 1, Y + 6, WHITE);
}

void BatteryWidget::draw(M5Canvas& c) {
    // 先清自己的包围盒(含正极凸起),防 scene 未重画时独立叠加产生残影
    c.fillRect(X, Y - 1, BODY_W + NUB_W, BODY_H + 2, BLACK);

    uint16_t outline = (level_ < 0) ? COL_GRAY : WHITE;
    c.drawRect(X, Y, BODY_W, BODY_H, outline);
    int nubY = Y + (BODY_H - NUB_H) / 2;
    c.fillRect(X + BODY_W, nubY, NUB_W, NUB_H, outline);

    if (level_ < 0) return;                   // 未知:只画空框

    int fp = fillPx();
    if (fp > 0) {
        uint16_t fill = charging_      ? COL_CYAN
                      : (level_ > 60)  ? COL_GREEN
                      : (level_ >= 20) ? COL_YELLOW
                      :                  COL_RED;
        c.fillRect(X + 2, Y + 2, fp, BODY_H - 4, fill);
    }
    if (charging_) drawBolt(c);
}
