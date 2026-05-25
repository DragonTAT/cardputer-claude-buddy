// Input — 键盘事件抽象
// 把 M5Cardputer.Keyboard 的 raw state 翻译成离散 InputEvent,
// scene 通过 Input::next() 拿到干净的事件流。
//
// 队列容量 8;溢出直接丢弃新事件 (输入慢于消费,正常情况不会满)。

#pragma once
#include <stdint.h>

enum class Key : uint8_t {
    NONE = 0,
    LEFT, RIGHT, UP, DOWN,
    ENTER, ESC, DEL,
    TAB,                    // 新增 (V2 buddy: cycle viewMode)
    CHAR,                   // 普通可打印字符,具体字符在 ch 字段
    OTHER,                  // 已知但无对应映射的键
};

struct InputEvent {
    Key      key  = Key::NONE;
    char     ch   = 0;      // 仅 key == CHAR 有效
    uint8_t  mods = 0;      // bit 0=Shift, bit 1=Fn, bit 2=Ctrl
};

class Input {
public:
    void begin();
    void poll();                          // 在每个 loop 头调用一次
    bool next(InputEvent& out);           // 出队,无事件返回 false

    // true = 导航场景,; . , / 单按即方向键;false = 文本场景需配合 Fn
    void setBareArrows(bool b) { bareArrows_ = b; }

private:
    static constexpr int QUEUE_SIZE = 8;
    static constexpr int PREV_WORD_MAX = 8;

    InputEvent queue[QUEUE_SIZE];
    int head = 0;
    int tail = 0;

    bool bareArrows_ = true;               // 方向键是否免 Fn(默认导航场景)

    // 上一帧已按下的状态,用来 diff 出"新增"键
    char prevWord[PREV_WORD_MAX] = {0};
    int  prevWordLen = 0;
    bool prevEnter = false;
    bool prevDel   = false;
    bool prevTab   = false;

    void push(const InputEvent& e);
    bool wasInPrevWord(char c) const;
};
