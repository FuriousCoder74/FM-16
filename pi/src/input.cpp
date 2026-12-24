#include "input.hpp"
#include <cmath>
#include "host.hpp"
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace pi {
namespace {
constexpr size_t longBits = sizeof(long) * 8;
bool test(const unsigned long *bits, int n) {
    return bits[n / longBits] >> (n % longBits) & 1;
}
} // namespace

bool Inputs::start() {
    notify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (notify >= 0) inotify_add_watch(notify, "/dev/input", IN_CREATE | IN_ATTRIB | IN_DELETE);
    scan();
    return true;
}

Inputs::~Inputs() {
    release();
    for (auto &[path, d] : devices) close(d.fd);
    if (notify >= 0) close(notify);
}

void Inputs::release() {
    for (auto &[path, d] : devices) ioctl(d.fd, EVIOCGRAB, 0);
}

int Inputs::freePad() const {
    for (int i = 0; i < 2; ++i) {
        bool used = false;
        for (auto &[path, d] : devices) used |= d.padIndex == i;
        if (!used) return i;
    }
    return -1;
}

void Inputs::scan() {
    if (DIR *dir = opendir("/dev/input")) {
        while (auto *e = readdir(dir))
            if (!strncmp(e->d_name, "event", 5)) add(std::string("/dev/input/") + e->d_name);
        closedir(dir);
    }
}

void Inputs::add(const std::string &path) {
    if (devices.count(path)) return;
    int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return;
    Device d;
    d.fd = fd;
    char name[128] = "?";
    ioctl(fd, EVIOCGNAME(sizeof name), name);
    d.name = name;
    unsigned long ev[EV_MAX / longBits + 1]{}, keys[KEY_MAX / longBits + 1]{},
        rel[REL_MAX / longBits + 1]{}, abs[ABS_MAX / longBits + 1]{};
    ioctl(fd, EVIOCGBIT(0, sizeof ev), ev);
    ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
    ioctl(fd, EVIOCGBIT(EV_REL, sizeof rel), rel);
    ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs);
    d.keyboard = test(ev, EV_KEY) && test(keys, KEY_A) && test(keys, KEY_ENTER);
    d.mouse = test(ev, EV_REL) && test(rel, REL_X) && test(rel, REL_Y);
    d.gamepad = test(keys, BTN_GAMEPAD) || test(keys, BTN_JOYSTICK);
    input_id id{};
    ioctl(fd, EVIOCGID, &id);
    // Xbox controllers over Bluetooth LE (via FM-16's own Bluetooth service)
    // go through the kernel's generic HID mapping, unlike xpad over USB.
    d.xboxBluetooth = d.gamepad && id.bustype == BUS_BLUETOOTH && id.vendor == 0x045E;
    d.absolute = !d.gamepad && test(ev, EV_ABS) && test(abs, ABS_X) && test(abs, ABS_Y);
    bool power = test(keys, KEY_POWER);
    auto axis = [&](int code, Axis &a) {
        input_absinfo info{};
        if (test(abs, code) && !ioctl(fd, EVIOCGABS(code), &info)) {
            a.min = info.minimum;
            a.max = info.maximum;
        }
    };
    axis(ABS_X, d.ax);
    axis(ABS_Y, d.ay);
    axis(ABS_HAT0X, d.hx);
    axis(ABS_HAT0Y, d.hy);
    // The right stick: RX/RY on xpad, PlayStation and Switch drivers. The
    // generic HID mapping (Xbox over Bluetooth) puts it on Z/RZ and the
    // triggers on gas and brake.
    if (d.gamepad && test(abs, ABS_RX) && test(abs, ABS_RY)) d.rxCode = ABS_RX, d.ryCode = ABS_RY;
    else if (d.gamepad && test(abs, ABS_Z) && test(abs, ABS_RZ) &&
             (d.xboxBluetooth || test(abs, ABS_GAS) || test(abs, ABS_BRAKE)))
        d.rxCode = ABS_Z, d.ryCode = ABS_RZ;
    if (d.rxCode >= 0) {
        axis(d.rxCode, d.rx);
        axis(d.ryCode, d.ry);
    }
    if (!d.keyboard && !d.mouse && !d.gamepad && !d.absolute && !power) {
        close(fd);
        return;
    }
    if (d.gamepad) d.padIndex = freePad();
    d.id = nextId++;
    // Keep keys away from the Linux console while FM-16 runs.
    if (d.keyboard || d.gamepad) ioctl(fd, EVIOCGRAB, 1);
    log("input: %s \"%s\"%s%s%s%s%s", path.c_str(), name, d.keyboard ? " keyboard" : "",
        d.mouse ? " mouse" : "", d.absolute ? " pointer" : "",
        d.gamepad ? (" gamepad " + std::to_string(d.padIndex + 1) + (d.xboxBluetooth ? " (xbox bluetooth)" : "")).c_str() : "",
        power ? " power" : "");
    devices[path] = d;
}

void Inputs::poll(const InputSink &sink, int timeoutMs) {
    std::vector<pollfd> fds;
    if (notify >= 0) fds.push_back({notify, POLLIN, 0});
    for (auto &[path, d] : devices) fds.push_back({d.fd, POLLIN, 0});
    if (::poll(fds.data(), fds.size(), timeoutMs) <= 0) return;
    if (notify >= 0 && (fds[0].revents & POLLIN)) {
        char buf[4096];
        while (::read(notify, buf, sizeof buf) > 0) {
        }
        usleep(20000); // let the kernel finish creating the node
        scan();
    }
    for (auto it = devices.begin(); it != devices.end();) {
        read(it->second, sink);
        if (it->second.fd < 0) {
            log("input: %s removed", it->first.c_str());
            forget(it->second, sink);
            it = devices.erase(it);
        } else {
            ++it;
        }
    }
}

// Release everything an unplugged device was holding.
void Inputs::forget(Device &d, const InputSink &sink) {
    connect(sink);
    if (int n = held.forget(d.id)) log("input: released %d held keys and buttons", n);
    if (d.padIndex >= 0 && sink.pad) sink.pad(d.padIndex, 0);
    d.padKeys = 0;
}

void Inputs::connect(const InputSink &sink) {
    held.key = sink.key;
    held.buttons = sink.buttons;
}

// After SYN_DROPPED, ask the kernel what is really held and reconcile.
void Inputs::resync(Device &d, const InputSink &sink) {
    unsigned long state[KEY_MAX / longBits + 1]{};
    if (ioctl(d.fd, EVIOCGKEY(sizeof state), state) < 0) return;
    log("input: %s dropped events; resynchronizing", d.name.c_str());
    std::set<int> down;
    for (int code = 1; code < BTN_MISC; ++code)
        if (test(state, code)) down.insert(code);
    unsigned buttons = 0;
    if (test(state, BTN_LEFT) || test(state, BTN_TOUCH)) buttons |= 1;
    if (test(state, BTN_RIGHT)) buttons |= 2;
    if (test(state, BTN_MIDDLE)) buttons |= 4;
    if (d.gamepad && padMouse) {
        d.padLeftDown = test(state, BTN_TR);
        d.padThumbDown = test(state, BTN_THUMBR);
        d.padRightDown = test(state, BTN_TL);
        if (d.padLeftDown || d.padThumbDown) buttons |= 1;
        if (d.padRightDown) buttons |= 2;
    }
    d.mouseButtons = buttons;
    connect(sink);
    held.sync(d.id, down, buttons);
    if (d.gamepad) {
        std::uint16_t pad = 0;
        for (int code : {BTN_SOUTH, BTN_EAST, BTN_WEST, BTN_NORTH, BTN_START, BTN_SELECT, BTN_MODE, BTN_DPAD_UP,
                         BTN_DPAD_DOWN, BTN_DPAD_LEFT, BTN_DPAD_RIGHT, BTN_TRIGGER, BTN_THUMB, KEY_HOMEPAGE,
                         KEY_BACK})
            if (test(state, code)) pad |= padBit(d, code);
        d.padKeys = pad;
        input_absinfo info{};
        if (!ioctl(d.fd, EVIOCGABS(ABS_X), &info)) d.stickX = info.value;
        if (!ioctl(d.fd, EVIOCGABS(ABS_Y), &info)) d.stickY = info.value;
        if (!ioctl(d.fd, EVIOCGABS(ABS_HAT0X), &info)) d.hatX = info.value;
        if (!ioctl(d.fd, EVIOCGABS(ABS_HAT0Y), &info)) d.hatY = info.value;
        if (d.rxCode >= 0 && !ioctl(d.fd, EVIOCGABS(d.rxCode), &info)) d.stickRX = info.value;
        if (d.ryCode >= 0 && !ioctl(d.fd, EVIOCGABS(d.ryCode), &info)) d.stickRY = info.value;
        publishPad(d, sink);
    }
}

// Buttons by position: south A, east B, west X, north Y.
std::uint16_t Inputs::padBit(const Device &d, int code) {
    switch (code) {
    case BTN_SOUTH: return A;
    case BTN_EAST: return B;
    case BTN_WEST: return d.xboxBluetooth ? Y : X;  // button 5, the top Y button
    case BTN_NORTH: return d.xboxBluetooth ? X : Y; // button 4, the left X button
    case BTN_START: return Start;
    case BTN_SELECT: return Select;
    case BTN_MODE: return Guide;
    case BTN_DPAD_UP: return Up;
    case BTN_DPAD_DOWN: return Down;
    case BTN_DPAD_LEFT: return Left;
    case BTN_DPAD_RIGHT: return Right;
    case BTN_TRIGGER: return A; // plain joysticks
    case BTN_THUMB: return B;
    case KEY_HOMEPAGE: return d.xboxBluetooth ? Guide : 0; // the Xbox button (Consumer AC Home)
    case KEY_BACK: return d.xboxBluetooth ? Select : 0;    // View on older firmware (AC Back)
    }
    return 0;
}

bool Inputs::padPointer(double &x, double &y) const {
    if (!padMouse) return false;
    double best = 0;
    for (auto &[path, d] : devices) {
        if (!d.gamepad || d.rxCode < 0 || d.rx.max <= d.rx.min || d.ry.max <= d.ry.min) continue;
        double sx = 2.0 * (d.stickRX - d.rx.min) / (d.rx.max - d.rx.min) - 1;
        double sy = 2.0 * (d.stickRY - d.ry.min) / (d.ry.max - d.ry.min) - 1;
        double m = std::sqrt(sx * sx + sy * sy);
        constexpr double dead = 0.2; // resting sticks are rarely centred
        if (m <= dead || m <= best) continue;
        double t = std::min(1.0, (m - dead) / (1 - dead));
        double scale = t * t / m; // squared: fine control near the centre, fast at the edge
        x = sx * scale;
        y = sy * scale;
        best = m;
    }
    return best > 0;
}

void Inputs::publishPad(Device &d, const InputSink &sink) {
    auto threshold = [](int v, const Axis &a) {
        if (a.max <= a.min) return 0;
        double t = (2.0 * (v - a.min) / (a.max - a.min)) - 1;
        return t < -0.5 ? -1 : t > 0.5 ? 1 : 0;
    };
    std::uint16_t bits = d.padKeys;
    int sx = threshold(d.stickX, d.ax), sy = threshold(d.stickY, d.ay);
    if (d.hatX < 0 || sx < 0) bits |= Left;
    if (d.hatX > 0 || sx > 0) bits |= Right;
    if (d.hatY < 0 || sy < 0) bits |= Up;
    if (d.hatY > 0 || sy > 0) bits |= Down;
    if (bits != d.published && sink.pad && d.padIndex >= 0) {
        d.published = bits;
        sink.pad(d.padIndex, bits);
    }
}

void Inputs::read(Device &d, const InputSink &sink) {
    input_event events[64];
    for (;;) {
        auto n = ::read(d.fd, events, sizeof events);
        if (n < 0) {
            if (errno == ENODEV) {
                close(d.fd);
                d.fd = -1;
            }
            return;
        }
        if (n == 0) return;
        bool padChanged = false;
        for (size_t i = 0; i < size_t(n) / sizeof(input_event); ++i) {
            auto &e = events[i];
            if (e.type == EV_SYN && e.code == SYN_DROPPED) {
                d.dropped = true;
                continue;
            }
            if (d.dropped) {
                // Discard up to and including the next report, then resync.
                if (e.type == EV_SYN && e.code == SYN_REPORT) {
                    d.dropped = false;
                    resync(d, sink);
                }
                continue;
            }
            if (e.type == EV_KEY) {
                if (e.value == 2) continue; // FM-16 generates its own key repeat
                bool down = e.value == 1;
                if (d.gamepad) {
                    if (auto bit = padBit(d, e.code)) {
                        d.padKeys = down ? d.padKeys | bit : d.padKeys & ~bit;
                        padChanged = true;
                        continue;
                    }
                    if (padMouse && (e.code == BTN_TR || e.code == BTN_THUMBR || e.code == BTN_TL)) {
                        (e.code == BTN_TR ? d.padLeftDown : e.code == BTN_THUMBR ? d.padThumbDown : d.padRightDown) = down;
                        d.mouseButtons = (d.padLeftDown || d.padThumbDown ? 1u : 0u) | (d.padRightDown ? 2u : 0u);
                        connect(sink);
                        held.setButtons(d.id, d.mouseButtons);
                        continue;
                    }
                    // Other controller buttons (Share, triggers) are not keyboard keys.
                    if (!d.keyboard) continue;
                }
                if (e.code == BTN_LEFT || e.code == BTN_RIGHT || e.code == BTN_MIDDLE ||
                    e.code == BTN_TOUCH) {
                    unsigned bit = e.code == BTN_RIGHT ? 2 : e.code == BTN_MIDDLE ? 4 : 1;
                    d.mouseButtons = down ? d.mouseButtons | bit : d.mouseButtons & ~bit;
                    connect(sink);
                    held.setButtons(d.id, d.mouseButtons);
                    continue;
                }
                if (e.code < BTN_MISC) {
                    connect(sink);
                    held.press(d.id, e.code, down);
                }
            } else if (e.type == EV_REL && d.mouse) {
                if (e.code == REL_X && sink.motion) sink.motion(e.value, 0);
                if (e.code == REL_Y && sink.motion) sink.motion(0, e.value);
            } else if (e.type == EV_ABS) {
                if (d.gamepad) {
                    if (e.code == d.rxCode) d.stickRX = e.value;
                    else if (e.code == d.ryCode) d.stickRY = e.value;
                    else if (e.code == ABS_X) d.stickX = e.value;
                    else if (e.code == ABS_Y) d.stickY = e.value;
                    else if (e.code == ABS_HAT0X) d.hatX = e.value;
                    else if (e.code == ABS_HAT0Y) d.hatY = e.value;
                    padChanged = true;
                } else if (d.absolute && (e.code == ABS_X || e.code == ABS_Y)) {
                    auto &a = e.code == ABS_X ? d.ax : d.ay;
                    double v = a.max > a.min ? double(e.value - a.min) / (a.max - a.min) : 0;
                    (e.code == ABS_X ? d.absX : d.absY) = v;
                }
            } else if (e.type == EV_SYN && e.code == SYN_REPORT) {
                if (d.absolute && sink.absolute) sink.absolute(d.absX, d.absY);
            }
        }
        if (padChanged) publishPad(d, sink);
    }
}

} // namespace pi
