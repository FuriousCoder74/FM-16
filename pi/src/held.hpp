// Which keys and mouse buttons each input device holds, reported to the
// emulator as the union over all devices. A key goes down when its first
// holder presses it and up when its last holder lets go, is resynchronized,
// or is unplugged, so no device can leave the guest with a stuck control.
//
// Portable and header-only so the host unit test (pi/tests/held.cpp) covers
// it; pi/src/input.cpp feeds it from Linux evdev.
#pragma once
#include <functional>
#include <map>
#include <set>
#include <vector>

namespace pi {

class HeldInputs {
public:
    std::function<void(int code, bool down)> key; // edges of the union
    std::function<void(unsigned buttons)> buttons; // union of mouse buttons, on change

    void press(int device, int code, bool down) {
        auto &mine = keys[device];
        if (down == (mine.count(code) > 0)) return;
        if (down) {
            mine.insert(code);
            if (holders[code]++ == 0 && key) key(code, true);
        } else {
            mine.erase(code);
            release(code);
        }
    }

    void setButtons(int device, unsigned mask) {
        mouse[device] = mask;
        publish();
    }

    // Replace a device's state with what the kernel says is really held.
    void sync(int device, const std::set<int> &down, unsigned mask) {
        auto mine = keys[device];
        for (int code : mine)
            if (!down.count(code)) press(device, code, false);
        for (int code : down) press(device, code, true);
        setButtons(device, mask);
    }

    // The device is gone: release everything it held. Returns how many
    // keys and buttons that let go.
    int forget(int device) {
        int released = 0;
        if (auto it = keys.find(device); it != keys.end()) {
            for (int code : it->second) {
                release(code);
                ++released;
            }
            keys.erase(it);
        }
        if (auto it = mouse.find(device); it != mouse.end()) {
            for (unsigned m = it->second; m; m &= m - 1) ++released;
            mouse.erase(it);
            publish();
        }
        return released;
    }

    bool held(int code) const { return holders.count(code) > 0; }

private:
    std::map<int, std::set<int>> keys;
    std::map<int, unsigned> mouse;
    std::map<int, int> holders;
    unsigned sent = 0;

    void release(int code) {
        auto it = holders.find(code);
        if (it == holders.end()) return;
        if (--it->second == 0) {
            holders.erase(it);
            if (key) key(code, false);
        }
    }

    void publish() {
        unsigned all = 0;
        for (auto &[device, mask] : mouse) all |= mask;
        if (all != sent && buttons) buttons(all);
        sent = all;
    }
};

} // namespace pi
