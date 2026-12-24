// Linux evdev key codes to FM-16 key codes, matching the Windows and macOS frontends:
// unshifted US characters, uppercase letters, 314+ function keys, 335-338 arrows,
// 480 Ctrl, 481 Shift, 482 Alt.
#pragma once
#include <cstdint>
#include <linux/input-event-codes.h>

namespace pi {

inline std::uint16_t fm16Key(int code) {
    if (code >= KEY_F1 && code <= KEY_F10) return std::uint16_t(314 + code - KEY_F1);
    switch (code) {
    case KEY_F11: return 324;
    case KEY_F12: return 325;
    case KEY_RIGHT: return 335;
    case KEY_LEFT: return 336;
    case KEY_DOWN: return 337;
    case KEY_UP: return 338;
    case KEY_LEFTCTRL: case KEY_RIGHTCTRL: return 480;
    case KEY_LEFTSHIFT: case KEY_RIGHTSHIFT: return 481;
    case KEY_LEFTALT: case KEY_RIGHTALT: return 482;
    case KEY_BACKSPACE: return 8;
    case KEY_TAB: return 9;
    case KEY_ENTER: case KEY_KPENTER: return 13;
    case KEY_ESC: return 27;
    case KEY_SPACE: return ' ';
    case KEY_MINUS: case KEY_KPMINUS: return '-';
    case KEY_EQUAL: return '=';
    case KEY_LEFTBRACE: return '[';
    case KEY_RIGHTBRACE: return ']';
    case KEY_SEMICOLON: return ';';
    case KEY_APOSTROPHE: return '\'';
    case KEY_GRAVE: return '`';
    case KEY_BACKSLASH: return '\\';
    case KEY_COMMA: return ',';
    case KEY_DOT: case KEY_KPDOT: return '.';
    case KEY_SLASH: case KEY_KPSLASH: return '/';
    case KEY_KPASTERISK: return '*';
    case KEY_KPPLUS: return '+';
    case KEY_KP0: return '0';
    case KEY_KP1: return '1';
    case KEY_KP2: return '2';
    case KEY_KP3: return '3';
    case KEY_KP4: return '4';
    case KEY_KP5: return '5';
    case KEY_KP6: return '6';
    case KEY_KP7: return '7';
    case KEY_KP8: return '8';
    case KEY_KP9: return '9';
    case KEY_0: return '0';
    }
    if (code >= KEY_1 && code <= KEY_9) return std::uint16_t('1' + code - KEY_1);
    static constexpr char rows[][12] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    if (code >= KEY_Q && code <= KEY_P) return std::uint16_t(rows[0][code - KEY_Q]);
    if (code >= KEY_A && code <= KEY_L) return std::uint16_t(rows[1][code - KEY_A]);
    if (code >= KEY_Z && code <= KEY_M) return std::uint16_t(rows[2][code - KEY_Z]);
    return 0;
}

// The macOS "Keypad Controls Joystick 2" layout: 1-9 directions, 0 A, 5 B, . X, Enter Y.
inline std::uint16_t keypadStick(int code) {
    switch (code) {
    case KEY_KP7: return 5;
    case KEY_KP8: return 1;
    case KEY_KP9: return 9;
    case KEY_KP4: return 4;
    case KEY_KP6: return 8;
    case KEY_KP1: return 6;
    case KEY_KP2: return 2;
    case KEY_KP3: return 10;
    case KEY_KP0: return 16;
    case KEY_KP5: return 32;
    case KEY_KPDOT: return 64;
    case KEY_KPENTER: return 128;
    }
    return 0;
}

} // namespace pi
