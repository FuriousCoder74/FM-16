#include "input.hpp"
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
    if (!d.keyboard && !d.mouse && !d.gamepad && !d.absolute && !power) {
        close(fd);
        return;
    }
    if (d.gamepad) d.padIndex = freePad();
    // Keep keys away from the Linux console while FM-16 runs.
    if (d.keyboard || d.gamepad) ioctl(fd, EVIOCGRAB, 1);
    log("input: %s \"%s\"%s%s%s%s%s", path.c_str(), name, d.keyboard ? " keyboard" : "",
        d.mouse ? " mouse" : "", d.absolute ? " pointer" : "",
        d.gamepad ? (" gamepad " + std::to_string(d.padIndex + 1)).c_str() : "",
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
            if (it->second.padIndex >= 0 && sink.pad) sink.pad(it->second.padIndex, 0);
            it = devices.erase(it);
        } else {
            ++it;
        }
    }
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
            if (e.type == EV_KEY) {
                if (e.value == 2) continue; // FM-16 generates its own key repeat
                bool down = e.value == 1;
                if (d.gamepad) {
                    // Buttons by position: south A, east B, west X, north Y.
                    std::uint16_t bit = 0;
                    switch (e.code) {
                    case BTN_SOUTH: bit = A; break;
                    case BTN_EAST: bit = B; break;
                    case BTN_WEST: bit = X; break;
                    case BTN_NORTH: bit = Y; break;
                    case BTN_START: bit = Start; break;
                    case BTN_SELECT: bit = Select; break;
                    case BTN_MODE: bit = Guide; break;
                    case BTN_DPAD_UP: bit = Up; break;
                    case BTN_DPAD_DOWN: bit = Down; break;
                    case BTN_DPAD_LEFT: bit = Left; break;
                    case BTN_DPAD_RIGHT: bit = Right; break;
                    case BTN_TRIGGER: bit = A; break; // plain joysticks
                    case BTN_THUMB: bit = B; break;
                    }
                    if (bit) {
                        d.padKeys = down ? d.padKeys | bit : d.padKeys & ~bit;
                        padChanged = true;
                        continue;
                    }
                }
                if (e.code == BTN_LEFT || e.code == BTN_RIGHT || e.code == BTN_MIDDLE ||
                    e.code == BTN_TOUCH) {
                    unsigned bit = e.code == BTN_RIGHT ? 2 : e.code == BTN_MIDDLE ? 4 : 1;
                    d.mouseButtons = down ? d.mouseButtons | bit : d.mouseButtons & ~bit;
                    if (sink.buttons) sink.buttons(d.mouseButtons);
                    continue;
                }
                if (sink.key && e.code < BTN_MISC) sink.key(e.code, down);
            } else if (e.type == EV_REL && d.mouse) {
                if (e.code == REL_X && sink.motion) sink.motion(e.value, 0);
                if (e.code == REL_Y && sink.motion) sink.motion(0, e.value);
            } else if (e.type == EV_ABS) {
                if (d.gamepad) {
                    if (e.code == ABS_X) d.stickX = e.value;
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
