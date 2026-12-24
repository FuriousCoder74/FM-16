// Input driver: Linux evdev keyboards, mice, touch panels and gamepads, with hotplug.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include "held.hpp"
#include <set>
#include <string>
#include <vector>

namespace pi {

// Gamepad bits match FM-16 JOY: up, down, left, right, A, B, X, Y.
enum Pad : std::uint16_t { Up = 1, Down = 2, Left = 4, Right = 8, A = 16, B = 32, X = 64, Y = 128,
                          Start = 256, Select = 512, Guide = 1024 };

struct InputSink {
    std::function<void(int code, bool pressed)> key;        // Linux KEY_* codes
    std::function<void(int dx, int dy)> motion;             // relative pointer counts
    std::function<void(double x, double y)> absolute;       // 0..1 across the output
    std::function<void(unsigned buttons)> buttons;          // 1 left, 2 right, 4 middle
    std::function<void(int pad, std::uint16_t bits)> pad;   // pads 0 and 1
};

class Inputs {
public:
    bool start();
    // Read every pending event. Waits up to timeoutMs for the first one.
    void poll(const InputSink &sink, int timeoutMs);
    void release(); // ungrab all devices
    // Controllers' right sticks move the mouse pointer: RB (or pressing the
    // stick) is the left button and LB the right one. Set before start().
    bool padMouse = true;
    // Where the right sticks point, -1..1 on each axis after the dead zone and
    // response curve, from the most deflected stick. False when none is.
    bool padPointer(double &x, double &y) const;
    ~Inputs();

private:
    struct Axis { int min = 0, max = 0; };
    struct Device {
        int fd = -1;
        std::string name;
        bool keyboard = false, mouse = false, absolute = false, gamepad = false;
        bool xboxBluetooth = false; // generic HID mapping: X and Y arrive as north and west
        Axis ax, ay, hx, hy, rx, ry;
        int stickX = 0, stickY = 0, hatX = 0, hatY = 0, padIndex = -1;
        int rxCode = -1, ryCode = -1, stickRX = 0, stickRY = 0; // the right stick, if any
        bool padLeftDown = false, padThumbDown = false, padRightDown = false; // RB, stick press, LB
        std::uint16_t padKeys = 0, published = 0xffff;
        double absX = 0, absY = 0;
        unsigned mouseButtons = 0;
        int id = 0;           // stable key into held, unlike a reusable fd
        bool dropped = false; // the kernel dropped events; resync at the next report
    };
    int notify = -1, nextId = 1;
    std::map<std::string, Device> devices;
    HeldInputs held;
    void connect(const InputSink &sink);
    void resync(Device &d, const InputSink &sink);
    void forget(Device &d, const InputSink &sink);
    void scan();
    void add(const std::string &path);
    void read(Device &d, const InputSink &sink);
    void publishPad(Device &d, const InputSink &sink);
    int freePad() const;
    static std::uint16_t padBit(const Device &d, int code);
};

} // namespace pi
