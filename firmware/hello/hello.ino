// cardclaw / hello — 工具链链路验证程序
// 验证目标:
//   1. 屏幕能点亮并显示文字
//   2. 串口能输出 (USB JTAG/Serial, 115200)
//   3. 矩阵键盘按键能读到
//   4. SD 卡能挂载并列出根目录
//
// 烧录:  arduino-cli upload -p /dev/cu.usbmodem101 --fqbn m5stack:esp32:m5stack_cardputer .
// 监听:  arduino-cli monitor -p /dev/cu.usbmodem101 -c baudrate=115200

#include <M5Cardputer.h>
#include <SD.h>
#include <SPI.h>

// M5Cardputer SD 卡 SPI 引脚 (来自 M5Stack 官方 sdcard 例子)
static constexpr int SD_SCK_PIN  = 40;
static constexpr int SD_MISO_PIN = 39;
static constexpr int SD_MOSI_PIN = 14;
static constexpr int SD_CS_PIN   = 12;

static bool sdMounted = false;

static void drawHeader() {
    auto& d = M5Cardputer.Display;
    d.fillScreen(BLACK);
    d.setTextColor(GREEN, BLACK);
    d.setTextSize(2);
    d.setCursor(4, 4);
    d.println("cardclaw");
    d.setTextColor(WHITE, BLACK);
    d.setTextSize(1);
    d.setCursor(4, 28);
    d.println("hello firmware ready");
}

static void listSdRoot() {
    Serial.println("[sd] mounting...");
    SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);

    // 先用低速 4MHz 探一次,排除信号完整性问题
    bool ok = false;
    for (uint32_t freq : {4000000U, 10000000U, 25000000U}) {
        Serial.printf("[sd] trying @ %u Hz... ", freq);
        if (SD.begin(SD_CS_PIN, SPI, freq)) {
            Serial.println("ok");
            ok = true;
            break;
        }
        Serial.println("fail");
        SD.end();
        delay(50);
    }
    if (!ok) {
        Serial.println("[sd] all speeds failed");
        Serial.println("[sd] checklist:");
        Serial.println("     1. 卡是否插到底? (Cardputer 卡槽是 push-push,听 click)");
        Serial.println("     2. 卡是否 FAT32 格式? (SDXC>32GB 默认 exFAT,需重格)");
        Serial.println("     3. 容量是否 <= 32GB?");
        auto& d = M5Cardputer.Display;
        d.setTextColor(RED, BLACK);
        d.setCursor(4, 44);
        d.println("SD: mount failed");
        d.setCursor(4, 56);
        d.println("check serial log");
        return;
    }
    sdMounted = true;

    uint8_t cardType = SD.cardType();
    const char* typeStr =
        cardType == CARD_MMC  ? "MMC"  :
        cardType == CARD_SD   ? "SDSC" :
        cardType == CARD_SDHC ? "SDHC" : "UNKNOWN";
    uint64_t sizeMB = SD.cardSize() / (1024ULL * 1024ULL);
    Serial.printf("[sd] ok type=%s size=%lluMB\n", typeStr, sizeMB);

    auto& d = M5Cardputer.Display;
    d.setTextColor(CYAN, BLACK);
    d.setCursor(4, 44);
    d.printf("SD: %s %lluMB", typeStr, sizeMB);

    Serial.println("[sd] root listing:");
    File root = SD.open("/");
    if (!root) {
        Serial.println("[sd] cannot open root");
        return;
    }
    int count = 0;
    while (File f = root.openNextFile()) {
        if (f.isDirectory()) {
            Serial.printf("  DIR   %s/\n", f.name());
        } else {
            Serial.printf("  FILE  %-32s  %lld bytes\n", f.name(), (long long)f.size());
        }
        f.close();
        count++;
    }
    root.close();
    Serial.printf("[sd] %d entries\n", count);

    d.setCursor(4, 56);
    d.setTextColor(WHITE, BLACK);
    d.printf("entries: %d", count);
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);   // true = 启用键盘
    M5Cardputer.Display.setRotation(1);

    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== cardclaw / hello ===");
    Serial.printf("M5Cardputer init ok, display %dx%d\n",
                  M5Cardputer.Display.width(), M5Cardputer.Display.height());

    drawHeader();
    listSdRoot();

    Serial.println("[input] press keys, ESC to clear screen");
}

void loop() {
    M5Cardputer.update();

    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
        auto state = M5Cardputer.Keyboard.keysState();
        for (auto c : state.word) {
            Serial.printf("[key] '%c' (0x%02x)\n", c, (uint8_t)c);
            M5Cardputer.Display.print(c);
        }
        if (state.enter) {
            Serial.println("[key] ENTER");
            M5Cardputer.Display.println();
        }
        if (state.del) {
            Serial.println("[key] DEL");
        }
    }

    delay(20);
}
