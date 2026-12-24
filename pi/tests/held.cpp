// Host test for FM-16 OS input hold tracking (pi/src/held.hpp): unplugging
// or resynchronizing a device must never leave a key or button held in the guest.
#include "held.hpp"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <utility>
#include <vector>

using namespace pi;

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #x);                   \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)

// Records what the emulator would see.
struct Guest {
    std::map<int, bool> keys;
    std::vector<std::pair<int, bool>> edges;
    unsigned buttons = 0;
    int buttonReports = 0;
    void attach(HeldInputs &h) {
        h.key = [this](int code, bool down) {
            CHECK(keys[code] != down); // never a repeated edge
            keys[code] = down;
            edges.emplace_back(code, down);
        };
        h.buttons = [this](unsigned b) {
            buttons = b;
            ++buttonReports;
        };
    }
    bool anyHeld() const {
        for (auto &[code, down] : keys)
            if (down) return true;
        return buttons != 0;
    }
};

constexpr int keyboard = 1, arcadePanel = 2, mouse = 3, accelerator = 17 /* KEY_W */,
              fire = 57 /* KEY_SPACE */;

void unplugWhileHoldingReleases() {
    HeldInputs h;
    Guest g;
    g.attach(h);
    h.press(keyboard, accelerator, true);
    CHECK(g.keys[accelerator]);
    CHECK(h.forget(keyboard) == 1);
    CHECK(!g.keys[accelerator] && !g.anyHeld());
    CHECK(h.forget(keyboard) == 0); // idempotent
}

void mouseButtonsReleaseOnUnplug() {
    HeldInputs h;
    Guest g;
    g.attach(h);
    h.setButtons(mouse, 1 | 2);
    CHECK(g.buttons == 3);
    CHECK(h.forget(mouse) == 2);
    CHECK(g.buttons == 0);
}

void sharedKeyStaysHeldUntilLastHolder() {
    // An arcade panel and a keyboard both hold fire; unplugging one must not
    // release it, unplugging both must.
    HeldInputs h;
    Guest g;
    g.attach(h);
    h.press(keyboard, fire, true);
    h.press(arcadePanel, fire, true);
    CHECK(g.edges.size() == 1);
    CHECK(h.forget(keyboard) == 1);
    CHECK(g.keys[fire]);
    h.press(arcadePanel, fire, false);
    CHECK(!g.keys[fire] && g.edges.size() == 2);
}

void buttonsAreTheUnionOfDevices() {
    HeldInputs h;
    Guest g;
    g.attach(h);
    h.setButtons(mouse, 1);
    h.setButtons(arcadePanel, 2);
    CHECK(g.buttons == 3);
    h.forget(arcadePanel);
    CHECK(g.buttons == 1);
    h.setButtons(mouse, 1); // unchanged: no new report
    int reports = g.buttonReports;
    h.setButtons(mouse, 1);
    CHECK(g.buttonReports == reports);
}

void duplicateAndStrayEventsAreIgnored() {
    HeldInputs h;
    Guest g;
    g.attach(h);
    h.press(keyboard, accelerator, false); // release without press
    h.press(keyboard, accelerator, true);
    h.press(keyboard, accelerator, true); // duplicate press
    CHECK(g.edges.size() == 1);
}

void resyncAfterDroppedEvents() {
    // The kernel dropped the release of the accelerator and the press of fire.
    HeldInputs h;
    Guest g;
    g.attach(h);
    h.press(keyboard, accelerator, true);
    h.setButtons(keyboard, 1);
    h.sync(keyboard, {fire}, 0);
    CHECK(!g.keys[accelerator] && g.keys[fire] && g.buttons == 0);
    CHECK(h.forget(keyboard) == 1);
    CHECK(!g.anyHeld());
}

void manyDevicesChurn() {
    HeldInputs h;
    Guest g;
    g.attach(h);
    for (int round = 0; round < 50; ++round) {
        int device = 100 + round;
        for (int code = 1; code < 40; code += 3) h.press(device, code, true);
        h.setButtons(device, unsigned(round & 7));
        if (round % 2) h.forget(device - 1);
    }
    for (int round = 0; round < 50; ++round) h.forget(100 + round);
    CHECK(!g.anyHeld());
}

int main() {
    unplugWhileHoldingReleases();
    mouseButtonsReleaseOnUnplug();
    sharedKeyStaysHeldUntilLastHolder();
    buttonsAreTheUnionOfDevices();
    duplicateAndStrayEventsAreIgnored();
    resyncAfterDroppedEvents();
    manyDevicesChurn();
    std::puts("held inputs: all checks passed");
}
