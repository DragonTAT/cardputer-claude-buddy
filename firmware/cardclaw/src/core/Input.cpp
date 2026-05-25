// Input.cpp — 键盘事件翻译实现
//
// 边沿检测策略 (修订后):
//   M5Cardputer.Keyboard.isChange() 只在 keyCount 变化时为 true,无法识别"同一计数
//   下键身份切换"(例如 Fn → Fn+1 之间没有 0 key 的瞬间)。
//   因此本类自己保留上一帧的 word/enter/del,每帧 diff 出"新增"键 emit 事件,
//   按住不会重复, 多键并按时新增哪个 emit 哪个。
//
// Cardputer 键盘映射 (controller 跟用户交互验证后定稿):
//   - 方向键:  ; . , /  →  UP / DOWN / LEFT / RIGHT
//             导航场景 (bareArrows_=true,默认): 单按即方向键
//             文本输入场景 (bareArrows_=false): 单按是字符,需配合 Fn
//             Fn + 方向键 在两种场景下都有效
//   - ESC:    backtick `  (键盘左上角,无专门 ESC 键)
//   - ENTER:  state.enter
//   - DEL:    state.del
//   - 其它字符直接 emit Key::CHAR + ch

#include "Input.h"
#include <M5Cardputer.h>

void Input::begin() {
    head = tail = 0;
    prevWordLen = 0;
    prevEnter = prevDel = false;
    prevTab = false;
}

void Input::push(const InputEvent& e) {
    int nextTail = (tail + 1) % QUEUE_SIZE;
    if (nextTail == head) return;          // 满,丢弃
    queue[tail] = e;
    tail = nextTail;
}

bool Input::next(InputEvent& out) {
    if (head == tail) return false;
    out = queue[head];
    head = (head + 1) % QUEUE_SIZE;
    return true;
}

bool Input::wasInPrevWord(char c) const {
    for (int i = 0; i < prevWordLen; i++) {
        if (prevWord[i] == c) return true;
    }
    return false;
}

void Input::poll() {
    auto state = M5Cardputer.Keyboard.keysState();

    uint8_t mods = 0;
    if (state.shift) mods |= 0x1;
    if (state.fn)    mods |= 0x2;
    if (state.ctrl)  mods |= 0x4;

    bool fn = state.fn;

    // ENTER / DEL 边沿: false → true 时 emit
    if (state.enter && !prevEnter) push({Key::ENTER, 0, mods});
    if (state.del   && !prevDel)   push({Key::DEL,   0, mods});
    if (state.tab   && !prevTab)   push({Key::TAB,   0, mods});

    // 普通字符: 在 state.word 中但不在 prevWord 中的 = 新增
    for (char c : state.word) {
        if (wasInPrevWord(c)) continue;        // 上帧就在了,按住不重复

        // ESC: 单按 backtick
        if (c == '`' && !fn) {
            push({Key::ESC, 0, mods});
            continue;
        }

        // 方向键: 导航场景 (bareArrows_) 单按即方向; 文本场景需 Fn
        if (fn || bareArrows_) {
            switch (c) {
                case ';': push({Key::UP,    0, mods}); continue;
                case '.': push({Key::DOWN,  0, mods}); continue;
                case ',': push({Key::LEFT,  0, mods}); continue;
                case '/': push({Key::RIGHT, 0, mods}); continue;
                default:  break;        // 落到下面的 CHAR emit
            }
        }

        push({Key::CHAR, c, mods});
    }

    // 更新 prev 状态
    prevEnter = state.enter;
    prevDel   = state.del;
    prevTab   = state.tab;
    prevWordLen = 0;
    for (char c : state.word) {
        if (prevWordLen >= PREV_WORD_MAX) break;
        prevWord[prevWordLen++] = c;
    }
}
